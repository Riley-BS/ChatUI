#pragma once

#include <functional>

namespace ChatUI::TikTok {

/// @brief Reads chat lines from a TikTok bridge program on a PC.
/// @details The bridge sends newline separated JSON lines over TCP. See bridge/tiktok_bridge.py.
/// Blocking loop. Runs until keepRunning() returns false.
void Run(std::function<bool()> const& keepRunning);

}
