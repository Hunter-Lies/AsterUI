#include "asi/input.h"

#include "asi/api.h"
#include "asi/nui.h"
#include "common/clock.h"
#include "common/log.h"

#include <nlohmann/json.hpp>

#include <dxgi.h>
#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <cwchar>
#include <iterator>
#include <string>

namespace asterui::input {

namespace {

enum class EventKind {
    MouseMove,
    MouseButton,
    Wheel,
    Key,
    Char,
};

struct InputEvent {
    EventKind kind = EventKind::MouseMove;
    uint32_t browser = 0;
    int x = 0;
    int y = 0;
    int button = 0;
    int dx = 0;
    int dy = 0;
    int keyCode = 0;
    int scanCode = 0;
    int charCode = 0;
    int mods = 0;
    bool up = false;
};

int Modifiers();
bool Enqueue(InputEvent event);

HWND g_window = nullptr;
WNDPROC g_original = nullptr;
bool g_installed = false;
bool g_mouseDown[3] = {false, false, false};
uint32_t g_captureBrowser = 0;
int g_captureX = 0;
int g_captureY = 0;

int ScaleCoordinate(int value, int sourceSize, int targetSize) {
    if (sourceSize <= 0 || targetSize <= 0) {
        return 0;
    }
    value = std::max(0, std::min(sourceSize - 1, value));
    return static_cast<int>(
        static_cast<int64_t>(value) * targetSize / sourceSize);
}

void SendCapturedMouseUps() {
    if (!g_captureBrowser) {
        return;
    }
    for (int button = 0; button < 3; ++button) {
        if (!g_mouseDown[button]) {
            continue;
        }
        Enqueue({
            EventKind::MouseButton,
            g_captureBrowser,
            g_captureX,
            g_captureY,
            button, 0, 0, 0, 0, 0, Modifiers(), true});
        g_mouseDown[button] = false;
    }
    g_captureBrowser = 0;
}

int Modifiers() {
    int result = 0;
    if (GetKeyState(VK_SHIFT) & 0x8000) result |= 2;
    if (GetKeyState(VK_CONTROL) & 0x8000) result |= 4;
    if (GetKeyState(VK_MENU) & 0x8000) result |= 8;
    return result;
}

// Input is routed straight into the in-process CEF UI thread: the old
// queue/sender-thread/named-pipe hop is gone.
bool Enqueue(InputEvent event) {
    if (!nui::IsReady()) {
        return false;
    }
    nlohmann::json value = {{"type", "input"}, {"browser", event.browser}};
    switch (event.kind) {
    case EventKind::MouseMove:
        value["kind"] = "mouseMove";
        value["x"] = event.x;
        value["y"] = event.y;
        value["mods"] = event.mods;
        break;
    case EventKind::MouseButton:
        value["kind"] = "mouseButton";
        value["x"] = event.x;
        value["y"] = event.y;
        value["button"] = event.button;
        value["up"] = event.up;
        value["clicks"] = 1;
        value["mods"] = event.mods;
        break;
    case EventKind::Wheel:
        value["kind"] = "wheel";
        value["x"] = event.x;
        value["y"] = event.y;
        value["dx"] = event.dx;
        value["dy"] = event.dy;
        value["mods"] = event.mods;
        break;
    case EventKind::Key:
        value["kind"] = "key";
        value["keyCode"] = event.keyCode;
        value["scanCode"] = event.scanCode;
        value["up"] = event.up;
        value["mods"] = event.mods;
        break;
    case EventKind::Char:
        value["kind"] = "char";
        value["charCode"] = event.charCode;
        value["mods"] = event.mods;
        break;
    }
    if (nui::LatencyProbeEnabled()) {
        value["t0"] = NowMs();
    }
    return nui::PostCommand(value.dump());
}

LRESULT CALLBACK WindowProc(
    HWND window,
    UINT message,
    WPARAM wParam,
    LPARAM lParam) {
    if (message == WM_KILLFOCUS) {
        SendCapturedMouseUps();
        return CallWindowProcW(g_original, window, message, wParam, lParam);
    }
    const uint32_t browser = api::FocusedBrowserId();
    const auto record = browser ? api::FindBrowser(browser) : nullptr;
    if (!record || !nui::IsReady()) {
        return CallWindowProcW(g_original, window, message, wParam, lParam);
    }
    if (message == WM_SETCURSOR) {
        SetCursor(nullptr);
        return TRUE;
    }

    RECT client = {};
    GetClientRect(window, &client);
    const int width = std::max(1L, client.right);
    const int height = std::max(1L, client.bottom);
    const int browserWidth = std::max(1u, record->width);
    const int browserHeight = std::max(1u, record->height);
    const int x = ScaleCoordinate(GET_X_LPARAM(lParam), width, browserWidth);
    const int y = ScaleCoordinate(GET_Y_LPARAM(lParam), height, browserHeight);
    if (message == WM_MOUSEMOVE) {
        if (g_captureBrowser == browser) {
            g_captureX = x;
            g_captureY = y;
        }
        return Enqueue({
            EventKind::MouseMove,
            browser,
            x,
            y,
            0, 0, 0, 0, 0, 0, Modifiers()}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    // Windows turns a fast second button press into WM_*BUTTONDBLCLK instead
    // of WM_*BUTTONDOWN; treat it as a normal press so the page still receives
    // the mousedown (hold, release, quick press again used to be swallowed).
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ||
        message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ||
        message == WM_MBUTTONDOWN || message == WM_MBUTTONUP ||
        message == WM_LBUTTONDBLCLK || message == WM_RBUTTONDBLCLK ||
        message == WM_MBUTTONDBLCLK) {
        int button = 0;
        if (message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ||
            message == WM_RBUTTONDBLCLK) button = 2;
        if (message == WM_MBUTTONDOWN || message == WM_MBUTTONUP ||
            message == WM_MBUTTONDBLCLK) button = 1;
        const bool up =
            message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP;
        if (!up) {
            g_mouseDown[button] = true;
            g_captureBrowser = browser;
            g_captureX = x;
            g_captureY = y;
        } else {
            g_mouseDown[button] = false;
            g_captureX = x;
            g_captureY = y;
        }
        return Enqueue({
            EventKind::MouseButton,
            browser,
            x,
            y,
            button, 0, 0, 0, 0, 0, Modifiers(), up}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    if (message == WM_MOUSEWHEEL) {
        POINT point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(window, &point);
        return Enqueue({
            EventKind::Wheel,
            browser,
            ScaleCoordinate(point.x, width, browserWidth),
            ScaleCoordinate(point.y, height, browserHeight),
            0,
            0,
            GET_WHEEL_DELTA_WPARAM(wParam),
            0, 0, 0,
            Modifiers()}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    if (message == WM_MOUSEHWHEEL) {
        POINT point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(window, &point);
        return Enqueue({
            EventKind::Wheel,
            browser,
            ScaleCoordinate(point.x, width, browserWidth),
            ScaleCoordinate(point.y, height, browserHeight),
            0,
            GET_WHEEL_DELTA_WPARAM(wParam),
            0,
            0, 0, 0,
            Modifiers()}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    if (message == WM_KEYDOWN || message == WM_KEYUP ||
        message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) {
        const bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
        return Enqueue({
            EventKind::Key,
            browser,
            0, 0, 0, 0, 0,
            static_cast<int>(wParam),
            static_cast<int>((lParam >> 16) & 0xff),
            0,
            Modifiers(),
            up}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    if (message == WM_CHAR) {
        return Enqueue({
            EventKind::Char,
            browser,
            0, 0, 0, 0, 0, 0, 0,
            static_cast<int>(wParam),
            Modifiers()}) ? 0 : CallWindowProcW(
                g_original, window, message, wParam, lParam);
    }
    return CallWindowProcW(g_original, window, message, wParam, lParam);
}

}  // namespace

void EnsureWindow(void* swapChainPointer) {
    if (g_installed || !swapChainPointer) {
        return;
    }
    auto* swapChain = static_cast<IDXGISwapChain*>(swapChainPointer);
    DXGI_SWAP_CHAIN_DESC description = {};
    if (FAILED(swapChain->GetDesc(&description)) || !description.OutputWindow) {
        return;
    }
    // Do not subclass Rockstar's auxiliary helper swap chains, the hook's own
    // hidden dummy window, or hidden helper windows that are not the game's
    // own window.
    wchar_t className[128] = {};
    if (GetClassNameW(
            description.OutputWindow,
            className,
            static_cast<int>(std::size(className))) != 0) {
        if (std::wcsstr(className, L"TEMPWINDOW") ||
            std::wcsstr(className, L"RGSCD3D") ||
            std::wcsstr(className, L"AsterUIDummy")) {
            return;
        }
        if (!IsWindowVisible(description.OutputWindow) &&
            _wcsicmp(className, L"grcWindow") != 0) {
            return;
        }
    }
    g_window = description.OutputWindow;
    g_original = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(
            g_window,
            GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(&WindowProc)));
    if (g_original) {
        g_installed = true;
        Log::Info("input hook installed");
    } else {
        Log::Warn("input hook failed");
    }
}

void Shutdown() {
    if (g_installed && g_window && g_original) {
        SetWindowLongPtrW(
            g_window,
            GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(g_original));
    }
    g_captureBrowser = 0;
    g_mouseDown[0] = g_mouseDown[1] = g_mouseDown[2] = false;
    g_window = nullptr;
    g_original = nullptr;
    g_installed = false;
}

}  // namespace asterui::input
