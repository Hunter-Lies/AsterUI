#include "asi/renderer.h"

#include "asi/api.h"
#include "asi/nui.h"
#include "common/frame_store.h"
#include "common/log.h"

#include <d3d11.h>
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace asterui::renderer {

namespace {

using Microsoft::WRL::ComPtr;

constexpr char kShaderSource[] = R"(
cbuffer Params : register(b0) {
    float4 rect;
    float opacity;
    float3 padding;
};
Texture2D frameTexture : register(t0);
SamplerState frameSampler : register(s0);

struct VSOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VSOut VSMain(uint vertexId : SV_VertexID) {
    float2 uv = float2((vertexId << 1) & 2, vertexId & 2);
    VSOut output;
    output.position = float4(
        lerp(rect.x, rect.z, uv.x),
        lerp(rect.y, rect.w, uv.y),
        0.0f,
        1.0f);
    output.uv = uv;
    return output;
}

float4 PSMain(VSOut input) : SV_Target {
    return frameTexture.Sample(frameSampler, input.uv) * opacity;
}
)";

struct alignas(16) ShaderParams {
    float rect[4];
    float opacity;
    float padding[3];
};

struct TextureState {
    enum class Mode {
        None,
        Software,
        Shared,
    };
    uint32_t width = 0;
    uint32_t height = 0;
    uint64_t sequence = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    Mode mode = Mode::None;
    // Game-device texture used for drawing (software upload target, or the
    // shared texture opened from the bridge copy).
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    // Shared-texture bridge. CEF's accelerated paint texture is only valid
    // inside OnAcceleratedPaint and the game's immediate context must not be
    // touched from CEF's thread, so the CEF thread copies into copyTexture on
    // a private D3D11 device; the copy is shared via a keyed-mutex texture and
    // opened on the game device by the render thread inside Present.
    ComPtr<ID3D11Texture2D> copyTexture;
    ComPtr<IDXGIKeyedMutex> copyKeyed;
    HANDLE sharedHandle = nullptr;
    uint64_t generation = 0;
    uint64_t openedGeneration = 0;
    // Shared handle currently opened on the game device. The copy texture is
    // reused across frames (only its contents change), so reopen only when a
    // new handle appears instead of every frame.
    HANDLE openedHandle = nullptr;
    ComPtr<IDXGIKeyedMutex> gameKeyed;
    // Latency probe (GPU path): ingest timestamp and pending input timing.
    double ingestMs = 0;
    double inputStartMs = 0;
    double inputCefMs = 0;
    // Last shared-texture generation already counted by the latency probe.
    uint64_t probedGeneration = 0;
    // Game-device open failures for the current shared handle (fallback signal).
    uint32_t openFailCount = 0;
    double openFailLoggedMs = 0;
};

ComPtr<ID3D11Device> g_device;
ComPtr<ID3D11DeviceContext> g_context;
ComPtr<ID3D11VertexShader> g_vertexShader;
ComPtr<ID3D11PixelShader> g_pixelShader;
ComPtr<ID3D11SamplerState> g_sampler;
ComPtr<ID3D11BlendState> g_blend;
ComPtr<ID3D11RasterizerState> g_rasterizer;
ComPtr<ID3D11Buffer> g_params;
std::unordered_map<uint32_t, TextureState> g_textures;
// Serializes access to the game's immediate context between the render thread
// (Present) and the CEF UI thread (IngestSharedTexture).
std::mutex g_renderMutex;
// Private device + immediate context used only by the CEF UI thread to copy
// CEF's accelerated paint texture into a shared staging copy. The game's
// device and immediate context are never used from CEF's thread.
ComPtr<ID3D11Device> g_bridgeDevice;
ComPtr<ID3D11DeviceContext> g_bridgeContext;
bool g_bridgeFailed = false;
bool g_failed = false;
bool g_ignoredSwapChainLogged = false;
// Swap-chain window the current game device was latched from.
HWND g_deviceWindow = nullptr;
bool g_deviceWindowIsGrc = false;
// Browsers whose CEF shared texture could not be opened on the game device
// (for example a hybrid laptop where CEF's GPU process picked the other
// adapter, or a driver that rejects the cross-device share). Polled by the
// CEF UI thread health check to switch those browsers to software frames.
std::unordered_set<uint32_t> g_sharedOpenFailed;

bool ClassNameLooksAuxiliary(const wchar_t* className) {
    return std::wcsstr(className, L"TEMPWINDOW") != nullptr ||
        std::wcsstr(className, L"RGSCD3D") != nullptr ||
        std::wcsstr(className, L"AsterUIDummy") != nullptr;
}

bool ClassNameIsGrcWindow(const wchar_t* className) {
    return _wcsicmp(className, L"grcWindow") == 0;
}

// Releases every resource bound to the latched game device (used by Shutdown
// and when switching to the real game device). Caller holds g_renderMutex.
void ResetDeviceStateLocked() {
    g_textures.clear();
    g_sharedOpenFailed.clear();
    g_params.Reset();
    g_rasterizer.Reset();
    g_blend.Reset();
    g_sampler.Reset();
    g_pixelShader.Reset();
    g_vertexShader.Reset();
    g_context.Reset();
    g_device.Reset();
    g_bridgeContext.Reset();
    g_bridgeDevice.Reset();
    g_bridgeFailed = false;
    g_deviceWindow = nullptr;
    g_deviceWindowIsGrc = false;
}

bool IsGameSwapChain(IDXGISwapChain* swapChain) {
    if (!swapChain) {
        return false;
    }
    DXGI_SWAP_CHAIN_DESC description = {};
    if (FAILED(swapChain->GetDesc(&description)) || !description.OutputWindow) {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(description.OutputWindow, &processId);
    if (processId != GetCurrentProcessId()) {
        return false;
    }
    wchar_t className[128] = {};
    if (GetClassNameW(
            description.OutputWindow,
            className,
            static_cast<int>(std::size(className))) != 0) {
        if (ClassNameLooksAuxiliary(className)) {
            if (!g_ignoredSwapChainLogged) {
                g_ignoredSwapChainLogged = true;
                Log::Info("ignoring auxiliary Rockstar swap chain");
            }
            return false;
        }
        // Hidden helper/overlay windows (other than the game's own window)
        // must not latch the renderer before the game presents its frame.
        if (!IsWindowVisible(description.OutputWindow) &&
            !ClassNameIsGrcWindow(className)) {
            return false;
        }
    }
    return true;
}

bool EnsureDevice(IDXGISwapChain* swapChain) {
    if (!IsGameSwapChain(swapChain)) {
        return false;
    }
    ComPtr<ID3D11Device> current;
    if (FAILED(swapChain->GetDevice(__uuidof(ID3D11Device), &current))) {
        if (!g_failed) {
            Log::Error("swap chain is not an ID3D11 device");
            g_failed = true;
        }
        return false;
    }
    if (g_device && g_context && current.Get() == g_device.Get()) {
        return true;
    }
    if (g_device && g_context) {
        // Another D3D11 device presented through the shared DXGI vtable. Adopt
        // it only when it belongs to the game window (grcWindow) or to a
        // visible window replacing a hidden latch; auxiliary overlay devices
        // must not take over the renderer.
        DXGI_SWAP_CHAIN_DESC description = {};
        bool newIsGrc = false;
        bool newVisible = false;
        if (SUCCEEDED(swapChain->GetDesc(&description)) && description.OutputWindow) {
            wchar_t className[128] = {};
            if (GetClassNameW(
                    description.OutputWindow,
                    className,
                    static_cast<int>(std::size(className))) != 0) {
                newIsGrc = ClassNameIsGrcWindow(className);
            }
            newVisible = IsWindowVisible(description.OutputWindow) != FALSE;
        }
        const bool hiddenPrevious = g_deviceWindow == nullptr ||
            !IsWindowVisible(g_deviceWindow);
        const bool adopt = newIsGrc
            ? !g_deviceWindowIsGrc
            : (!g_deviceWindowIsGrc && newVisible && hiddenPrevious);
        if (!adopt) {
            return false;
        }
        Log::Info("renderer: game swap chain uses a different D3D11 device; switching device");
        ResetDeviceStateLocked();
    }
    current->GetImmediateContext(&g_context);
    g_device = current;
    DXGI_SWAP_CHAIN_DESC description = {};
    if (SUCCEEDED(swapChain->GetDesc(&description)) && description.OutputWindow) {
        g_deviceWindow = description.OutputWindow;
        wchar_t className[128] = {};
        if (GetClassNameW(
                description.OutputWindow,
                className,
                static_cast<int>(std::size(className))) != 0) {
            g_deviceWindowIsGrc = ClassNameIsGrcWindow(className);
        }
    }
    {
        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC adapterDescription = {};
        std::string adapterName = "unknown";
        if (SUCCEEDED(g_device.As(&dxgiDevice)) &&
            SUCCEEDED(dxgiDevice->GetAdapter(&adapter)) &&
            SUCCEEDED(adapter->GetDesc(&adapterDescription))) {
            char name[256] = {};
            if (WideCharToMultiByte(
                    CP_UTF8,
                    0,
                    adapterDescription.Description,
                    -1,
                    name,
                    sizeof(name),
                    nullptr,
                    nullptr) > 0) {
                adapterName = name;
            }
        }
        char message[512] = {};
        std::snprintf(
            message,
            sizeof(message),
            "renderer: game device adapter='%s' featureLevel=0x%X",
            adapterName.c_str(),
            static_cast<unsigned int>(g_device->GetFeatureLevel()));
        Log::Info(message);
    }
    return true;
}

void LogShaderFailure(
    const char* stage,
    HRESULT result,
    ID3DBlob* errors) {
    char header[160] = {};
    std::snprintf(
        header,
        sizeof(header),
        "AsterUI %s shader failed (HRESULT=0x%08X)",
        stage,
        static_cast<unsigned int>(result));
    std::string message = header;
    if (errors != nullptr && errors->GetBufferSize() != 0) {
        message += ": ";
        message.append(
            static_cast<const char*>(errors->GetBufferPointer()),
            errors->GetBufferSize());
    }
    Log::Error(message);
}

bool TryCompileShaderPair(
    const char* vertexProfile,
    const char* pixelProfile) {
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
    ComPtr<ID3DBlob> vertexBlob;
    ComPtr<ID3DBlob> pixelBlob;
    ComPtr<ID3DBlob> errors;
    HRESULT result = D3DCompile(
            kShaderSource,
            sizeof(kShaderSource) - 1,
            "AsterUI.hlsl",
            nullptr,
            nullptr,
            "VSMain",
            vertexProfile,
            flags,
            0,
            &vertexBlob,
            &errors);
    if (FAILED(result)) {
        LogShaderFailure("vertex compilation", result, errors.Get());
        return false;
    }

    errors.Reset();
    result = D3DCompile(
            kShaderSource,
            sizeof(kShaderSource) - 1,
            "AsterUI.hlsl",
            nullptr,
            nullptr,
            "PSMain",
            pixelProfile,
            flags,
            0,
            &pixelBlob,
            &errors);
    if (FAILED(result)) {
        LogShaderFailure("pixel compilation", result, errors.Get());
        return false;
    }

    ComPtr<ID3D11VertexShader> vertexShader;
    result = g_device->CreateVertexShader(
        vertexBlob->GetBufferPointer(),
        vertexBlob->GetBufferSize(),
        nullptr,
        &vertexShader);
    if (FAILED(result)) {
        LogShaderFailure("vertex creation", result, nullptr);
        return false;
    }

    ComPtr<ID3D11PixelShader> pixelShader;
    result = g_device->CreatePixelShader(
        pixelBlob->GetBufferPointer(),
        pixelBlob->GetBufferSize(),
        nullptr,
        &pixelShader);
    if (FAILED(result)) {
        LogShaderFailure("pixel creation", result, nullptr);
        return false;
    }

    g_vertexShader = vertexShader;
    g_pixelShader = pixelShader;
    Log::Info(
        std::string("AsterUI shader pipeline ready: ") +
        vertexProfile + " + " + pixelProfile);
    return true;
}

bool CompileShaders() {
    const D3D_FEATURE_LEVEL featureLevel = g_device->GetFeatureLevel();
    Log::Info(
        "AsterUI D3D feature level: " +
        std::to_string(static_cast<unsigned int>(featureLevel)));

    if (featureLevel >= D3D_FEATURE_LEVEL_11_0 &&
        TryCompileShaderPair("vs_5_0", "ps_5_0")) {
        return true;
    }

    Log::Warn("Shader Model 5.0 unavailable; retrying with Shader Model 4.0");
    if (TryCompileShaderPair("vs_4_0", "ps_4_0")) {
        return true;
    }

    Log::Error("AsterUI shader pipeline creation failed");
    return false;
}

bool CreatePipeline() {
    D3D11_SAMPLER_DESC sampler = {};
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(g_device->CreateSamplerState(&sampler, &g_sampler))) {
        return false;
    }

    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(g_device->CreateBlendState(&blend, &g_blend))) {
        return false;
    }

    D3D11_RASTERIZER_DESC rasterizer = {};
    rasterizer.FillMode = D3D11_FILL_SOLID;
    rasterizer.CullMode = D3D11_CULL_NONE;
    rasterizer.DepthClipEnable = TRUE;
    if (FAILED(g_device->CreateRasterizerState(&rasterizer, &g_rasterizer))) {
        return false;
    }

    D3D11_BUFFER_DESC buffer = {};
    buffer.ByteWidth = sizeof(ShaderParams);
    buffer.Usage = D3D11_USAGE_DYNAMIC;
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(g_device->CreateBuffer(&buffer, nullptr, &g_params))) {
        return false;
    }
    return true;
}

