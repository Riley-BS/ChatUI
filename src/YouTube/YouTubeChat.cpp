#include "YouTube/YouTubeChat.hpp"

#include "ChatEvents.hpp"
#include "Http/HttpClient.hpp"
#include "ModConfig.hpp"
#include "logging.hpp"

#include "rapidjson/document.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

namespace ChatUI::YouTube {
namespace {

using namespace rapidjson;

constexpr char const* kCookieHeader = "CONSENT=YES+cb.20210328-17-p0.en+FX+000; SOCS=CAI";
constexpr int kRetryDelayMs = 15000;
constexpr int kMinPollMs = 1000;
constexpr int kMaxPollMs = 15000;
constexpr int kDefaultPollMs = 5000;

// ---------------------------------------------------------------- text helpers

std::string Trim(std::string const& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) begin++;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) end--;
    return text.substr(begin, end - begin);
}

std::string ToLower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

bool IsVideoIdChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
}

bool LooksLikeVideoId(std::string const& text) {
    if (text.size() != 11) return false;
    for (char c : text) {
        if (!IsVideoIdChar(c)) return false;
    }
    return true;
}

std::string ExtractVideoIdFromText(std::string const& text) {
    static char const* markers[] = {"v=", "youtu.be/", "/live/", "/shorts/", "/embed/"};
    for (char const* marker : markers) {
        size_t markerLen = std::char_traits<char>::length(marker);
        size_t pos = 0;
        while ((pos = text.find(marker, pos)) != std::string::npos) {
            size_t start = pos + markerLen;
            if (start + 11 <= text.size()) {
                std::string candidate = text.substr(start, 11);
                bool valid = true;
                for (char c : candidate) {
                    if (!IsVideoIdChar(c)) {
                        valid = false;
                        break;
                    }
                }
                bool boundary = (start + 11 == text.size()) || !IsVideoIdChar(text[start + 11]);
                if (valid && boundary) return candidate;
            }
            pos = start;
        }
    }
    return "";
}

std::string JsonEscape(std::string const& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

// ---------------------------------------------------------------- page parsing

bool ParseJson(char const* data, size_t size, Document& doc) {
    doc.Parse(data, size);
    return !doc.HasParseError() && doc.IsObject();
}

// Finds the JSON object that starts at the first '{' after searchFrom.
bool ExtractJsonObjectAfter(std::string const& text, size_t searchFrom, std::string& outJson) {
    size_t brace = text.find('{', searchFrom);
    if (brace == std::string::npos) return false;
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (size_t i = brace; i < text.size(); i++) {
        char c = text[i];
        if (inString) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') {
            inString = true;
        } else if (c == '{') {
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth == 0) {
                outJson.assign(text, brace, i - brace + 1);
                return true;
            }
        }
    }
    return false;
}

// Finds ytInitialData in a YouTube HTML page and parses it.
bool ExtractYtInitialData(std::string const& html, Document& doc) {
    size_t pos = 0;
    while ((pos = html.find("ytInitialData", pos)) != std::string::npos) {
        size_t assign = html.find('=', pos);
        if (assign != std::string::npos && assign - pos < 120) {
            std::string json;
            if (ExtractJsonObjectAfter(html, assign, json) && ParseJson(json.data(), json.size(), doc)) {
                return true;
            }
        }
        pos += 13;
    }
    return false;
}

std::string FindQuotedValue(std::string const& text, std::string const& key) {
    std::string pattern = "\"" + key + "\":\"";
    size_t pos = text.find(pattern);
    if (pos == std::string::npos) return "";
    size_t start = pos + pattern.size();
    size_t end = start;
    while (end < text.size()) {
        char c = text[end];
        if (c == '\\') {
            end += 2;
            continue;
        }
        if (c == '"') break;
        end++;
    }
    if (end >= text.size()) return "";
    return text.substr(start, end - start);
}

// ---------------------------------------------------------------- rapidjson helpers

Value const* GetMember(Value const& value, char const* key) {
    if (!value.IsObject()) return nullptr;
    auto it = value.FindMember(key);
    if (it == value.MemberEnd()) return nullptr;
    return &it->value;
}

