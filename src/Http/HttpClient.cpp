#include "Http/HttpClient.hpp"
#include "logging.hpp"

#include <curl/curl.h>
#include <unistd.h>

#include <mutex>

namespace ChatUI::Http {
namespace {

constexpr char const* kUserAgent =
    "Mozilla/5.0 (Linux; Android 12; Quest 3) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Mobile Safari/537.36";

// Bundled certificate bundle, copied there by the qmod fileCopies entry.
constexpr char const* kBundledCaPath = "/sdcard/ModData/com.beatgames.beatsaber/Mods/ChatUI/cacert.pem";
// Fallback: Android system certificate directory.
constexpr char const* kAndroidCaDir = "/system/etc/security/cacerts";

std::once_flag curlInitOnce;

void EnsureCurlInit() {
    std::call_once(curlInitOnce, [] {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        INFO("HTTP: libcurl {} initialized", curl_version());
    });
}

size_t WriteCallback(char* data, size_t size, size_t count, void* userData) {
    auto* body = static_cast<std::string*>(userData);
    size_t bytes = size * count;
    body->append(data, bytes);
    return bytes;
}

bool FileReadable(char const* path) {
    return access(path, R_OK) == 0;
}

Response Perform(std::string const& url, std::vector<Header> const& headers, bool post, std::string const& body) {
    EnsureCurlInit();

    Response response;

    CURL* curl = curl_easy_init();
    if (!curl) {
        response.error = "curl_easy_init failed";
        return response;
    }

    curl_slist* headerList = nullptr;
    for (auto const& header : headers) {
        std::string line = header.name + ": " + header.value;
        headerList = curl_slist_append(headerList, line.c_str());
    }

    char errorBuffer[CURL_ERROR_SIZE] = {0};

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, kUserAgent);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headerList);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

    if (FileReadable(kBundledCaPath)) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, kBundledCaPath);
    } else {
        curl_easy_setopt(curl, CURLOPT_CAPATH, kAndroidCaDir);
    }

    if (post) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }

    CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK) {
        response.ok = true;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.status);
        char* effectiveUrl = nullptr;
        if (curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effectiveUrl) == CURLE_OK && effectiveUrl) {
            response.finalUrl = effectiveUrl;
        }
    } else {
        response.error = errorBuffer[0] ? errorBuffer : curl_easy_strerror(code);
        response.status = 0;
    }

    if (headerList) {
        curl_slist_free_all(headerList);
    }
    curl_easy_cleanup(curl);
    return response;
}

} // namespace

Response Get(std::string const& url, std::vector<Header> const& headers) {
    return Perform(url, headers, false, "");
}

Response PostJson(std::string const& url, std::string const& jsonBody, std::vector<Header> const& headers) {
    return Perform(url, headers, true, jsonBody);
}

}