bool EnsurePipeline() {
    if (g_vertexShader && g_pixelShader && g_sampler && g_blend &&
        g_rasterizer && g_params) {
        return true;
    }
    return CompileShaders() && CreatePipeline();
}

bool CreateFrameView(
    ID3D11Texture2D* texture,
    DXGI_FORMAT format,
    ComPtr<ID3D11ShaderResourceView>& view) {
    D3D11_SHADER_RESOURCE_VIEW_DESC description = {};
    description.Format = format;
    description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    description.Texture2D.MipLevels = 1;
    return SUCCEEDED(g_device->CreateShaderResourceView(
        texture,
        &description,
        &view));
}

// Software path: copies the newest frame published by OnPaint into a dynamic
// texture owned by the renderer. Returns true when a texture is ready to draw.
void OpenSharedForGame(uint32_t browser, TextureState& target);

// Latency / frame-pacing probe (enabled with "latencyProbe": true). Times are
// milliseconds from NowMs(); the window summary is logged every 2 seconds.
struct ProbeWindow {
    double startMs = 0;
    uint64_t startPublishes = 0;
    uint64_t startIngests = 0;
    uint32_t uploads = 0;
    uint32_t samples = 0;
    double sumPaintPresentAll = 0;
    double maxPaintPresent = 0;
    double sumInputCef = 0;
    double sumCefPaint = 0;
    double sumPaintPresentInput = 0;
    double sumTotal = 0;
    double maxTotal = 0;
} g_probe;

