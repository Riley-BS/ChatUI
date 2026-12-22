#pragma once

#include <string>
#include <vector>

namespace ChatUI::Http {

struct Header {
    std::string name;
    std::string value;
};

struct Response {
    bool ok = false;        // True when a HTTP response was received (any status code).
    long status = 0;        // HTTP status code.
    std::string body;
    std::string finalUrl;   // URL after redirects.
    std::string error;      // Transport error text when ok is false.
};

Response Get(std::string const& url, std::vector<Header> const& headers = {});
Response PostJson(std::string const& url, std::string const& jsonBody, std::vector<Header> const& headers = {});

}
