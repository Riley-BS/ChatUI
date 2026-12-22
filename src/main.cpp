#include "main.hpp"

#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "beatsaber-hook/shared/utils/il2cpp-utils.hpp"

#include "custom-types/shared/register.hpp"

#include "TwitchIRC/TwitchIRCClient.hpp"
#include "TwitchIRC/IRCSocket.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"

#include "HMUI/ViewController.hpp"
#include "HMUI/Touchable.hpp"
#include "bsml/shared/BSML.hpp"

#include "UnityEngine/SceneManagement/Scene.hpp"
#include "UnityEngine/SceneManagement/SceneManager.hpp"

#include "CustomTypes/ChatHandler.hpp"
#include "ChatBuilder.hpp"
#include "ChatEvents.hpp"
#include "TikTok/TikTokBridge.hpp"
#include "YouTube/YouTubeChat.hpp"
#include "logging.hpp"
#include "ModConfig.hpp"
#include "ModSettingsViewController.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>

namespace {

constexpr int kPlatformTwitch = 0;
constexpr int kPlatformYouTube = 1;
constexpr int kPlatformTikTok = 2;

std::atomic<bool> threadRunning{false};

int CurrentPlatform() {
    std::string platform = getModConfig().Platform.GetValue();
    std::transform(platform.begin(), platform.end(), platform.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (platform == "youtube" || platform == "yt" || platform == "1") return kPlatformYouTube;
    if (platform == "tiktok" || platform == "2") return kPlatformTikTok;
    return kPlatformTwitch;
}

std::string get_tag(IRCMessage const& ircMessage, std::string const& tagName) {
    auto tagIt = ircMessage.tags.find(tagName);
    if (tagIt == ircMessage.tags.end()) return "";
    return tagIt->second;
}

std::string get_user_name(IRCMessage const& ircMessage) {
    std::string username = get_tag(ircMessage, "display-name");
    if (!username.empty()) return username;

    username = get_tag(ircMessage, "login");
    if (!username.empty()) return username;

    return ircMessage.prefix.nick;
}

bool should_show_event_messages() {
    return getModConfig().ShowEventMessages.GetValue();
}

int parse_tier_number(std::string const& plan) {
    if (plan == "Prime") return 1;
    if (plan == "1000") return 1;
    if (plan == "2000") return 2;
    if (plan == "3000") return 3;
    return 1;
}

void OnChatMessage(IRCMessage ircMessage, TwitchIRCClient* client) {
    (void)client;
    if (ircMessage.parameters.empty()) return;
    std::string username = ircMessage.prefix.nick;
    std::string message = ircMessage.parameters.back();
    ChatUI::PushUserMessage(username, message);
}

void OnUserNotice(IRCMessage ircMessage, TwitchIRCClient* client) {
    (void)client;
    if (!should_show_event_messages()) return;

    std::string msgId = get_tag(ircMessage, "msg-id");
    if (msgId.empty()) return;

    std::string systemMessage = get_tag(ircMessage, "system-msg");
    if (!systemMessage.empty()) {
        ChatUI::PushEventMessage(systemMessage);
        return;
    }

    int tier = parse_tier_number(get_tag(ircMessage, "msg-param-sub-plan"));

    if (msgId == "sub" || msgId == "resub") {
        ChatUI::PushEventMessage(get_user_name(ircMessage) + " subscribed with Tier " + std::to_string(tier));
        return;
    }

    if (msgId == "subgift" || msgId == "anonsubgift") {
        std::string gifter = msgId == "anonsubgift" ? "Someone" : get_user_name(ircMessage);
        std::string recipient = get_tag(ircMessage, "msg-param-recipient-display-name");
        if (recipient.empty()) recipient = "someone";
        ChatUI::PushEventMessage(gifter + " gifted " + recipient + " a Tier " + std::to_string(tier) + " Subscription");
        return;
    }
}

void OnBitsMessage(IRCMessage ircMessage, TwitchIRCClient* client) {
    (void)client;
    if (!should_show_event_messages()) return;
    std::string bitsText = get_tag(ircMessage, "bits");
    if (bitsText.empty()) return;

    int bits = 0;
    try {
        bits = std::stoi(bitsText);
    } catch (...) {
        return;
    }
    if (bits <= 0) return;

    ChatUI::PushEventMessage(get_user_name(ircMessage) + " cheered " + std::to_string(bits) + " Bits!");
}

void OnFollowFallback(IRCMessage ircMessage, TwitchIRCClient* client) {
    (void)client;
    if (!should_show_event_messages()) return;
    if (ircMessage.parameters.empty()) return;

    std::string message = ircMessage.parameters.back();
    auto markerPos = message.find(" is now following");
    if (markerPos == std::string::npos) return;

    std::string username = message.substr(0, markerPos);
    while (!username.empty() && std::isspace(static_cast<unsigned char>(username.back()))) username.pop_back();
    if (username.empty()) return;
    ChatUI::PushEventMessage(username + " is now following you");
}

#define JOIN_RETRY_DELAY 3000
#define CONNECT_RETRY_DELAY 15000

void RunTwitchSession() {
    auto keepRunning = [] { return threadRunning.load() && CurrentPlatform() == kPlatformTwitch; };
    if (!keepRunning()) return;

    INFO("Twitch Chat: thread started");
    TwitchIRCClient client = TwitchIRCClient();
    std::string currentChannel = "";
    using namespace std::chrono;
    milliseconds lastJoinTry = 0ms;
    milliseconds lastConnectTry = 0ms;
    bool wasConnected = false;
    while (keepRunning()) {
        auto currentTime = duration_cast<milliseconds>(high_resolution_clock::now().time_since_epoch());
        if (client.Connected()) {
            std::string targetChannel = getModConfig().Channel.GetValue();
            if (currentChannel != targetChannel) {
                if ((currentTime - lastJoinTry).count() > JOIN_RETRY_DELAY) {
                    lastJoinTry = currentTime;
                    if (client.JoinChannel(targetChannel)) {
                        currentChannel = targetChannel;
                        INFO("Twitch Chat: Joined Channel {}!", currentChannel);
                        ChatUI::AddRawMessage("<color=#FFFFFFFF>Joined Channel:</color> <color=#FFB300FF>" + currentChannel + "</color>");
                    }
                }
            }
            client.ReceiveData();
        } else {
            if (wasConnected) {
                wasConnected = false;
                INFO("Twitch Chat: Disconnected!");
                ChatUI::AddRawMessage("<color=#FF0000FF>Disconnected!</color>");
            }
            if ((currentTime - lastConnectTry).count() > CONNECT_RETRY_DELAY) {
                INFO("Twitch Chat: Connecting...");
                lastConnectTry = currentTime;
                if (client.InitSocket()) {
                    if (client.Connect()) {
                        if (client.Login("justinfan" + std::to_string(1030307 + rand() % 1030307))) {
                            wasConnected = true;
                            ChatUI::AddRawMessage("<color=#FFFFFFFF>Logged In!</color>");
                            INFO("Twitch Chat: Logged In!");
                            client.ClearIRCCommands();
                            client.HookIRCCommand("PRIVMSG", OnChatMessage);
                            client.HookIRCCommand("PRIVMSG", OnBitsMessage);
                            client.HookIRCCommand("PRIVMSG", OnFollowFallback);
                            client.HookIRCCommand("USERNOTICE", OnUserNotice);
                            currentChannel = "";
                        }
                    }
                }
            }
        }
        std::this_thread::yield();
    }
    if (wasConnected) {
        INFO("Twitch Chat: Disconnected!");
        if (keepRunning()) {
            ChatUI::AddRawMessage("<color=#FF0000FF>Disconnected!</color>");
        }
    }
    client.Disconnect();
    INFO("Twitch Chat: thread stopped");
}

void ChatServiceThread() {
    bool expected = false;
    if (!threadRunning.compare_exchange_strong(expected, true)) return;
    INFO("Chat: thread started");
    while (threadRunning.load()) {
        int platform = CurrentPlatform();
        if (platform == kPlatformYouTube) {
            ChatUI::YouTube::Run([] { return threadRunning.load() && CurrentPlatform() == kPlatformYouTube; });
        } else if (platform == kPlatformTikTok) {
            ChatUI::TikTok::Run([] { return threadRunning.load() && CurrentPlatform() == kPlatformTikTok; });
        } else {
            RunTwitchSession();
        }
        // Small pause before a platform switch or a restart of the same reader.
        for (int i = 0; i < 5 && threadRunning.load(); i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    threadRunning.store(false);
    INFO("Chat: thread stopped");
}

} // namespace

MAKE_HOOK_MATCH(SceneManager_Internal_ActiveSceneChanged,
                &UnityEngine::SceneManagement::SceneManager::Internal_ActiveSceneChanged,
                void, UnityEngine::SceneManagement::Scene prevScene, UnityEngine::SceneManagement::Scene nextScene) {
    SceneManager_Internal_ActiveSceneChanged(prevScene, nextScene);
    if(nextScene.IsValid()) {
        std::string sceneName = nextScene.get_name();
        if(sceneName == "MainMenu") {
            BSML::MainThreadScheduler::ScheduleAfterTime(
                0.25f,
                [] {
                    if(!chatHandler)
                        CreateChatGameObject();
                    if (!threadRunning)
                        std::thread (ChatServiceThread).detach();
                }
            );
        }
    }
}


#pragma region Mod setup
/// @brief Called at the early stages of game loading
/// @param info
/// @return
MOD_EXPORT_FUNC void setup(CModInfo& info) {
    info.id = MOD_ID;
    info.version = VERSION;
    info.version_long = 0;
    modInfo.assign(info);

    getModConfig().Init(modInfo);
    INFO("Completed setup!");
}

/// @brief Called later on in the game loading - a good time to install function hooks
/// @return
MOD_EXPORT_FUNC void late_load() {
    il2cpp_functions::Init();
    custom_types::Register::AutoRegister();
    BSML::Init();

    BSML::Register::RegisterSettingsMenu("ChatUI", DidActivate, false);
    INFO("Installing hooks...");
    INSTALL_HOOK(Logger, SceneManager_Internal_ActiveSceneChanged);
    INFO("Installed all hooks!");
}
#pragma endregion
