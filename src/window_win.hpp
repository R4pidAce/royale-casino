#pragma once

#include <string>

namespace bj {

// Opens `url` in a native window backed by the Edge WebView2 runtime and blocks until
// the window is closed. Returns false (with a reason) if the window could not be created.
bool runGameWindow(const std::wstring& url, std::wstring& error);

}  // namespace bj
