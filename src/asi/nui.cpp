#include "asi/nui.h"

#include "asi/api.h"
#include "asi/nui_browser.h"
#include "common/log.h"
#include "host/app.h"

#include "include/cef_app.h"
#include "include/cef_command_line.h"
#include "include/cef_task.h"
#include "include/cef_version.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>

namespace asterui::nui {

namespace {

std::atomic<bool> g_ready{false};
std::atomic<bool> g_beginFramePending{false};
std::atomic<int64_t> g_lastBeginFrameQpc{0};
std::atomic<uint32_t> g_maxBrowsers{kMaxBrowsers};
std::atomic<int> g_maxFps{60};
std::atomic<bool> g_latencyProbe{false};
bool g_gpu = false;
bool g_sharedTexture = false;
bool g_latencyPage = false;
int g_latencyPageSeconds = 90;
std::mutex g_pendingMutex;
std::deque<std::string> g_pending;
HANDLE g_thread = nullptr;
LARGE_INTEGER g_qpcFrequency = {};
std::wstring g_uiRoot;

// Owned by the CEF UI thread once initialized; read through g_ready.
std::unique_ptr<BrowserManager> g_manager;

std::wstring ModuleDirectory(HMODULE module) {
    wchar_t path[MAX_PATH * 4] = {};
    const DWORD length = GetModuleFileNameW(
        module,
        path,
        static_cast<DWORD>(std::size(path)));
    if (length == 0 || length >= std::size(path)) {
        return L".";
    }
    return std::filesystem::path(std::wstring(path, length)).parent_path().wstring();
}

std::string Narrow(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int bytes = WideCharToMultiByte(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        nullptr,
        0,
        nullptr,
        nullptr);
    std::string result(bytes, '\0');
    WideCharToMultiByte(
        CP_UTF8,
        0,
        value.data(),
        static_cast<int>(value.size()),
        result.data(),
        bytes,
        nullptr,
        nullptr);
    return result;
}

void LoadConfig(const std::filesystem::path& root) {
    const std::filesystem::path path = root / L"AsterUI.json";
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        Log::Info("config not found; using defaults");
    } else {
        try {
            nlohmann::json value;
            file >> value;
            g_maxFps = std::clamp(value.value("maxFps", 60), 1, 240);
            g_gpu = value.value("uiGpu", false);
            g_maxBrowsers = std::clamp(
                value.value("maxBrowsers", static_cast<uint32_t>(kMaxBrowsers)),
                1u,
                static_cast<uint32_t>(kMaxBrowsers));
            const bool wantSharedTexture = value.value("sharedTexture", true);
            g_sharedTexture = g_gpu && wantSharedTexture;
            g_latencyProbe = value.value("latencyProbe", false);
            g_latencyPage = value.value("latencyPage", false);
            g_latencyPageSeconds = std::clamp(value.value("latencyPageSeconds", 90), 5, 3600);
        } catch (const std::exception& exception) {
            Log::Warn(std::string("invalid AsterUI.json: ") + exception.what());
        }
    }
    Log::Info(
        "config: maxFps=" + std::to_string(g_maxFps.load()) +
        " uiGpu=" + (g_gpu ? "1" : "0") +
        " sharedTexture=" + (g_sharedTexture ? "1" : "0") +
        " maxBrowsers=" + std::to_string(g_maxBrowsers.load()) +
        " latencyProbe=" + (g_latencyProbe.load() ? "1" : "0") +
        " latencyPage=" + (g_latencyPage ? "1" : "0"));
}

bool ConfigureCef(CefSettings& settings, const std::wstring& root, HMODULE module) {
    settings.no_sandbox = true;
    settings.windowless_rendering_enabled = true;
    settings.multi_threaded_message_loop = false;
    settings.external_message_pump = false;
    settings.log_severity = LOGSEVERITY_INFO;
    CefString(&settings.browser_subprocess_path).FromWString(
        (std::filesystem::path(root) / L"AsterUI.Host.exe").wstring());
    CefString(&settings.resources_dir_path).FromWString(root);
    CefString(&settings.locales_dir_path).FromWString(
        (std::filesystem::path(root) / L"locales").wstring());
    CefString(&settings.cache_path).FromWString(
        (std::filesystem::path(root) / L"cache").wstring());
    CefString(&settings.log_file).FromWString(
        (std::filesystem::path(root) / L"cef.log").wstring());
    std::error_code error;
    std::filesystem::create_directories(
        std::filesystem::path(root) / L"cache",
        error);
    (void)module;
    return true;
}

class CommandTask final : public CefTask {
public:
    explicit CommandTask(std::string json) : json_(std::move(json)) {}
    void Execute() override {
        if (g_manager) {
            g_manager->Execute(json_);
        }
    }

private:
    std::string json_;
    IMPLEMENT_REFCOUNTING(CommandTask);
};

class BeginFrameTask final : public CefTask {
public:
    void Execute() override {
        g_beginFramePending.store(false);
        if (g_manager) {
            g_manager->SendBeginFrame();
        }
    }

private:
    IMPLEMENT_REFCOUNTING(BeginFrameTask);
};

class HealthTask final : public CefTask {
public:
    void Execute() override {
        if (g_manager) {
            g_manager->CheckHealth();
        }
        CefPostDelayedTask(TID_UI, new HealthTask(), 2000);
    }

private:
    IMPLEMENT_REFCOUNTING(HealthTask);
};

class QuitTask final : public CefTask {
public:
    void Execute() override {
        if (g_manager) {
            g_manager->CloseAll();
        }
        CefQuitMessageLoop();
    }

private:
    IMPLEMENT_REFCOUNTING(QuitTask);
};

// Latency test overlay: destroys the auto-created test page after N seconds so
// game input returns to the game without restarting.
class LatencyPageCloseTask final : public CefTask {
public:
    explicit LatencyPageCloseTask(uint32_t id) : id_(id) {}
    void Execute() override {
        if (api::DestroyBrowser(id_)) {
            Log::Info("latency page closed: browser " + std::to_string(id_));
        }
    }

private:
    uint32_t id_ = 0;
    IMPLEMENT_REFCOUNTING(LatencyPageCloseTask);
};

void CreateLatencyPage() {
    BrowserDesc description = {};
    description.structSize = sizeof(description);
    description.url = "ui/latency-test/index.html";
    description.width = 1280;
    description.height = 720;
    description.transparent = 1;
    const uint32_t id = api::CreateBrowser(&description);
    if (id == 0) {
        Log::Warn("latency page: cannot create browser");
        return;
    }
    api::SetLayer(id, 1000);
    api::SetOpacity(id, 1.0f);
    api::SetVisible(id, 1);
    api::SetFocus(id, 1);
    Log::Info(
        "latency page created: browser " + std::to_string(id) +
        ", auto-close in " + std::to_string(g_latencyPageSeconds) + "s");
    CefPostDelayedTask(
        TID_UI,
        new LatencyPageCloseTask(id),
        g_latencyPageSeconds * 1000);
}

void RunCefThread(HMODULE module) {
    const std::filesystem::path root = std::filesystem::path(ModuleDirectory(module)) / L"AsterUI";
    g_uiRoot = root.wstring();
    LoadConfig(root);

    const std::wstring cefDll = (root / L"libcef.dll").wstring();
    HMODULE cef = LoadLibraryExW(cefDll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!cef) {
        Log::Error(
            "cannot load libcef.dll from " + Narrow(root.wstring()) +
            " (error " + std::to_string(GetLastError()) + ")");
        return;
    }

    host::ConfigureRenderer(g_gpu);
    g_manager = std::make_unique<BrowserManager>(
        Narrow(root.wstring()),
        g_maxFps.load(),
        g_sharedTexture,
        [](const std::string& json) { api::HandleHostMessage(json); });

    CefMainArgs mainArgs(GetModuleHandleW(nullptr));
    CefSettings settings;
    ConfigureCef(settings, g_uiRoot, module);
    CefRefPtr<host::AsterUiApp> app = new host::AsterUiApp();
    Log::Info(std::string("in-process CEF initializing, version ") + CEF_VERSION);
    if (!CefInitialize(mainArgs, settings, app, nullptr)) {
        Log::Error("CefInitialize failed");
        g_manager.reset();
        return;
    }

    std::deque<std::string> pending;
    {
        std::lock_guard<std::mutex> lock(g_pendingMutex);
        g_ready.store(true);
        pending.swap(g_pending);
    }
    api::SetHostConnected(true);
    Log::Info("in-process CEF initialized and ready");

    for (const std::string& command : pending) {
        g_manager->Execute(command);
    }
    if (g_latencyPage) {
        CreateLatencyPage();
    }
    CefPostDelayedTask(TID_UI, new HealthTask(), 2000);
    CefRunMessageLoop();

    g_ready.store(false);
    g_beginFramePending.store(false);
    api::SetHostConnected(false);
    if (g_manager) {
        g_manager->CloseAll();
        g_manager.reset();
    }
    CefShutdown();
    Log::Info("in-process CEF stopped");
}

DWORD WINAPI CefThreadProc(LPVOID parameter) {
    RunCefThread(static_cast<HMODULE>(parameter));
    return 0;
}

}  // namespace