// Counts successful OnAcceleratedPaint ingests (GPU path frames produced by CEF).
std::atomic<uint64_t> g_ingestCounter{0};

void RecordProbe(const FrameStore::Timing& timing, double now) {
    ++g_probe.uploads;
    const double paintPresent = timing.publishMs > 0 ? now - timing.publishMs : 0;
    g_probe.sumPaintPresentAll += paintPresent;
    g_probe.maxPaintPresent = std::max(g_probe.maxPaintPresent, paintPresent);
    if (timing.inputStartMs > 0 && timing.publishMs >= timing.inputCefMs &&
        timing.inputCefMs >= timing.inputStartMs) {
        ++g_probe.samples;
        g_probe.sumInputCef += timing.inputCefMs - timing.inputStartMs;
        g_probe.sumCefPaint += timing.publishMs - timing.inputCefMs;
        g_probe.sumPaintPresentInput += paintPresent;
        const double total = now - timing.inputStartMs;
        g_probe.sumTotal += total;
        g_probe.maxTotal = std::max(g_probe.maxTotal, total);
    }
}

void FlushProbe(double now) {
    if (!nui::LatencyProbeEnabled()) {
        g_probe = {};
        return;
    }
    if (g_probe.startMs == 0) {
        g_probe.startMs = now;
        g_probe.startPublishes =
            FrameStore::publishCounter.load(std::memory_order_relaxed);
        g_probe.startIngests =
            g_ingestCounter.load(std::memory_order_relaxed);
        return;
    }
    const double elapsed = now - g_probe.startMs;
    if (elapsed < 2000.0) {
        return;
    }
    const uint64_t publishes =
        FrameStore::publishCounter.load(std::memory_order_relaxed);
    const uint64_t ingests =
        g_ingestCounter.load(std::memory_order_relaxed);
    const double paintsPerSec =
        static_cast<double>((publishes - g_probe.startPublishes) +
            (ingests - g_probe.startIngests)) * 1000.0 / elapsed;
    const double uploadsPerSec =
        static_cast<double>(g_probe.uploads) * 1000.0 / elapsed;
    const double uploadAvg = g_probe.uploads
        ? g_probe.sumPaintPresentAll / g_probe.uploads
        : 0.0;
    char message[512] = {};
    if (g_probe.samples > 0) {
        std::snprintf(
            message,
            sizeof(message),
            "latency: paints/s=%.1f uploads/s=%.1f paint->present avg=%.2f max=%.2f ms | input n=%u: input->cef=%.2f cef->paint=%.2f paint->present=%.2f total avg=%.2f max=%.2f ms",
            paintsPerSec,
            uploadsPerSec,
            uploadAvg,
            g_probe.maxPaintPresent,
            g_probe.samples,
            g_probe.sumInputCef / g_probe.samples,
            g_probe.sumCefPaint / g_probe.samples,
            g_probe.sumPaintPresentInput / g_probe.samples,
            g_probe.sumTotal / g_probe.samples,
            g_probe.maxTotal);
    } else {
        std::snprintf(
            message,
            sizeof(message),
            "latency: paints/s=%.1f uploads/s=%.1f paint->present avg=%.2f max=%.2f ms | input n=0",
            paintsPerSec,
            uploadsPerSec,
            uploadAvg,
            g_probe.maxPaintPresent);
    }
    Log::Info(message);
    g_probe = {};
    g_probe.startMs = now;
    g_probe.startPublishes = publishes;
    g_probe.startIngests = ingests;
}

