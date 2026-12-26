#pragma once

#include <cstdint>

namespace asterui::renderer {

void Present(void* swapChain);
void Shutdown();

// Called on the CEF UI thread from CefRenderHandler::OnAcceleratedPaint. Opens
// the shared texture on the game's D3D11 device and copies it into a texture
// owned by the renderer. Returns false when the browser must fall back to
// software frames.
bool IngestSharedTexture(uint32_t browser, void* sharedHandle, int cefColorType);

// Thread-safe. Returns true once when the game device failed to open the
// browser's bridged shared texture (for example when CEF's GPU process runs on
// a different adapter than the game on a hybrid laptop); the CEF UI thread
// polls this from its health check and switches that browser to software.
bool TakeSharedOpenFailure(uint32_t browser);

}  // namespace asterui::renderer