void Initialize(HMODULE module) {
    if (g_thread) {
        return;
    }
    QueryPerformanceFrequency(&g_qpcFrequency);
    g_thread = CreateThread(
        nullptr,
        0,
        &CefThreadProc,
        reinterpret_cast<LPVOID>(module),
        0,
        nullptr);
    if (!g_thread) {
        Log::Error("cannot start CEF thread");
    }
}

void Shutdown() {
    HANDLE thread = g_thread;
    if (!thread) {
        return;
    }
    if (g_ready.load()) {
        CefPostTask(TID_UI, new QuitTask());
    }
    if (WaitForSingleObject(thread, 6000) != WAIT_OBJECT_0) {
        Log::Warn("CEF thread did not exit in time");
        return;
    }
    CloseHandle(thread);
    g_thread = nullptr;
}

bool IsReady() {
    return g_ready.load();
}

uint32_t MaxBrowsers() {
    return g_maxBrowsers.load();
}

int MaxFps() {
    return g_maxFps.load();
}

bool LatencyProbeEnabled() {
    return g_latencyProbe.load();
}

bool PostCommand(const std::string& json) {
    if (!g_ready.load()) {
        std::lock_guard<std::mutex> lock(g_pendingMutex);
        if (g_pending.size() >= 256) {
            return false;
        }
        g_pending.push_back(json);
        return true;
    }
    CefPostTask(TID_UI, new CommandTask(json));
    return true;
}

void RequestBeginFrame() {
    if (!g_ready.load()) {
        return;
    }
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    const int fps = std::max(1, g_maxFps.load());
    const int64_t interval = g_qpcFrequency.QuadPart / fps;
    const int64_t last = g_lastBeginFrameQpc.load();
    if (last != 0 && now.QuadPart - last < interval) {
        return;
    }
    if (g_beginFramePending.exchange(true)) {
        return;
    }
    g_lastBeginFrameQpc.store(now.QuadPart);
    CefPostTask(TID_UI, new BeginFrameTask());
}

std::shared_ptr<FrameStore> FrameFor(uint32_t id) {
    if (!g_ready.load() || !g_manager) {
        return nullptr;
    }
    return g_manager->FrameFor(id);
}

}  // namespace asterui::nui
