#pragma once

namespace asterui::present {

// Installs a swap-chain vtable hook on IDXGISwapChain::Present / Present1 so
// AsterUI renders and requests CEF frames before the game's Present call,
// without going through ScriptHookV's present callback.
bool Install();
void Uninstall();
bool IsInstalled();

}  // namespace asterui::present
