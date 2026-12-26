#include "../hpp/server.hpp"
#include "../hpp/hmac.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/CCHttpClient.hpp>
#include <Geode/modify/CCApplication.hpp>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr std::string_view kBoomlingsHost = "www.boomlings.com";
    constexpr std::string_view kRusDashHost = "www.rustps.online";
    constexpr std::string_view kRootDomain = "rustps.online";

    std::string toLowerCopy(std::string_view s) {
        std::string out(s);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return out;
    }

    bool findHostSpan(std::string_view url, size_t& outStart, size_t& outEnd) {
        size_t pos = 0;
        auto schemePos = url.find("://");
        if (schemePos != std::string_view::npos) {
            pos = schemePos + 3;
        }

        outStart = pos;
        size_t end = url.find_first_of("/?#", pos);
        outEnd = (end == std::string_view::npos) ? url.size() : end;
        if (outEnd <= outStart) {
            return false;
        }

        std::string_view hostPart = url.substr(outStart, outEnd - outStart);
        auto colonPos = hostPart.rfind(':');
        if (colonPos != std::string_view::npos && hostPart.find(']') == std::string_view::npos) {
            outEnd = outStart + colonPos;
        }
        return outEnd > outStart;
    }

    bool isRusDashDomain(std::string_view url) {
        size_t start = 0;
        size_t end = 0;
        if (!findHostSpan(url, start, end)) {
            return false;
        }
        std::string host = toLowerCopy(url.substr(start, end - start));
        if (host == kRootDomain) {
            return true;
        }
        return host.size() > kRootDomain.size() + 1 &&
               host.ends_with(kRootDomain) &&
               host[host.size() - kRootDomain.size() - 1] == '.';
    }

    std::string rewriteBoomlingsHost(std::string_view input) {
        std::string url(input);
        size_t start = 0;
        size_t end = 0;
        if (!findHostSpan(url, start, end)) {
            return url;
        }

        std::string host = toLowerCopy(std::string_view(url).substr(start, end - start));
        if (host == kBoomlingsHost) {
            url.replace(start, end - start, kRusDashHost);
        }
        return url;
    }

    std::string extractRequestBody(CCHttpRequest* req) {
        if (!req) return {};
        const char* data = req->getRequestData();
        size_t size = req->getRequestDataSize();
        if (!data || size == 0) return {};
        return std::string(data, size);
    }

    void applyRusDashHeaders(CCHttpRequest* req) {
        if (!req) return;

        std::vector<std::string> headers = req->getHeaders();
        headers.erase(
            std::remove_if(headers.begin(), headers.end(), [](const std::string& h) {
                std::string lower = toLowerCopy(h);
                return lower.starts_with("x-rd-time:") ||
                       lower.starts_with("x-rd-sign:") ||
                       lower.starts_with("user-agent:");
            }),
            headers.end()
        );

        headers.push_back("User-Agent: RusDash-Global-Agent/1.0");

#if defined(GEODE_IS_WINDOWS) || defined(_WIN32)
        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        std::string tsStr = std::to_string(ts);

        std::string body = extractRequestBody(req);
        std::string signature = rd_crypto::hmacSha256Hex(
            rd_crypto::getSecretKey(),
            tsStr + ":" + body
        );

        headers.push_back("X-RD-Time: " + tsStr);
        headers.push_back("X-RD-Sign: " + signature);
#endif

        req->setHeaders(headers);
    }
}

class $modify(CCHttpClient) {
    void send(CCHttpRequest* req) {
        if (req) {
            const char* rawUrl = req->getUrl();
            if (rawUrl) {
                std::string rewritten = rewriteBoomlingsHost(rawUrl);
                if (rewritten != rawUrl) {
                    req->setUrl(rewritten.c_str());
                }
                if (isRusDashDomain(req->getUrl())) {
                    applyRusDashHeaders(req);
                }
                log::info(
                    "[rd-http] raw='{}' final='{}' body={}B",
                    rawUrl,
                    req->getUrl() ? req->getUrl() : "",
                    req->getRequestDataSize()
                );
            }
        }
        CCHttpClient::send(req);
    }
};

class $modify(CCApplication) {
    void openURL(const char* psz) {
        if (!psz) {
            CCApplication::openURL(psz);
            return;
        }
        std::string rewritten = rewriteBoomlingsHost(psz);
        CCApplication::openURL(rewritten.c_str());
    }
};
