// AsterUI.Host.exe is the CEF secondary-process executable for the in-process
// AsterUI browser. CEF launches this binary with --type=renderer /
// --type=gpu-process / --type=utility; it must run CefExecuteProcess as early
// as possible and exit with its result. The browser process now lives inside
// AsterUI.asi (the game process).

#include "host/app.h"

#include "include/cef_app.h"

#include <windows.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    CefMainArgs mainArgs(instance);
    CefRefPtr<asterui::host::AsterUiApp> app = new asterui::host::AsterUiApp();
    return CefExecuteProcess(mainArgs, app, nullptr);
}