std::string GetString(Value const& value) {
    if (!value.IsString()) return "";
    return std::string(value.GetString(), value.GetStringLength());
}

std::string EmojiText(Value const& emoji) {
    if (auto acc = GetMember(emoji, "accessibility")) {
        if (auto data = GetMember(*acc, "accessibilityData")) {
            if (auto label = GetMember(*data, "label")) {
                std::string text = GetString(*label);
                if (!text.empty()) return text;
            }
        }
    }
    if (auto shortcuts = GetMember(emoji, "shortcuts")) {
        if (shortcuts->IsArray() && !shortcuts->Empty()) {
            std::string text = GetString((*shortcuts)[0]);
            if (!text.empty()) return text;
        }
    }
    if (auto id = GetMember(emoji, "emojiId")) {
        return GetString(*id);
    }
    return "";
}

// Reads TextNode: "simpleText" or "runs" (text runs and emoji runs).
std::string GetText(Value const& value) {
    if (value.IsString()) return GetString(value);
    if (!value.IsObject()) return "";

    if (auto simple = GetMember(value, "simpleText")) {
        return GetString(*simple);
    }
    std::string out;
    if (auto runs = GetMember(value, "runs")) {
        if (runs->IsArray()) {
            for (auto const& run : runs->GetArray()) {
                if (auto text = GetMember(run, "text")) {
                    out += GetString(*text);
                } else if (auto emoji = GetMember(run, "emoji")) {
                    out += EmojiText(*emoji);
                }
            }
        }
    }
    return out;
}

std::string MemberText(Value const& object, char const* key) {
    auto member = GetMember(object, key);
    return member ? GetText(*member) : "";
}

// Walks the JSON tree and returns the first object with the given key.
Value const* FindObjectByKey(Value const& value, char const* key) {
    if (value.IsObject()) {
        for (auto it = value.MemberBegin(); it != value.MemberEnd(); ++it) {
            if (it->name == key && it->value.IsObject()) return &it->value;
            if (auto found = FindObjectByKey(it->value, key)) return found;
        }
    } else if (value.IsArray()) {
        for (auto const& item : value.GetArray()) {
            if (auto found = FindObjectByKey(item, key)) return found;
        }
    }
    return nullptr;
}

