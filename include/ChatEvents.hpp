#pragma once

#include <functional>
#include <string>

namespace ChatUI {

/// @brief Adds text to the chat as-is. The text can contain TextMeshPro rich text tags.
void AddRawMessage(std::string const& text);

/// @brief Adds a viewer chat line: "<username>: <message>" with a stable random name color.
void PushUserMessage(std::string const& username, std::string const& message);

/// @brief Adds a highlighted event line (subscriptions, bits, Super Chats, gifts).
void PushEventMessage(std::string const& text);

/// @brief Adds a grey status line. The same status is not repeated within a short time.
void PushStatusMessage(std::string const& text);

/// @brief Sleeps for the given time, but stops early when keepRunning() returns false.
/// @return keepRunning() when the sleep ends.
bool SleepFor(std::function<bool()> const& keepRunning, int milliseconds);

}