void ResetTextureState(TextureState& target) {
    target.texture.Reset();
    target.view.Reset();
    target.gameKeyed.Reset();
    target.copyTexture.Reset();
    target.copyKeyed.Reset();
    target.sharedHandle = nullptr;
    target.openedHandle = nullptr;
    target.openedGeneration = 0;
    target.probedGeneration = 0;
    target.openFailCount = 0;
    target.openFailLoggedMs = 0;
    target.mode = TextureState::Mode::None;
}

bool UploadFrame(
    TextureState& target,
    const std::shared_ptr<FrameStore>& frame) {
    if (target.mode == TextureState::Mode::Shared &&
        !(frame && frame->HasNew(target.sequence))) {
        // Shared-texture browsers are updated by IngestSharedTexture.
        return target.view.Get() != nullptr;
    }
    if (!frame) {
        return target.view.Get() != nullptr;
    }
    frame->Consume(
        target.sequence,
        [&target](uint32_t width, uint32_t height, int stride, const uint8_t* pixels, FrameStore::Timing timing) -> bool {
            if (target.mode != TextureState::Mode::Software || !target.texture ||
                target.width != width || target.height != height) {
                ResetTextureState(target);
                target.width = width;
                target.height = height;
                D3D11_TEXTURE2D_DESC texture = {};
                texture.Width = width;
                texture.Height = height;
                texture.MipLevels = 1;
                texture.ArraySize = 1;
                texture.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                texture.SampleDesc.Count = 1;
                texture.Usage = D3D11_USAGE_DYNAMIC;
                texture.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                texture.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                if (FAILED(g_device->CreateTexture2D(&texture, nullptr, &target.texture))) {
                    return false;
                }
                if (!CreateFrameView(target.texture.Get(), texture.Format, target.view)) {
                    target.texture.Reset();
                    return false;
                }
                target.format = texture.Format;
                target.mode = TextureState::Mode::Software;
            }

            D3D11_MAPPED_SUBRESOURCE mapped = {};
            if (FAILED(g_context->Map(
                    target.texture.Get(),
                    0,
                    D3D11_MAP_WRITE_DISCARD,
                    0,
                    &mapped))) {
                return false;
            }
            const size_t rowBytes = static_cast<size_t>(width) * 4;
            if (mapped.RowPitch == static_cast<UINT>(stride)) {
                std::memcpy(mapped.pData, pixels, rowBytes * height);
            } else {
                for (uint32_t row = 0; row < height; ++row) {
                    std::memcpy(
                        static_cast<uint8_t*>(mapped.pData) +
                            static_cast<size_t>(row) * mapped.RowPitch,
                        pixels + static_cast<size_t>(row) * stride,
                        rowBytes);
                }
            }
            g_context->Unmap(target.texture.Get(), 0);
            if (nui::LatencyProbeEnabled()) {
                RecordProbe(timing, NowMs());
            }
            return true;
        });
    return target.view.Get() != nullptr;
}

}  // namespace

