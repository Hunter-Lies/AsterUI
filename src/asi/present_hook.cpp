#include "asi/present_hook.h"

#include "asi/api.h"
#include "asi/input.h"
#include "asi/renderer.h"
#include "common/log.h"

#include <d3d11.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <windows.h>

#include <wrl/client.h>

#include <atomic>
#include <cstdio>
#include <iterator>
#include <string>

namespace asterui::present {

namespace {

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE*)(
    IDXGISwapChain1*,
    UINT,
    UINT,
    const DXGI_PRESENT_PARAMETERS*);

constexpr size_t kPresentSlot = 8;
constexpr size_t kPresent1Slot = 22;

PresentFn g_originalPresent = nullptr;
Present1Fn g_originalPresent1 = nullptr;
void** g_vtable = nullptr;
void* g_replacedPresent = nullptr;
void* g_replacedPresent1 = nullptr;
std::atomic<bool> g_installed{false};
std::atomic<bool> g_inHook{false};

void OnBeforePresent(void* swapChain) {
    bool expected = false;
    if (!g_inHook.compare_exchange_strong(expected, true)) {
        return;
    }
    asterui::api::Tick();
    asterui::input::EnsureWindow(swapChain);
    asterui::renderer::Present(swapChain);
    g_inHook.store(false);
}

HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* self, UINT sync, UINT flags) {
    if (!(flags & DXGI_PRESENT_TEST)) {
        OnBeforePresent(self);
    }
    return g_originalPresent(self, sync, flags);
}

HRESULT STDMETHODCALLTYPE HookedPresent1(
    IDXGISwapChain1* self,
    UINT sync,
    UINT flags,
    const DXGI_PRESENT_PARAMETERS* parameters) {
    if (!(flags & DXGI_PRESENT_TEST)) {
        OnBeforePresent(self);
    }
    return g_originalPresent1(self, sync, flags, parameters);
}

bool WriteVtableSlot(void** vtable, size_t slot, void* replacement, void*& previous) {
    void** address = &vtable[slot];
    previous = *address;
    DWORD oldProtect = 0;
    if (!VirtualProtect(address, sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        Log::Warn(
            "present hook: VirtualProtect failed for vtable slot " +
            std::to_string(slot) + " (error " + std::to_string(GetLastError()) + ")");
        return false;
    }
    InterlockedExchangePointer(reinterpret_cast<PVOID volatile*>(address), replacement);
    DWORD ignored = 0;
    VirtualProtect(address, sizeof(void*), oldProtect, &ignored);
    return true;
}

bool TryCreateDummySwapChain(
    const DXGI_SWAP_CHAIN_DESC& description,
    D3D_DRIVER_TYPE driver,
    const D3D_FEATURE_LEVEL* levels,
    UINT levelCount,
    IDXGISwapChain** swapChain,
    ID3D11Device** device,
    D3D_FEATURE_LEVEL* outLevel,
    HRESULT* outResult) {
    ID3D11DeviceContext* context = nullptr;
    *swapChain = nullptr;
    *device = nullptr;
    // pAdapter = nullptr + the requested driver type lets DXGI pick the active
    // adapter (iGPU or dGPU on hybrid laptops). Only the shared DXGI vtable is
    // taken from this swap chain, so the adapter choice does not pin the game
    // process to any GPU; the renderer always uses the game's own device.
    const HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr,
        driver,
        nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels,
        levelCount,
        D3D11_SDK_VERSION,
        &description,
        swapChain,
        device,
        outLevel,
        &context);
    if (context) {
        context->Release();
    }
    *outResult = result;
    return SUCCEEDED(result) && *swapChain && *device;
}

