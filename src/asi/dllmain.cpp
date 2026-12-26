#include "asi/api.h"
#include "asi/input.h"
#include "asi/present_hook.h"
#include "asi/renderer.h"
#include "common/log.h"

#include <nlohmann/json.hpp>

#include "main.h"

#include <windows.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

HMODULE g_module = nullptr;
std::atomic<bool> g_fallbackRegistered{false};

// Only used when the self-installed swap-chain hook is unavailable.
void OnPresent(void* swapChain) {
    asterui::api::Tick();
    asterui::input::EnsureWindow(swapChain);
    asterui::renderer::Present(swapChain);
}

bool UseSelfPresentHook() {
    wchar_t path[MAX_PATH * 4] = {};
    const DWORD length = GetModuleFileNameW(
        g_module, path, static_cast<DWORD>(std::size(path)));
    if (length == 0 || length >= std::size(path)) {
        return true;
    }
    const std::filesystem::path config =
        std::filesystem::path(std::wstring(path, length)).parent_path() /
        L"AsterUI" / L"AsterUI.json";
    std::ifstream file(config, std::ios::binary);
    if (!file) {
        return true;
    }
    try {
        nlohmann::json value;
        file >> value;
        const std::string mode = value.value("presentHook", "self");
        if (mode == "shv") {
            asterui::Log::Info("config: presentHook=shv (using ScriptHookV present callback)");
            return false;
        }
    } catch (...) {
    }
    return true;
}

DWORD WINAPI InitThread(LPVOID) {
    if (UseSelfPresentHook()) {
        if (!asterui::present::Install()) {
            Sleep(500);
        }
        if (!asterui::present::Install()) {
            asterui::Log::Warn(
                "self present hook unavailable; falling back to ScriptHookV present callback");
        }
    }
    if (!asterui::present::IsInstalled()) {
        presentCallbackRegister(&OnPresent);
        g_fallbackRegistered.store(true);
    }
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
        asterui::present::Uninstall();
        asterui::api::Shutdown();
        asterui::input::Shutdown();
        asterui::renderer::Shutdown();
        asterui::Log::Info("AsterUI ASI detached");
    }
    return TRUE;
}
