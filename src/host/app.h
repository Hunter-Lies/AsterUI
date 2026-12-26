#pragma once

#include "include/cef_app.h"
#include "include/cef_command_line.h"
#include "include/cef_render_process_handler.h"

namespace asterui::host {

// Selects GPU compositing for the in-process browser process before
// CefInitialize. When false the renderer runs software-only.
void ConfigureRenderer(bool gpu);

class AsterUiApp final : public CefApp,
                        public CefRenderProcessHandler {
public:
    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override {
        return this;
    }

    void OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) override;
    void OnBeforeCommandLineProcessing(
        const CefString& process_type,
        CefRefPtr<CefCommandLine> command_line) override;
    void OnContextCreated(
        CefRefPtr<CefBrowser> browser,
        CefRefPtr<CefFrame> frame,
        CefRefPtr<CefV8Context> context) override;

private:
    IMPLEMENT_REFCOUNTING(AsterUiApp);
};

}  // namespace asterui::host