void Present(void* swapChainPointer) {
    auto* swapChain = static_cast<IDXGISwapChain*>(swapChainPointer);
    if (!swapChain) {
        return;
    }
    std::lock_guard<std::mutex> renderLock(g_renderMutex);
    if (!EnsureDevice(swapChain) || !EnsurePipeline()) {
        return;
    }
    // Drive CEF's compositor from the game's Present cadence.
    nui::RequestBeginFrame();
    if (nui::LatencyProbeEnabled()) {
        FlushProbe(NowMs());
    }
    const auto browsers = api::VisibleBrowsers();
    if (browsers.empty()) {
        return;
    }

    ComPtr<ID3D11Texture2D> backBuffer;
    if (FAILED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), &backBuffer))) {
        return;
    }
    D3D11_TEXTURE2D_DESC targetDescription = {};
    backBuffer->GetDesc(&targetDescription);
    D3D11_RENDER_TARGET_VIEW_DESC renderTargetDescription = {};
    renderTargetDescription.Format = targetDescription.Format;
    renderTargetDescription.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    renderTargetDescription.Texture2D.MipSlice = 0;
    ComPtr<ID3D11RenderTargetView> target;
    if (FAILED(g_device->CreateRenderTargetView(
            backBuffer.Get(),
            &renderTargetDescription,
            &target))) {
        return;
    }
    D3D11_VIEWPORT viewport = {};
    viewport.Width = static_cast<float>(targetDescription.Width);
    viewport.Height = static_cast<float>(targetDescription.Height);
    viewport.MaxDepth = 1.0f;

    std::array<ID3D11RenderTargetView*, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT>
        previousTargets = {};
    ComPtr<ID3D11DepthStencilView> previousDepth;
    g_context->OMGetRenderTargets(
        static_cast<UINT>(previousTargets.size()),
        previousTargets.data(),
        &previousDepth);
    UINT previousViewportCount = 0;
    g_context->RSGetViewports(&previousViewportCount, nullptr);
    std::vector<D3D11_VIEWPORT> previousViewports(previousViewportCount);
    if (previousViewportCount != 0) {
        g_context->RSGetViewports(
            &previousViewportCount,
            previousViewports.data());
    }
    ComPtr<ID3D11BlendState> previousBlend;
    float previousBlendFactor[4] = {};
    UINT previousSampleMask = 0;
    g_context->OMGetBlendState(
        &previousBlend,
        previousBlendFactor,
        &previousSampleMask);
    ComPtr<ID3D11RasterizerState> previousRasterizer;
    g_context->RSGetState(&previousRasterizer);
    ComPtr<ID3D11VertexShader> previousVertexShader;
    ComPtr<ID3D11PixelShader> previousPixelShader;
    g_context->VSGetShader(&previousVertexShader, nullptr, nullptr);
    g_context->PSGetShader(&previousPixelShader, nullptr, nullptr);
    D3D11_PRIMITIVE_TOPOLOGY previousTopology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    g_context->IAGetPrimitiveTopology(&previousTopology);
    ComPtr<ID3D11Buffer> previousVertexConstants;
    ComPtr<ID3D11Buffer> previousPixelConstants;
    ComPtr<ID3D11SamplerState> previousSampler;
    ComPtr<ID3D11ShaderResourceView> previousResource;
    g_context->VSGetConstantBuffers(0, 1, &previousVertexConstants);
    g_context->PSGetConstantBuffers(0, 1, &previousPixelConstants);
    g_context->PSGetSamplers(0, 1, &previousSampler);
    g_context->PSGetShaderResources(0, 1, &previousResource);

    ID3D11RenderTargetView* targets[] = {target.Get()};
    g_context->OMSetRenderTargets(1, targets, nullptr);
    g_context->RSSetViewports(1, &viewport);
    g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_context->VSSetShader(g_vertexShader.Get(), nullptr, 0);
    g_context->PSSetShader(g_pixelShader.Get(), nullptr, 0);
    g_context->PSSetSamplers(0, 1, g_sampler.GetAddressOf());
    g_context->RSSetState(g_rasterizer.Get());
    const float blendFactor[4] = {0, 0, 0, 0};
    g_context->OMSetBlendState(g_blend.Get(), blendFactor, 0xffffffff);

    std::unordered_set<uint32_t> alive;
    for (const RenderBrowser& browser : browsers) {
        if (!browser.record) {
            continue;
        }
        alive.insert(browser.id);
        TextureState& texture = g_textures[browser.id];
        const auto frame = api::FrameFor(browser.id);
        if (texture.mode == TextureState::Mode::Shared) {
            OpenSharedForGame(browser.id, texture);
        }
        if (!UploadFrame(texture, frame) || !texture.view) {
            continue;
        }
        bool sharedLocked = false;
        if (texture.mode == TextureState::Mode::Shared) {
            if (!texture.gameKeyed) {
                continue;
            }
            if (texture.gameKeyed->AcquireSync(0, 5) != S_OK) {
                // CEF thread is still copying this frame; skip it rather than
                // sampling a half-written texture.
                continue;
            }
            sharedLocked = true;
        }
        ShaderParams params = {
            {-1.0f, 1.0f, 1.0f, -1.0f},
            browser.opacity,
            {0, 0, 0}};
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        if (FAILED(g_context->Map(
                g_params.Get(),
                0,
                D3D11_MAP_WRITE_DISCARD,
                0,
                &mapped))) {
            if (sharedLocked) {
                texture.gameKeyed->ReleaseSync(0);
            }
            continue;
        }
        std::memcpy(mapped.pData, &params, sizeof(params));
        g_context->Unmap(g_params.Get(), 0);
        g_context->VSSetConstantBuffers(0, 1, g_params.GetAddressOf());
        g_context->PSSetConstantBuffers(0, 1, g_params.GetAddressOf());
        g_context->PSSetShaderResources(0, 1, texture.view.GetAddressOf());
        g_context->Draw(3, 0);
        if (sharedLocked) {
            // Released once the GPU finishes reading the shared texture.
            texture.gameKeyed->ReleaseSync(0);
            // Count each ingested frame once; Present runs every game frame,
            // so recording unconditionally would grow paint->present against
            // a stale ingest timestamp while CEF is idle/minimized.
            if (nui::LatencyProbeEnabled() &&
                texture.generation != texture.probedGeneration) {
                texture.probedGeneration = texture.generation;
                FrameStore::Timing timing;
                timing.publishMs = texture.ingestMs;
                timing.inputStartMs = texture.inputStartMs;
                timing.inputCefMs = texture.inputCefMs;
                RecordProbe(timing, NowMs());
                texture.inputStartMs = 0;
                texture.inputCefMs = 0;
            }
        }
    }
    g_context->OMSetRenderTargets(
        static_cast<UINT>(previousTargets.size()),
        previousTargets.data(),
        previousDepth.Get());
    if (previousViewportCount != 0) {
        g_context->RSSetViewports(
            previousViewportCount,
            previousViewports.data());
    } else {
        g_context->RSSetViewports(0, nullptr);
    }
    g_context->OMSetBlendState(previousBlend.Get(), previousBlendFactor, previousSampleMask);
    g_context->RSSetState(previousRasterizer.Get());
    g_context->IASetPrimitiveTopology(previousTopology);
    g_context->VSSetShader(previousVertexShader.Get(), nullptr, 0);
    g_context->PSSetShader(previousPixelShader.Get(), nullptr, 0);
    g_context->VSSetConstantBuffers(0, 1, previousVertexConstants.GetAddressOf());
    g_context->PSSetConstantBuffers(0, 1, previousPixelConstants.GetAddressOf());
    g_context->PSSetSamplers(0, 1, previousSampler.GetAddressOf());
    g_context->PSSetShaderResources(0, 1, previousResource.GetAddressOf());

    for (ID3D11RenderTargetView* target : previousTargets) {
        if (target) {
            target->Release();
        }
    }

    for (auto iterator = g_textures.begin(); iterator != g_textures.end();) {
        iterator = alive.contains(iterator->first)
            ? std::next(iterator)
            : g_textures.erase(iterator);
    }
}

