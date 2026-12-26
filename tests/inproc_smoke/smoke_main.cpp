// Loads AsterUI.asi into a standalone process, creates a windowless browser
// and presents a real D3D11 swap chain so the self-installed Present hook,
// the in-process CEF init, direct input routing and software frame path are
// all exercised without launching GTA V.
#include "common/protocol.h"

#include <d3d11.h>
#include <dxgi.h>
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

using namespace asterui;

struct Api {
    int32_t size;
    uint32_t reserved;
    void* functions[14];
};
using GetApiFn = void* (*)(uint32_t);
using CreateBrowserFn = uint32_t (*)(const BrowserDesc*);
using DestroyBrowserFn = int (*)(uint32_t);
using SetVisibleFn = int (*)(uint32_t, int);
using SetFocusFn = int (*)(uint32_t, int);
using IsLoadedFn = int (*)(uint32_t);
using IsHostConnectedFn = int (*)();
using SendEventFn = int (*)(uint32_t, const char*, const char*);
using EventCallbackFn = void (*)(uint32_t, const char*, const char*, void*);
using AddListenerFn = uint64_t (*)(uint32_t, const char*, EventCallbackFn, void*);

static std::atomic<int> g_pong{0};
static std::atomic<int> g_move{0};

static void OnEvent(uint32_t browser, const char* name, const char* payload, void*) {
    std::printf("[event] browser=%u name=%s payload=%s\n", browser, name, payload ? payload : "");
    std::fflush(stdout);
    if (name && std::strcmp(name, "pong") == 0) g_pong++;
    if (name && std::strcmp(name, "mousemove") == 0) g_move++;
}

int wmain() {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"AsterUISmokeWindow";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"AsterUI smoke", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        100, 100, 640, 360, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOW);

    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir(exe);
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    std::wstring asi = dir + L"\\AsterUI.asi";
    HMODULE mod = LoadLibraryW(asi.c_str());
    if (!mod) {
        std::printf("LoadLibrary(AsterUI.asi) failed: %lu\n", GetLastError());
        return 1;
    }
    auto getApi = reinterpret_cast<GetApiFn>(GetProcAddress(mod, "AsterUI_GetApi"));
    if (!getApi) {
        std::printf("AsterUI_GetApi missing\n");
        return 1;
    }
    Api* api = static_cast<Api*>(getApi(kApiVersion));
    if (!api) {
        std::printf("AsterUI_GetApi returned null\n");
        return 1;
    }
    auto CreateBrowser = reinterpret_cast<CreateBrowserFn>(api->functions[0]);
    auto DestroyBrowser = reinterpret_cast<DestroyBrowserFn>(api->functions[1]);
    auto SetVisible = reinterpret_cast<SetVisibleFn>(api->functions[2]);
    auto SetFocus = reinterpret_cast<SetFocusFn>(api->functions[3]);
    auto SendEvent = reinterpret_cast<SendEventFn>(api->functions[8]);
    auto AddListener = reinterpret_cast<AddListenerFn>(api->functions[9]);
    auto IsLoaded = reinterpret_cast<IsLoadedFn>(api->functions[11]);
    auto IsHostConnected = reinterpret_cast<IsHostConnectedFn>(api->functions[12]);

    for (int i = 0; i < 300 && !IsHostConnected(); ++i) {
        Sleep(100);
    }
    std::printf("host connected: %d\n", IsHostConnected());
    if (!IsHostConnected()) {
        return 2;
    }

    BrowserDesc desc = {};
    desc.structSize = kBrowserDescBytes;
    desc.url = "ui/test.html";
    desc.width = 400;
    desc.height = 300;
    desc.transparent = 1;
    const uint32_t id = CreateBrowser(&desc);
    std::printf("browser id: %u\n", id);
    if (!id) {
        return 3;
    }
    AddListener(id, "pong", &OnEvent, nullptr);
    AddListener(id, "mousemove", &OnEvent, nullptr);
    for (int i = 0; i < 200 && !IsLoaded(id); ++i) {
        Sleep(100);
    }
    std::printf("loaded: %d\n", IsLoaded(id));
    SetVisible(id, 1);
    SetFocus(id, 1);
    SendEvent(id, "ping", "{\"n\":1}");

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 640;
    sd.BufferDesc.Height = 360;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    const HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr, 0, D3D11_SDK_VERSION, &sd, &swapChain, &device, &level, &context);
    if (FAILED(hr)) {
        std::printf("D3D11CreateDeviceAndSwapChain failed: 0x%08X\n", static_cast<unsigned>(hr));
        return 4;
    }

    const ULONGLONG start = GetTickCount64();
    int frames = 0;
    while (GetTickCount64() - start < 6000) {
        MSG msg = {};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (frames % 6 == 0) {
            PostMessageW(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(200 + (frames % 50), 150));
        }
        swapChain->Present(0, 0);
        ++frames;
        Sleep(16);
    }
    std::printf("frames=%d pong=%d mousemove=%d loaded=%d\n", frames, g_pong.load(), g_move.load(), IsLoaded(id));

    // Read back the swap-chain back buffer: the page paints a red box at
    // page (40..200, 40..140) on a #203050 background, stretched over the
    // 640x360 back buffer. Confirms the Present hook actually composited it.
    bool pixelsOk = false;
    ID3D11Texture2D* backBuffer = nullptr;
    if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) {
        D3D11_TEXTURE2D_DESC bd = {};
        backBuffer->GetDesc(&bd);
        D3D11_TEXTURE2D_DESC st = bd;
        st.Usage = D3D11_USAGE_STAGING;
        st.BindFlags = 0;
        st.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        st.MiscFlags = 0;
        ID3D11Texture2D* staging = nullptr;
        if (SUCCEEDED(device->CreateTexture2D(&st, nullptr, &staging))) {
            context->CopyResource(staging, backBuffer);
            D3D11_MAPPED_SUBRESOURCE mapped = {};
            if (SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
                const int w = static_cast<int>(bd.Width);
                const int h = static_cast<int>(bd.Height);
                auto at = [&](int x, int y) {
                    return static_cast<const unsigned char*>(mapped.pData) +
                        static_cast<size_t>(y) * mapped.RowPitch + static_cast<size_t>(x) * 4;
                };
                const unsigned char* box = at(w * 100 / 400, h * 90 / 300);
                const unsigned char* bg = at(w * 360 / 400, h * 250 / 300);
                std::printf(
                    "pixel box=(%u,%u,%u,%u) bg=(%u,%u,%u,%u)\n",
                    box[0], box[1], box[2], box[3], bg[0], bg[1], bg[2], bg[3]);
                pixelsOk = box[0] > 150 && box[1] < 120 && box[2] < 120 &&
                    bg[0] < 90 && bg[1] < 110 && bg[2] > 50;
                context->Unmap(staging, 0);
            }
            staging->Release();
        }
        backBuffer->Release();
    }
    std::printf("pixels ok: %d\n", pixelsOk ? 1 : 0);
    DestroyBrowser(id);
    swapChain->Release();
    context->Release();
    device->Release();
    const bool ok = g_pong.load() > 0 && g_move.load() > 0 && pixelsOk;
    std::printf("SMOKE %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 5;
}