bool CreateDummySwapChain(IDXGISwapChain** swapChain, ID3D11Device** device) {
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = DefWindowProcW;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = L"AsterUIDummySwapChain";
    RegisterClassExW(&windowClass);

    // Hidden, non-activating tool window: never shown, never in Alt-Tab, and
    // never treated as an overlay target by ReShade/RTSS-style hook layers.
    HWND window = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        windowClass.lpszClassName,
        L"",
        WS_POPUP,
        0, 0, 64, 64,
        nullptr, nullptr, windowClass.hInstance, nullptr);
    if (!window) {
        UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
        return false;
    }

    DXGI_SWAP_CHAIN_DESC description = {};
    description.BufferCount = 2;
    description.BufferDesc.Width = 64;
    description.BufferDesc.Height = 64;
    description.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.OutputWindow = window;
    description.SampleDesc.Count = 1;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels11[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    const D3D_FEATURE_LEVEL levels10[] = {D3D_FEATURE_LEVEL_11_0};
    struct Attempt {
        D3D_DRIVER_TYPE driver;
        const D3D_FEATURE_LEVEL* levels;
        UINT levelCount;
    };
    // Hardware first; retry without 11_1 (E_INVALIDARG on older runtimes), then
    // WARP as a last resort for headless/RDP sessions or a busy/missing GPU.
    const Attempt attempts[] = {
        {D3D_DRIVER_TYPE_HARDWARE, levels11, static_cast<UINT>(std::size(levels11))},
        {D3D_DRIVER_TYPE_HARDWARE, levels10, static_cast<UINT>(std::size(levels10))},
        {D3D_DRIVER_TYPE_WARP, levels11, static_cast<UINT>(std::size(levels11))},
        {D3D_DRIVER_TYPE_WARP, levels10, static_cast<UINT>(std::size(levels10))},
    };
    HRESULT result = E_FAIL;
    D3D_FEATURE_LEVEL level = static_cast<D3D_FEATURE_LEVEL>(0);
    bool created = false;
    const char* usedDriver = "hardware";
    for (const Attempt& attempt : attempts) {
        D3D_FEATURE_LEVEL outLevel = static_cast<D3D_FEATURE_LEVEL>(0);
        if (TryCreateDummySwapChain(
                description,
                attempt.driver,
                attempt.levels,
                attempt.levelCount,
                swapChain,
                device,
                &outLevel,
                &result)) {
            created = true;
            level = outLevel;
            usedDriver = attempt.driver == D3D_DRIVER_TYPE_WARP ? "warp" : "hardware";
            break;
        }
        if (*swapChain) {
            (*swapChain)->Release();
            *swapChain = nullptr;
        }
        if (*device) {
            (*device)->Release();
            *device = nullptr;
        }
    }

    if (created) {
        using Microsoft::WRL::ComPtr;
        std::string adapterName = "unknown";
        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC adapterDescription = {};
        if (SUCCEEDED((*device)->QueryInterface(IID_PPV_ARGS(&dxgiDevice))) &&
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
            "present hook: dummy swap chain on '%s' (driver=%s featureLevel=0x%X)",
            adapterName.c_str(),
            usedDriver,
            static_cast<unsigned int>(level));
        Log::Info(message);
    } else {
        char message[160] = {};
        std::snprintf(
            message,
            sizeof(message),
            "present hook: dummy swap chain creation failed (HRESULT=0x%08X)",
            static_cast<unsigned int>(result));
        Log::Warn(message);
    }
    DestroyWindow(window);
    UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
    return created;
}

}  // namespace

bool Install() {
    if (g_installed.load()) {
        return true;
    }
    IDXGISwapChain* swapChain = nullptr;
    ID3D11Device* device = nullptr;
    if (!CreateDummySwapChain(&swapChain, &device)) {
        Log::Warn("present hook: cannot create dummy swap chain");
        if (swapChain) swapChain->Release();
        if (device) device->Release();
        return false;
    }

    void** vtable = *reinterpret_cast<void***>(swapChain);
    if (!vtable || !vtable[kPresentSlot]) {
        Log::Warn("present hook: invalid swap chain vtable");
        swapChain->Release();
        device->Release();
        return false;
    }

    g_originalPresent = reinterpret_cast<PresentFn>(vtable[kPresentSlot]);
    if (!WriteVtableSlot(vtable, kPresentSlot, reinterpret_cast<void*>(&HookedPresent), g_replacedPresent)) {
        swapChain->Release();
        device->Release();
        return false;
    }
    if (vtable[kPresent1Slot]) {
        g_originalPresent1 = reinterpret_cast<Present1Fn>(vtable[kPresent1Slot]);
        if (!WriteVtableSlot(vtable, kPresent1Slot, reinterpret_cast<void*>(&HookedPresent1), g_replacedPresent1)) {
            // Present is already hooked; Present1 stays untouched.
            g_originalPresent1 = nullptr;
        }
    }
    g_vtable = vtable;

    swapChain->Release();
    device->Release();
    g_installed.store(true);
    char buffer[160] = {};
    std::snprintf(
        buffer,
        sizeof(buffer),
        "present hook installed: vtable=%p Present=%p Present1=%p",
        static_cast<void*>(g_vtable),
        reinterpret_cast<void*>(g_originalPresent),
        reinterpret_cast<void*>(g_originalPresent1));
    Log::Info(buffer);
    return true;
}

void Uninstall() {
    if (!g_installed.exchange(false) || !g_vtable) {
        return;
    }
    DWORD oldProtect = 0;
    if (VirtualProtect(&g_vtable[kPresentSlot], sizeof(void*), PAGE_READWRITE, &oldProtect)) {
        InterlockedExchangePointer(
            reinterpret_cast<PVOID volatile*>(&g_vtable[kPresentSlot]),
            g_replacedPresent);
        DWORD ignored = 0;
        VirtualProtect(&g_vtable[kPresentSlot], sizeof(void*), oldProtect, &ignored);
    }
    if (g_replacedPresent1) {
        if (VirtualProtect(&g_vtable[kPresent1Slot], sizeof(void*), PAGE_READWRITE, &oldProtect)) {
            InterlockedExchangePointer(
                reinterpret_cast<PVOID volatile*>(&g_vtable[kPresent1Slot]),
                g_replacedPresent1);
            DWORD ignored = 0;
            VirtualProtect(&g_vtable[kPresent1Slot], sizeof(void*), oldProtect, &ignored);
        }
    }
    g_vtable = nullptr;
    g_replacedPresent = nullptr;
    g_replacedPresent1 = nullptr;
    g_originalPresent = nullptr;
    g_originalPresent1 = nullptr;
    Log::Info("present hook removed");
}

bool IsInstalled() {
    return g_installed.load();
}

}  // namespace asterui::present