void Shutdown() {
    std::lock_guard<std::mutex> renderLock(g_renderMutex);
    ResetDeviceStateLocked();
    g_failed = false;
}

namespace {

bool EnsureBridgeLocked() {
    if (g_bridgeDevice && g_bridgeContext) {
        return true;
    }
    if (g_bridgeFailed || !g_device) {
        return false;
    }
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(g_device.As(&dxgiDevice)) || FAILED(dxgiDevice->GetAdapter(&adapter))) {
        Log::Warn("shared bridge: cannot resolve game adapter");
        g_bridgeFailed = true;
        return false;
    }
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    D3D_FEATURE_LEVEL requested[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    HRESULT created = D3D11CreateDevice(
        adapter.Get(),
        D3D_DRIVER_TYPE_UNKNOWN,
        nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        requested,
        static_cast<UINT>(std::size(requested)),
        D3D11_SDK_VERSION,
        &g_bridgeDevice,
        &level,
        &g_bridgeContext);
    if (created == E_INVALIDARG) {
        // Runtimes without D3D11.1 reject the 11_1 feature level in the list.
        D3D_FEATURE_LEVEL fallback[] = {D3D_FEATURE_LEVEL_11_0};
        created = D3D11CreateDevice(
            adapter.Get(),
            D3D_DRIVER_TYPE_UNKNOWN,
            nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            fallback,
            static_cast<UINT>(std::size(fallback)),
            D3D11_SDK_VERSION,
            &g_bridgeDevice,
            &level,
            &g_bridgeContext);
    }
    if (FAILED(created)) {
        char message[128] = {};
        std::snprintf(
            message,
            sizeof(message),
            "shared bridge: D3D11CreateDevice failed (HRESULT=0x%08X)",
            static_cast<unsigned int>(created));
        Log::Warn(message);
        g_bridgeFailed = true;
        g_bridgeDevice.Reset();
        g_bridgeContext.Reset();
        return false;
    }
    Log::Info("shared bridge: private copy device created on game adapter");
    return true;
}

// Render thread only, g_renderMutex held: open the latest bridge copy on the
// game device. Both devices live on the game's adapter, so the legacy
// keyed-mutex shared handle is valid across AMD/Intel/NVIDIA D3D11 devices.
void OpenSharedForGame(uint32_t browser, TextureState& target) {
    if (target.view && target.gameKeyed && target.sharedHandle &&
        target.openedHandle == target.sharedHandle) {
        return;
    }
    if (!target.sharedHandle || !g_device) {
        return;
    }
    ComPtr<ID3D11Texture2D> gameTexture;
    const HRESULT opened = g_device->OpenSharedResource(
        target.sharedHandle,
        __uuidof(ID3D11Texture2D),
        &gameTexture);
    if (FAILED(opened)) {
        // Keep the handle and retry on the next frame. After two failures the
        // CEF-side health check switches this browser to software frames.
        ++target.openFailCount;
        const double now = NowMs();
        if (now - target.openFailLoggedMs > 1000.0) {
            target.openFailLoggedMs = now;
            char message[192] = {};
            std::snprintf(
                message,
                sizeof(message),
                "shared bridge: OpenSharedResource failed (HRESULT=0x%08X), attempt %u",
                static_cast<unsigned int>(opened),
                target.openFailCount);
            Log::Warn(message);
        }
        if (target.openFailCount >= 2) {
            g_sharedOpenFailed.insert(browser);
        }
        return;
    }
    target.openFailCount = 0;
    ComPtr<IDXGIKeyedMutex> gameKeyed;
    gameTexture.As(&gameKeyed);
    ComPtr<ID3D11ShaderResourceView> view;
    if (!CreateFrameView(gameTexture.Get(), target.format, view)) {
        ++target.openFailCount;
        const double now = NowMs();
        if (now - target.openFailLoggedMs > 1000.0) {
            target.openFailLoggedMs = now;
            Log::Warn("shared bridge: cannot create shader resource view");
        }
        if (target.openFailCount >= 2) {
            g_sharedOpenFailed.insert(browser);
        }
        return;
    }
    target.texture = gameTexture;
    target.gameKeyed = gameKeyed;
    target.view = view;
    target.openedHandle = target.sharedHandle;
    target.openedGeneration = target.generation;
    g_sharedOpenFailed.erase(browser);
}

}  // namespace

