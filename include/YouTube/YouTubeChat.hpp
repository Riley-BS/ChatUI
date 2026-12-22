#pragma once

#include <functional>

namespace ChatUI::YouTube {

/// @brief Reads YouTube live chat for the configured video, URL, or @handle.
/// @details Blocking loop. Runs until keepRunning() returns false.
void Run(std::function<bool()> const& keepRunning);

}
