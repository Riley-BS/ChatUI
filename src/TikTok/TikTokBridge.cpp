#include "TikTok/TikTokBridge.hpp"

#include "ChatEvents.hpp"
#include "ModConfig.hpp"
#include "logging.hpp"

#include "rapidjson/document.h"

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>

#include <cctype>
#include <cerrno>
#include <cstring>
#include <string>

namespace ChatUI::TikTok {
namespace {

constexpr char const* kDefaultPort = "8765";
constexpr size_t kMaxBufferSize = 65536;

std::string Trim(std::string const& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) begin++;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) end--;
    return text.substr(begin, end - begin);
}

bool ParseAddress(std::string const& input, std::string& host, std::string& port) {
    std::string text = Trim(input);
    if (text.empty()) return false;
    size_t colon = text.rfind(':');
    if (colon == std::string::npos) {
        host = text;
        port = kDefaultPort;
        return true;
    }
    host = text.substr(0, colon);
    port = text.substr(colon + 1);
    return !host.empty() && !port.empty();
}

int ConnectWithTimeout(addrinfo const* address) {
    int fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
    if (fd < 0) return -1;

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    int rc = connect(fd, address->ai_addr, address->ai_addrlen);
    if (rc != 0) {
        if (errno != EINPROGRESS) {
            close(fd);
            return -1;
        }
        fd_set writeSet;
        FD_ZERO(&writeSet);
        FD_SET(fd, &writeSet);
        timeval timeout{};
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        rc = select(fd + 1, nullptr, &writeSet, nullptr, &timeout);
        if (rc <= 0) {
            close(fd);
            return -1;
        }
        int socketError = 0;
        socklen_t length = sizeof(socketError);
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &socketError, &length) != 0 || socketError != 0) {
            close(fd);
            return -1;
        }
    }
    // Keep the socket non-blocking for the receive loop.
    return fd;
}

int ConnectSocket(std::string const& host, std::string const& port, std::string& error) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    int rc = getaddrinfo(host.c_str(), port.c_str(), &hints, &result);
    if (rc != 0 || !result) {
        error = rc != 0 ? gai_strerror(rc) : "host not found";
        return -1;
    }

    int fd = -1;
    for (addrinfo* address = result; address != nullptr; address = address->ai_next) {
        fd = ConnectWithTimeout(address);
        if (fd >= 0) break;
    }
    freeaddrinfo(result);
    if (fd < 0) error = "connection failed";
    return fd;
}

std::string JsonString(rapidjson::Value const& object, char const* key) {
    auto it = object.FindMember(key);
    if (it == object.MemberEnd() || !it->value.IsString()) return "";
    return std::string(it->value.GetString(), it->value.GetStringLength());
}

void HandleLine(std::string const& line) {
    rapidjson::Document doc;
    doc.Parse(line.data(), line.size());
    if (doc.HasParseError() || !doc.IsObject()) {
        WARNING("TikTok: ignoring invalid bridge line: {}", line);
        return;
    }

    std::string type = JsonString(doc, "type");
    if (type == "status") {
        std::string text = JsonString(doc, "text");
        if (!text.empty()) PushStatusMessage(text);
        return;
    }
    if (type == "event") {
        if (!getModConfig().ShowEventMessages.GetValue()) return;
        std::string text = JsonString(doc, "text");
        if (!text.empty()) PushEventMessage(text);
        return;
    }

    // "chat" or no type: {"user": "...", "text": "..."}
    std::string text = JsonString(doc, "text");
    if (text.empty()) return;
    std::string user = JsonString(doc, "user");
    if (user.empty()) user = "TikTok user";
    PushUserMessage(user, text);
}

} // namespace

void Run(std::function<bool()> const& keepRunning) {
    INFO("TikTok: bridge reader started");

    while (keepRunning()) {
        std::string address = Trim(getModConfig().TikTokBridge.GetValue());
        std::string host;
        std::string port;
        if (!ParseAddress(address, host, port)) {
            PushStatusMessage("TikTok: set the bridge address (PC IP:8765) in ChatUI settings");
            if (!SleepFor(keepRunning, 15000)) break;
            continue;
        }

        std::string error;
        int fd = ConnectSocket(host, port, error);
        if (fd < 0) {
            WARNING("TikTok: could not connect to bridge {}: {}", address, error);
            PushStatusMessage("TikTok: cannot reach bridge " + address + ". Is tiktok_bridge.py running on your PC?");
            if (!SleepFor(keepRunning, 5000)) break;
            continue;
        }

        INFO("TikTok: connected to bridge {}", address);
        PushStatusMessage("Connected to TikTok bridge at " + address);

        std::string buffer;
        bool connected = true;
        while (keepRunning() && connected) {
            if (Trim(getModConfig().TikTokBridge.GetValue()) != address) break;

            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET(fd, &readSet);
            timeval timeout{};
            timeout.tv_sec = 0;
            timeout.tv_usec = 200000;

            int rc = select(fd + 1, &readSet, nullptr, nullptr, &timeout);
            if (rc < 0) {
                if (errno == EINTR) continue;
                break;
            }
            if (rc == 0) continue;

            char chunk[2048];
            ssize_t bytes = recv(fd, chunk, sizeof(chunk), 0);
            if (bytes > 0) {
                buffer.append(chunk, static_cast<size_t>(bytes));
                size_t newline;
                while ((newline = buffer.find('\n')) != std::string::npos) {
                    std::string line = buffer.substr(0, newline);
                    buffer.erase(0, newline + 1);
                    if (!line.empty() && line.back() == '\r') line.pop_back();
                    if (!line.empty()) HandleLine(line);
                }
                if (buffer.size() > kMaxBufferSize) buffer.clear();
            } else if (bytes == 0) {
                connected = false;
            } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                connected = false;
            }
        }

        close(fd);
        if (!keepRunning()) break;
        if (Trim(getModConfig().TikTokBridge.GetValue()) != address) continue;

        INFO("TikTok: bridge disconnected");
        PushStatusMessage("TikTok: bridge disconnected, retrying...");
        if (!SleepFor(keepRunning, 5000)) break;
    }

    INFO("TikTok: bridge reader stopped");
}

}