// CEF UI thread: true once when the game device failed to open the browser's
// shared texture, so the caller can fall back to software frames.
bool TakeSharedOpenFailure(uint32_t browser) {
    std::lock_guard<std::mutex> renderLock(g_renderMutex);
    return g_sharedOpenFailed.erase(browser) != 0;
}

bool IngestSharedTexture(uint32_t browser, void* sharedHandle, int cefColorType) {
    std::lock_guard<std::mutex> renderLock(g_renderMutex);
    if (!g_device || !g_context) {
        // No game frame presented yet; ignore instead of forcing a fallback.
        return true;
    }
    if (!sharedHandle) {
        return false;
    }
    if (!EnsureBridgeLocked()) {
        return false;
    }
    ComPtr<ID3D11Device1> bridge1;
    if (FAILED(g_bridgeDevice.As(&bridge1))) {
        Log::Warn("shared bridge: ID3D11Device1 unavailable");
        return false;
    }
    // Opening the handle on the private device is thread-safe (ID3D11Device
    // methods are free-threaded); the copy itself runs on the private
    // immediate context, never on the game's context.
    ComPtr<ID3D11Texture2D> source;
    const HRESULT opened = bridge1->OpenSharedResource1(sharedHandle, IID_PPV_ARGS(&source));
    if (FAILED(opened)) {
        char message[128] = {};
        std::snprintf(
            message,
            sizeof(message),
            "IngestSharedTexture: OpenSharedResource1 failed (HRESULT=0x%08X)",
            static_cast<unsigned int>(opened));
        Log::Warn(message);
        return false;
    }
    D3D11_TEXTURE2D_DESC description = {};
    source->GetDesc(&description);
    DXGI_FORMAT format = description.Format;
    if (format == DXGI_FORMAT_UNKNOWN) {
        format = cefColorType == 0 ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
    }

    TextureState& target = g_textures[browser];
    if (target.mode != TextureState::Mode::Shared || !target.copyTexture ||
        target.width != description.Width || target.height != description.Height ||
        target.format != format) {
        ResetTextureState(target);
        D3D11_TEXTURE2D_DESC texture = description;
        texture.Usage = D3D11_USAGE_DEFAULT;
        texture.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        texture.CPUAccessFlags = 0;
        texture.MiscFlags = D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
        texture.ArraySize = 1;
        texture.MipLevels = 1;
        texture.SampleDesc.Count = 1;
        texture.SampleDesc.Quality = 0;
        const HRESULT copyCreated =
            g_bridgeDevice->CreateTexture2D(&texture, nullptr, &target.copyTexture);
        if (FAILED(copyCreated)) {
            char message[256] = {};
            std::snprintf(
                message,
                sizeof(message),
                "shared bridge: cannot create shared copy texture "
                "(HRESULT=0x%08X %ux%u format=%u)",
                static_cast<unsigned int>(copyCreated),
                description.Width,
                description.Height,
                static_cast<unsigned int>(format));
            Log::Warn(message);
            return false;
        }
        target.copyTexture.As(&target.copyKeyed);
        ComPtr<IDXGIResource> resource;
        if (!target.copyKeyed || FAILED(target.copyTexture.As(&resource)) ||
            FAILED(resource->GetSharedHandle(&target.sharedHandle))) {
            Log::Warn("shared bridge: cannot export shared handle");
            ResetTextureState(target);
            return false;
        }
        target.width = description.Width;
        target.height = description.Height;
        target.format = format;
        target.mode = TextureState::Mode::Shared;
        target.generation = 1;
        target.openedGeneration = 0;
    }

    // Wait briefly if the render thread is still sampling the previous frame.
    const HRESULT acquired = target.copyKeyed->AcquireSync(0, 100);
    if (acquired != S_OK) {
        return true;
    }
    g_bridgeContext->CopyResource(target.copyTexture.Get(), source.Get());
    target.copyKeyed->ReleaseSync(0);
    g_bridgeContext->Flush();
    ++target.generation;
    g_ingestCounter.fetch_add(1, std::memory_order_relaxed);
    if (nui::LatencyProbeEnabled()) {
        target.ingestMs = NowMs();
        double inputStartMs = 0;
        double inputCefMs = 0;
        const auto frame = api::FrameFor(browser);
        if (frame && frame->TakePendingInput(inputStartMs, inputCefMs)) {
            target.inputStartMs = inputStartMs;
            target.inputCefMs = inputCefMs;
        }
    }
    return true;
}

}  // namespace asterui::renderer
