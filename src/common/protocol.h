#pragma once

#include <asterui/asterui.h>

#include <cstddef>
#include <cstdint>

namespace asterui {

inline constexpr uint32_t kApiVersion = ASTERUI_API_VERSION;
inline constexpr uint32_t kApiBytes = ASTERUI_API_BYTES;
inline constexpr uint32_t kBrowserDescBytes = ASTERUI_BROWSER_DESC_BYTES;
inline constexpr uint32_t kProtocolVersion = ASTERUI_PROTOCOL_VERSION;
inline constexpr uint32_t kMaxBrowsers = 8;
inline constexpr uint32_t kMaxMessageBytes = 1024 * 1024;

using BrowserDesc = ::AsterBrowserDesc;

static_assert(sizeof(BrowserDesc) == kBrowserDescBytes, "BrowserDesc ABI changed");
static_assert(offsetof(BrowserDesc, url) == 8, "BrowserDesc.url ABI changed");
static_assert(offsetof(BrowserDesc, width) == 16, "BrowserDesc.width ABI changed");
static_assert(offsetof(BrowserDesc, height) == 20, "BrowserDesc.height ABI changed");
static_assert(offsetof(BrowserDesc, transparent) == 24, "BrowserDesc.transparent ABI changed");

}  // namespace asterui
