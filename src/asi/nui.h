#pragma once

#include "common/frame_store.h"

#include <cstdint>
#include <memory>
#include <string>
#include <windows.h>

namespace asterui::nui {

// Starts the in-process CEF thread. Safe to call from DllMain: the actual
// CEF initialization happens on a dedicated thread.
void Initialize(HMODULE module);
void Shutdown();

bool IsReady();
uint32_t MaxBrowsers();
int MaxFps();
bool LatencyProbeEnabled();

// Thread-safe. Commands use the same JSON schema the old pipe protocol used
// (create/state/navigate/event/input/destroy/shutdown). Commands posted before
// CEF finishes initializing are queued and replayed in order.
bool PostCommand(const std::string& json);

// Called once per game Present. Requests a CEF BeginFrame (throttled to the
// configured maxFps) so the browser composites tied to the game frame rate.
void RequestBeginFrame();

// Latest published frame for a browser, readable from any thread.
std::shared_ptr<FrameStore> FrameFor(uint32_t id);

}  // namespace asterui::nui