// Walks the JSON tree and returns the first "liveChatRenderer" object that has continuations.
Value const* FindLiveChatRenderer(Value const& value) {
    if (value.IsObject()) {
        for (auto it = value.MemberBegin(); it != value.MemberEnd(); ++it) {
            if (it->name == "liveChatRenderer" && it->value.IsObject() && GetMember(it->value, "continuations")) {
                return &it->value;
            }
            if (auto found = FindLiveChatRenderer(it->value)) return found;
        }
    } else if (value.IsArray()) {
        for (auto const& item : value.GetArray()) {
            if (auto found = FindLiveChatRenderer(item)) return found;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------- continuation helpers

struct Continuation {
    std::string token;
    int timeoutMs = 0;
};

Continuation ReadContinuationData(Value const& node) {
    Continuation out;
    if (!node.IsObject()) return out;
    static char const* keys[] = {
        "reloadContinuationData",
        "invalidationContinuationData",
        "timedContinuationData",
        "liveChatReplayContinuationData",
    };
    for (char const* key : keys) {
        auto data = GetMember(node, key);
        if (!data) continue;
        auto token = GetMember(*data, "continuation");
        if (!token || !token->IsString()) continue;
        out.token = GetString(*token);
        if (auto timeout = GetMember(*data, "timeoutMs")) {
            if (timeout->IsInt64()) out.timeoutMs = static_cast<int>(timeout->GetInt64());
            else if (timeout->IsInt()) out.timeoutMs = timeout->GetInt();
            else if (timeout->IsString()) {
                try {
                    out.timeoutMs = std::stoi(GetString(*timeout));
                } catch (...) {
                    out.timeoutMs = 0;
                }
            }
        }
        return out;
    }
    return out;
}

// Reads the next token from a "continuations" array.
Continuation GetNextContinuation(Value const& container) {
    Continuation out;
    auto list = GetMember(container, "continuations");
    if (!list || !list->IsArray()) return out;
    for (auto const& item : list->GetArray()) {
        auto data = ReadContinuationData(item);
        if (!data.token.empty()) return data;
    }
    return out;
}

// Reads the "Live chat" (all messages) token from a liveChatHeaderRenderer.
std::string FindLiveChatTokenInHeader(Value const& headerRenderer) {
    auto viewSelector = GetMember(headerRenderer, "viewSelector");
    if (!viewSelector) return "";
    auto sortFilter = GetMember(*viewSelector, "sortFilterSubMenuRenderer");
    if (!sortFilter) return "";
    auto subMenu = GetMember(*sortFilter, "subMenuItems");
    if (!subMenu || !subMenu->IsArray()) return "";

    std::string fallback;
    int index = 0;
    for (auto const& item : subMenu->GetArray()) {
        auto cont = GetMember(item, "continuation");
        if (cont) {
            auto data = ReadContinuationData(*cont);
            if (!data.token.empty()) {
                std::string title = ToLower(MemberText(item, "title"));
                if (!title.empty() && title.find("top") == std::string::npos) {
                    return data.token;
                }
                if (index >= 1 && fallback.empty()) {
                    fallback = data.token;
                }
            }
        }
        index++;
    }
    return fallback;
}

std::string FindLiveChatTokenInRenderer(Value const& renderer) {
    auto header = GetMember(renderer, "header");
    if (!header) return "";
    auto headerRenderer = GetMember(*header, "liveChatHeaderRenderer");
    if (!headerRenderer) return "";
    return FindLiveChatTokenInHeader(*headerRenderer);
}

// ---------------------------------------------------------------- session bootstrap

struct Session {
    std::string videoId;
    std::string apiKey;
    std::string clientVersion = "2.20241101.00.00";
    std::string visitorData;
    std::string baseContinuation;
    std::string liveContinuation;
};

// @param definitive Set to true when the page explains why the chat is not available.
bool FetchChatPage(std::string const& html, Session& session, std::string& error, bool& definitive) {
    definitive = false;
    Document doc;
    if (!ExtractYtInitialData(html, doc)) {
        error = "YouTube: chat page has no data";
        return false;
    }
    Value const* renderer = FindLiveChatRenderer(doc);
    if (!renderer) {
        error = "YouTube: live chat not found. Is the stream live and is chat enabled?";
        // YouTube explains why: for example "Chat is disabled for this live stream."
        if (auto messageRenderer = FindObjectByKey(doc, "messageRenderer")) {
            std::string message = MemberText(*messageRenderer, "text");
            if (!message.empty()) {
                error = "YouTube: " + message;
                definitive = true;
            }
        }
        return false;
    }
    auto base = GetNextContinuation(*renderer);
    if (base.token.empty()) {
        error = "YouTube: live chat not found. Is the stream live and is chat enabled?";
        return false;
    }
    session.baseContinuation = base.token;
    session.liveContinuation = FindLiveChatTokenInRenderer(*renderer);
    if (session.liveContinuation == session.baseContinuation) {
        session.liveContinuation.clear();
    }
    return true;
}

bool ResolveVideoId(std::string const& input, std::string& videoId, std::string& error) {
    if (LooksLikeVideoId(input)) {
        videoId = input;
        return true;
    }
    std::string fromInput = ExtractVideoIdFromText(input);
    if (!fromInput.empty()) {
        videoId = fromInput;
        return true;
    }

    std::string url = input;
    std::string lower = ToLower(input);
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) {
        if (!url.empty() && url[0] == '@') {
            url = "https://www.youtube.com/" + url + "/live";
        } else if (lower.find("youtube.com") != std::string::npos || lower.find("youtu.be") != std::string::npos) {
            url = "https://" + url;
        } else {
            url = "https://www.youtube.com/@" + url + "/live";
        }
    }

    Http::Response page = Http::Get(url, {{"Accept-Language", "en-US,en;q=0.9"}, {"Cookie", kCookieHeader}});
    if (!page.ok) {
        error = "YouTube: could not reach YouTube (" + page.error + ")";
        return false;
    }

    std::string found = ExtractVideoIdFromText(page.finalUrl);
    if (found.empty()) found = ExtractVideoIdFromText(page.body);
    if (found.empty()) {
        size_t pos = page.body.find("\"videoId\":\"");
        if (pos != std::string::npos) {
            size_t start = pos + 11;
            if (start + 11 <= page.body.size()) {
                std::string candidate = page.body.substr(start, 11);
                if (LooksLikeVideoId(candidate)) found = candidate;
            }
        }
    }
    if (found.empty()) {
        error = "YouTube: no live video found for '" + input + "'";
        return false;
    }
    videoId = found;
    return true;
}

bool Bootstrap(std::string const& input, Session& session, std::string& error) {
    std::string videoId;
    if (!ResolveVideoId(input, videoId, error)) return false;
    session.videoId = videoId;

    std::vector<Http::Header> pageHeaders = {
        {"Accept-Language", "en-US,en;q=0.9"},
        {"Cookie", kCookieHeader},
    };

    std::string pageText;
    std::string popoutUrl = "https://www.youtube.com/live_chat?is_popout=1&v=" + videoId + "&hl=en";
    Http::Response popout = Http::Get(popoutUrl, pageHeaders);
    std::string popoutError;
    bool definitive = false;
    bool found = popout.ok && FetchChatPage(popout.body, session, popoutError, definitive);
    if (found) {
        pageText = std::move(popout.body);
    } else {
        if (popout.ok && definitive) {
            // The chat page already told us why (for example "Chat is disabled for this live stream.").
            error = popoutError;
            return false;
        }
        std::string watchUrl = "https://www.youtube.com/watch?v=" + videoId + "&hl=en";
        Http::Response watch = Http::Get(watchUrl, pageHeaders);
        if (!watch.ok) {
            error = "YouTube: could not load the video page (" + watch.error + ")";
            return false;
        }
        if (!FetchChatPage(watch.body, session, error, definitive)) {
            if (popout.ok && !popoutError.empty() && popoutError.find("chat page has no data") == std::string::npos) {
                // Keep the more specific popout page error.
                error = popoutError;
            }
            return false;
        }
        pageText = std::move(watch.body);
    }

    session.apiKey = FindQuotedValue(pageText, "INNERTUBE_API_KEY");
    std::string version = FindQuotedValue(pageText, "INNERTUBE_CLIENT_VERSION");
    if (!version.empty()) session.clientVersion = version;
    session.visitorData = FindQuotedValue(pageText, "VISITOR_DATA");
    if (session.visitorData.empty()) session.visitorData = FindQuotedValue(pageText, "visitorData");
    return true;
}

// ---------------------------------------------------------------- live chat polling

struct ChatBatch {
    enum class Kind { Text, Event };
    struct Message {
        Kind kind;
        std::string author;
        std::string text;
    };

    std::vector<Message> messages;
    std::string nextContinuation;
    int timeoutMs = kDefaultPollMs;
    std::string headerLiveToken;
    std::string error;
};

void ReadActions(Value const& liveChatContinuation, ChatBatch& batch) {
    auto actions = GetMember(liveChatContinuation, "actions");
    if (!actions || !actions->IsArray()) return;

    for (auto const& action : actions->GetArray()) {
        auto addAction = GetMember(action, "addChatItemAction");
        if (!addAction) continue;
        auto item = GetMember(*addAction, "item");
        if (!item) continue;

        if (auto msg = GetMember(*item, "liveChatTextMessageRenderer")) {
            std::string author = MemberText(*msg, "authorName");
            std::string text = MemberText(*msg, "message");
            if (!author.empty() && !text.empty()) {
                batch.messages.push_back({ChatBatch::Kind::Text, author, text});
            }
        } else if (auto paid = GetMember(*item, "liveChatPaidMessageRenderer")) {
            std::string author = MemberText(*paid, "authorName");
            std::string amount = MemberText(*paid, "purchaseAmountText");
            std::string text = MemberText(*paid, "message");
            std::string line = author + " sent " + amount + " Super Chat";
            if (!text.empty()) line += ": " + text;
            batch.messages.push_back({ChatBatch::Kind::Event, author, line});
        } else if (auto paidSticker = GetMember(*item, "liveChatPaidStickerRenderer")) {
            std::string author = MemberText(*paidSticker, "authorName");
            std::string amount = MemberText(*paidSticker, "purchaseAmountText");
            batch.messages.push_back({ChatBatch::Kind::Event, author, author + " sent " + amount + " Super Sticker"});
        } else if (auto membership = GetMember(*item, "liveChatMembershipItemRenderer")) {
            std::string author = MemberText(*membership, "authorName");
            std::string header = MemberText(*membership, "headerSubtext");
            if (header.empty()) header = "became a member";
            batch.messages.push_back({ChatBatch::Kind::Event, author, author + " " + header});
        } else if (auto gift = GetMember(*item, "liveChatSponsorshipsGiftPurchaseAnnouncementRenderer")) {
            auto header = GetMember(*gift, "header");
            auto headerRenderer = header ? GetMember(*header, "liveChatSponsorshipsHeaderRenderer") : nullptr;
            if (headerRenderer) {
                std::string author = MemberText(*headerRenderer, "authorName");
                std::string text = MemberText(*headerRenderer, "primaryText");
                if (text.empty()) text = author + " gifted a membership";
                batch.messages.push_back({ChatBatch::Kind::Event, author, text});
            }
        }
    }
}

// @return false on transport error; true when a HTTP response was parsed (check batch.error).
bool FetchLiveChat(Session const& session, std::string const& continuation, ChatBatch& batch, std::string& transportError) {
    std::string body = "{\"context\":{\"client\":{\"clientName\":\"WEB\",\"clientVersion\":\"" + JsonEscape(session.clientVersion) +
                       "\",\"hl\":\"en\",\"gl\":\"US\"";
    if (!session.visitorData.empty()) {
        body += ",\"visitorData\":\"" + JsonEscape(session.visitorData) + "\"";
    }
    body += "}},\"continuation\":\"" + JsonEscape(continuation) + "\"}";

    std::string url = "https://www.youtube.com/youtubei/v1/live_chat/get_live_chat?prettyPrint=false";
    if (!session.apiKey.empty()) {
        url += "&key=" + session.apiKey;
    }

    std::vector<Http::Header> headers = {
        {"Content-Type", "application/json"},
        {"Accept", "application/json"},
        {"Origin", "https://www.youtube.com"},
        {"Referer", "https://www.youtube.com/"},
        {"X-YouTube-Client-Name", "1"},
        {"X-YouTube-Client-Version", session.clientVersion},
        {"Cookie", kCookieHeader},
    };
    if (!session.visitorData.empty()) {
        headers.push_back({"X-Goog-Visitor-Id", session.visitorData});
    }

    Http::Response response = Http::PostJson(url, body, headers);
    if (!response.ok) {
        transportError = response.error;
        return false;
    }

    Document doc;
    if (!ParseJson(response.body.data(), response.body.size(), doc)) {
        if (response.status != 200) {
            batch.error = "YouTube: chat request failed (HTTP " + std::to_string(response.status) + ")";
        } else {
            batch.error = "YouTube: chat response could not be read";
        }
        return true;
    }

    if (response.status != 200) {
        std::string message;
        if (auto error = GetMember(doc, "error")) {
            message = MemberText(*error, "message");
        }
        batch.error = "YouTube: chat request failed (HTTP " + std::to_string(response.status) + ")";
        if (!message.empty()) batch.error += ": " + message;
        return true;
    }

    auto contents = GetMember(doc, "continuationContents");
    auto liveChat = contents ? GetMember(*contents, "liveChatContinuation") : nullptr;
    if (!liveChat) {
        std::string message;
        if (auto error = GetMember(doc, "error")) {
            message = MemberText(*error, "message");
        }
        batch.error = "YouTube: live chat is not available";
        if (!message.empty()) batch.error += " (" + message + ")";
        return true;
    }

    ReadActions(*liveChat, batch);

    auto next = GetNextContinuation(*liveChat);
    batch.nextContinuation = next.token;
    int timeout = next.timeoutMs > 0 ? next.timeoutMs : kDefaultPollMs;
    batch.timeoutMs = std::clamp(timeout, kMinPollMs, kMaxPollMs);

    if (auto header = GetMember(*liveChat, "header")) {
        if (auto headerRenderer = GetMember(*header, "liveChatHeaderRenderer")) {
            batch.headerLiveToken = FindLiveChatTokenInHeader(*headerRenderer);
        }
    }
    return true;
}

} // namespace

void Run(std::function<bool()> const& keepRunning) {
    INFO("YouTube: chat reader started");

    while (keepRunning()) {
        std::string input = Trim(getModConfig().YouTubeVideo.GetValue());
        if (input.empty()) {
            PushStatusMessage("YouTube: set a video ID, URL, or @handle in ChatUI settings");
            if (!SleepFor(keepRunning, kRetryDelayMs)) break;
            continue;
        }

        Session session;
        std::string error;
        if (!Bootstrap(input, session, error)) {
            WARNING("YouTube: {}", error);
            PushStatusMessage(error);
            if (!SleepFor(keepRunning, kRetryDelayMs)) break;
            continue;
        }

        INFO("YouTube: live chat found for video {} (apiKey: {}, all-chat token: {})", session.videoId,
             session.apiKey.empty() ? "no" : "yes", session.liveContinuation.empty() ? "no" : "yes");

        std::string fallbackContinuation = session.baseContinuation;
        std::string continuation = session.liveContinuation.empty() ? session.baseContinuation : session.liveContinuation;
        bool triedHeaderSwitch = false;
        bool firstBatch = true;
        bool connected = false;
        bool inputChanged = false;
        int transportFailures = 0;

        while (keepRunning()) {
            if (Trim(getModConfig().YouTubeVideo.GetValue()) != input) {
                inputChanged = true;
                break;
            }

            ChatBatch batch;
            std::string transportError;
            if (!FetchLiveChat(session, continuation, batch, transportError)) {
                transportFailures++;
                WARNING("YouTube: request error ({} in a row): {}", transportFailures, transportError);
                if (transportFailures >= 3) {
                    PushStatusMessage("YouTube: connection problem (" + transportError + "), reconnecting...");
                    break;
                }
                if (!SleepFor(keepRunning, 2000)) break;
                continue;
            }
            transportFailures = 0;

            if (!batch.error.empty()) {
                if (continuation != fallbackContinuation) {
                    INFO("YouTube: token rejected ({}), using the fallback feed", batch.error);
                    continuation = fallbackContinuation;
                    firstBatch = true;
                    continue;
                }
                WARNING("YouTube: {}", batch.error);
                PushStatusMessage(batch.error);
                break;
            }

            if (!connected) {
                connected = true;
                PushStatusMessage("Connected to YouTube chat: " + session.videoId);
            }

            // The first response contains chat history. Skip it and show only new messages.
            if (!firstBatch) {
                bool showEvents = getModConfig().ShowEventMessages.GetValue();
                for (auto const& message : batch.messages) {
                    if (message.kind == ChatBatch::Kind::Text) {
                        PushUserMessage(message.author, message.text);
                    } else if (showEvents) {
                        PushEventMessage(message.text);
                    }
                }
            }
            firstBatch = false;

            if (batch.nextContinuation.empty()) {
                PushStatusMessage("YouTube: live chat ended. Waiting for the stream...");
                break;
            }

            // Switch once to the unfiltered "Live chat" feed when YouTube offers it.
            if (!triedHeaderSwitch && !batch.headerLiveToken.empty() && batch.headerLiveToken != batch.nextContinuation) {
                triedHeaderSwitch = true;
                fallbackContinuation = batch.nextContinuation;
                continuation = batch.headerLiveToken;
                INFO("YouTube: switching to the unfiltered live chat feed");
            } else {
                continuation = batch.nextContinuation;
            }

            if (!SleepFor(keepRunning, batch.timeoutMs)) break;
        }

        if (!keepRunning()) break;
        if (inputChanged) {
            INFO("YouTube: video setting changed, reconnecting");
            continue;
        }
        if (!SleepFor(keepRunning, kRetryDelayMs)) break;
    }

    INFO("YouTube: chat reader stopped");
}

}
