#include "asi/api.h"
#include "asi/input.h"
#include "asi/renderer.h"
#include "common/log.h"

#include "main.h"

#include <windows.h>

#include <atomic>

namespace {

HMODULE g_module = nullptr;
std::atomic<bool> g_fallbackRegistered{false};

void OnPresent(void* swapChain) {
    asterui::api::Tick();
    asterui::input::EnsureWindow(swapChain);
    asterui::renderer::Present(swapChain);
}

DWORD WINAPI InitThread(LPVOID) {
    // Present is always driven by the ScriptHookV present callback.
    // The previous self-installed DXGI swap-chain hook created a dummy
    // swap chain and patched the DXGI vtable, which crashed in combination
    // with ReShade 6.8's d3d12.dll proxy, so it is no longer used.
    presentCallbackRegister(&OnPresent);
    g_fallbackRegistered.store(true);
    asterui::Log::Info("present hook: shv (using ScriptHookV present callback)");
    return 0;
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        asterui::Log::Configure(module, L"AsterUI/AsterUI.log", asterui::LogLevel::Info);
        asterui::Log::Info("AsterUI ASI attached (in-process NUI)");
        asterui::api::Initialize(module);
        HANDLE thread = CreateThread(nullptr, 0, &InitThread, nullptr, 0, nullptr);
        if (thread) {
            CloseHandle(thread);
        } else {
            asterui::Log::Error("cannot start present hook thread");
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        // Windows passes a non-null reserved value during process termination.
        // CEF, D3D and worker threads own teardown in that case; touching them
        // under the loader lock can fail-fast before the game exits.
        if (reserved != nullptr) {
            return TRUE;
        }

        if (g_fallbackRegistered.exchange(false)) {
            presentCallbackUnregister(&OnPresent);
        }
        asterui::api::Shutdown();
        asterui::input::Shutdown();
        asterui::renderer::Shutdown();
        asterui::Log::Info("AsterUI ASI detached");
    }
    return TRUE;
}
