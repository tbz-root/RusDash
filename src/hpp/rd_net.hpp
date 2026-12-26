#pragma once
#include "hmac.hpp"
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>
#include <string_view>

namespace rd_net {
    inline std::string toLowerCopy(std::string_view s) {
        std::string out(s);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return out;
    }

    inline bool isRusDashUrl(std::string_view url) {
        auto scheme = url.find("://");
        if (scheme != std::string_view::npos) url.remove_prefix(scheme + 3);
        auto slash = url.find_first_of("/?#");
        if (slash != std::string_view::npos) url = url.substr(0, slash);
        auto colon = url.rfind(':');
        if (colon != std::string_view::npos && url.find(']') == std::string_view::npos) {
            url = url.substr(0, colon);
        }

        std::string host = toLowerCopy(url);
        constexpr std::string_view root = "rustps.online";
        if (host == root) return true;
        return host.size() > root.size() + 1 &&
               host.ends_with(root) &&
               host[host.size() - root.size() - 1] == '.';
    }

    inline void signRequest(
        geode::utils::web::WebRequest& req,
        std::string_view url,
        std::string_view body = {}
    ) {
        if (!isRusDashUrl(url)) return;

        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        std::string tsStr = std::to_string(ts);

        std::string sig = rd_crypto::hmacSha256Hex(
            rd_crypto::getSecretKey(),
            tsStr + ":" + std::string(body)
        );

        req.userAgent("RusDash-Global-Agent/1.0");
        req.header("X-RD-Time", tsStr);
        req.header("X-RD-Sign", sig);
    }
}