#include "ChatEvents.hpp"

#include "ChatBuilder.hpp"
#include "ChatObject.hpp"
#include "logging.hpp"

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

namespace ChatUI {
namespace {

std::set<std::string> const kBlacklist = {"streamelements", "nightbot"};

std::map<std::string, std::string> usersColorCache;
std::mutex colorMutex;

std::string lastStatusText;
std::chrono::steady_clock::time_point lastStatusTime;
std::mutex statusMutex;

template <typename T>
std::string IntToHex(T value, size_t width = sizeof(T) * 2) {
    std::stringstream ss;
    ss << "#" << std::setfill('0') << std::setw(width) << std::hex << (value | 0) << "ff";
    return ss.str();
}

} // namespace

void AddRawMessage(std::string const& text) {
    if (!chatHandler)
        return;
    ChatObject chatObject = {};
    chatObject.Text = text;
    chatObject.GameObject = nullptr;
    chatHandler->AddChatObject(chatObject);
}

void PushUserMessage(std::string const& username, std::string const& message) {
    if (kBlacklist.count(username)) {
        INFO("Chat: Blacklisted user {} sent the message: {}", username, message);
        return;
    }
    INFO("Chat: User {} sent the message: {}", username, message);

    std::string color;
    {
        std::lock_guard<std::mutex> guard(colorMutex);
        auto it = usersColorCache.find(username);
        if (it == usersColorCache.end()) {
            it = usersColorCache.emplace(username, IntToHex(rand() % 0x1000000, 6)).first;
        }
        color = it->second;
    }

    AddRawMessage("<color=" + color + ">" + username + "</color>: " + message);
}

void PushEventMessage(std::string const& text) {
    INFO("Chat event: {}", text);
    AddRawMessage("<color=#FFB300FF>" + text + "</color>");
}

void PushStatusMessage(std::string const& text) {
    {
        std::lock_guard<std::mutex> guard(statusMutex);
        auto now = std::chrono::steady_clock::now();
        if (text == lastStatusText && now - lastStatusTime < std::chrono::seconds(60)) {
            return;
        }
        lastStatusText = text;
        lastStatusTime = now;
    }
    INFO("Chat status: {}", text);
    AddRawMessage("<color=#BFBFBFFF>" + text + "</color>");
}

bool SleepFor(std::function<bool()> const& keepRunning, int milliseconds) {
    auto const end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
    while (std::chrono::steady_clock::now() < end) {
        if (!keepRunning())
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return keepRunning();
}

}
