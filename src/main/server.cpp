#include "../hpp/server.hpp"
#include "../hpp/hmac.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/CCHttpClient.hpp>
#include <Geode/modify/CCApplication.hpp>
#include <unordered_map>
#include <string>
#include <vector>
#include <mutex>
#include <chrono>

using namespace geode::prelude;

std::string m_www_url = "www.rustps.online/database/";
std::string m_url = "rustps.online/database/////";

struct curl_slist {
    char* data;
    struct curl_slist* next;
};

constexpr int RD_CURLOPT_URL = 10002;
constexpr int RD_CURLOPT_POSTFIELDS = 10015;
constexpr int RD_CURLOPT_USERAGENT = 10018;
constexpr int RD_CURLOPT_HTTPHEADER = 10023;
constexpr int RD_CURLOPT_POSTFIELDSIZE = 60;
constexpr int RD_CURLOPT_COPYPOSTFIELDS = 10165;

struct CurlReqState {
    std::string url;
    std::string copiedBody;
    const char* rawBodyPtr = nullptr;
    long bodySize = -1;
    curl_slist* baseHeaders = nullptr;
    curl_slist* signedHeaders = nullptr;
    bool isSigned = false;
};

static std::recursive_mutex g_curlMutex;
static std::unordered_map<void*, CurlReqState> g_curlStates;

using FnCurlEasySetopt = int(*)(void*, int, void*);
using FnCurlMultiAddHandle = int(*)(void*, void*);
using FnCurlEasyPerform = int(*)(void*);
using FnCurlEasyCleanup = void(*)(void*);
using FnCurlSlistAppend = curl_slist*(*)(curl_slist*, const char*);
using FnCurlSlistFreeAll = void(*)(curl_slist*);

static FnCurlEasySetopt orig_curl_easy_setopt = nullptr;
static FnCurlMultiAddHandle orig_curl_multi_add_handle = nullptr;
static FnCurlEasyPerform orig_curl_easy_perform = nullptr;
static FnCurlEasyCleanup orig_curl_easy_cleanup = nullptr;
static FnCurlSlistAppend fn_curl_slist_append = nullptr;
static FnCurlSlistFreeAll fn_curl_slist_free_all = nullptr;

static void applyRusDashSignature(void* easyHandle) {
    if (!easyHandle || !orig_curl_easy_setopt || !fn_curl_slist_append) return;

    std::string bodyStr;
    curl_slist* baseHeaders = nullptr;
    curl_slist* oldSigned = nullptr;

    {
        std::lock_guard<std::recursive_mutex> lock(g_curlMutex);
        auto it = g_curlStates.find(easyHandle);
        if (it == g_curlStates.end()) return;

        auto& st = it->second;
        if (st.isSigned) return;
        if (st.url.find("rustps.online") == std::string::npos) return;

        if (!st.copiedBody.empty()) {
            bodyStr = st.copiedBody;
        } else if (st.rawBodyPtr) {
            if (st.bodySize >= 0) {
                bodyStr.assign(st.rawBodyPtr, static_cast<size_t>(st.bodySize));
            } else {
                bodyStr = st.rawBodyPtr;
            }
        }
        baseHeaders = st.baseHeaders;
        oldSigned = st.signedHeaders;
        st.signedHeaders = nullptr;
        st.isSigned = true;
    }

    if (oldSigned && fn_curl_slist_free_all) {
        fn_curl_slist_free_all(oldSigned);
    }

    auto now = std::chrono::system_clock::now();
    auto ts = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    std::string tsStr = std::to_string(ts);

    std::string signature = rd_crypto::hmacSha256Hex(rd_crypto::getSecretKey(), tsStr + ":" + bodyStr);

    curl_slist* newList = nullptr;
    for (curl_slist* cur = baseHeaders; cur != nullptr; cur = cur->next) {
        if (cur->data) {
            std::string h(cur->data);
            if (h.find("X-RD-Time:") != 0 && h.find("X-RD-Sign:") != 0) {
                newList = fn_curl_slist_append(newList, cur->data);
            }
        }
    }

    std::string hTime = "X-RD-Time: " + tsStr;
    std::string hSign = "X-RD-Sign: " + signature;
    newList = fn_curl_slist_append(newList, hTime.c_str());
    newList = fn_curl_slist_append(newList, hSign.c_str());

    {
        std::lock_guard<std::recursive_mutex> lock(g_curlMutex);
        auto it = g_curlStates.find(easyHandle);
        if (it != g_curlStates.end()) {
            it->second.signedHeaders = newList;
        }
    }

    orig_curl_easy_setopt(easyHandle, RD_CURLOPT_USERAGENT, const_cast<char*>("RusDash-Global-Agent/1.0"));
    orig_curl_easy_setopt(easyHandle, RD_CURLOPT_HTTPHEADER, newList);
}

static int hook_curl_easy_setopt(void* handle, int option, void* param) {
    if (handle) {
        std::lock_guard<std::recursive_mutex> lock(g_curlMutex);
        auto& st = g_curlStates[handle];

        if (option == RD_CURLOPT_URL && param) {
            st.url = static_cast<const char*>(param);
            st.isSigned = false;
        } else if (option == RD_CURLOPT_POSTFIELDSIZE) {
            st.bodySize = reinterpret_cast<intptr_t>(param);
            st.isSigned = false;
        } else if (option == RD_CURLOPT_POSTFIELDS) {
            st.rawBodyPtr = static_cast<const char*>(param);
            st.copiedBody.clear();
            st.isSigned = false;
        } else if (option == RD_CURLOPT_COPYPOSTFIELDS && param) {
            const char* data = static_cast<const char*>(param);
            if (st.bodySize >= 0) {
                st.copiedBody.assign(data, static_cast<size_t>(st.bodySize));
            } else {
                st.copiedBody = data;
            }
            st.rawBodyPtr = nullptr;
            st.isSigned = false;
        } else if (option == RD_CURLOPT_HTTPHEADER) {
            if (param != st.signedHeaders) {
                st.baseHeaders = static_cast<curl_slist*>(param);
                st.isSigned = false;
            }
        }
    }

    return orig_curl_easy_setopt(handle, option, param);
}

static int hook_curl_multi_add_handle(void* multi, void* easy) {
    applyRusDashSignature(easy);
    return orig_curl_multi_add_handle(multi, easy);
}

static int hook_curl_easy_perform(void* easy) {
    applyRusDashSignature(easy);
    return orig_curl_easy_perform(easy);
}

static void hook_curl_easy_cleanup(void* easy) {
    curl_slist* toFree = nullptr;
    if (easy) {
        std::lock_guard<std::recursive_mutex> lock(g_curlMutex);
        auto it = g_curlStates.find(easy);
        if (it != g_curlStates.end()) {
            toFree = it->second.signedHeaders;
            g_curlStates.erase(it);
        }
    }
    if (toFree && fn_curl_slist_free_all) {
        fn_curl_slist_free_all(toFree);
    }
    orig_curl_easy_cleanup(easy);
}

$on_mod(Loaded) {
#ifdef GEODE_IS_WINDOWS
    HMODULE curlMod = GetModuleHandleA("libcurl.dll");
    if (!curlMod) curlMod = LoadLibraryA("libcurl.dll");
    if (curlMod) {
        auto pSetopt = reinterpret_cast<void*>(GetProcAddress(curlMod, "curl_easy_setopt"));
        auto pMultiAdd = reinterpret_cast<void*>(GetProcAddress(curlMod, "curl_multi_add_handle"));
        auto pPerform = reinterpret_cast<void*>(GetProcAddress(curlMod, "curl_easy_perform"));
        auto pCleanup = reinterpret_cast<void*>(GetProcAddress(curlMod, "curl_easy_cleanup"));
        fn_curl_slist_append = reinterpret_cast<FnCurlSlistAppend>(GetProcAddress(curlMod, "curl_slist_append"));
        fn_curl_slist_free_all = reinterpret_cast<FnCurlSlistFreeAll>(GetProcAddress(curlMod, "curl_slist_free_all"));

        if (pSetopt) {
            orig_curl_easy_setopt = reinterpret_cast<FnCurlEasySetopt>(pSetopt);
            (void)Mod::get()->hook(pSetopt, &hook_curl_easy_setopt, "curl_easy_setopt");
        }
        if (pMultiAdd) {
            orig_curl_multi_add_handle = reinterpret_cast<FnCurlMultiAddHandle>(pMultiAdd);
            (void)Mod::get()->hook(pMultiAdd, &hook_curl_multi_add_handle, "curl_multi_add_handle");
        }
        if (pPerform) {
            orig_curl_easy_perform = reinterpret_cast<FnCurlEasyPerform>(pPerform);
            (void)Mod::get()->hook(pPerform, &hook_curl_easy_perform, "curl_easy_perform");
        }
        if (pCleanup) {
            orig_curl_easy_cleanup = reinterpret_cast<FnCurlEasyCleanup>(pCleanup);
            (void)Mod::get()->hook(pCleanup, &hook_curl_easy_cleanup, "curl_easy_cleanup");
        }
    }
#endif
}

class $modify(CCHttpClient) {
    void send(CCHttpRequest* req) {
        if (req) {
            std::string url = req->getUrl();
            size_t pos1 = url.find("www.boomlings.com/database/");
            if (pos1 != std::string::npos) {
                if (Mod::get()->getSettingValue<bool>("enable-mirror")) {
                    url.replace(pos1, 27, m_url);
                } else {
                    url.replace(pos1, 27, m_www_url);
                }
                req->setUrl(url.c_str());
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

        std::string url = psz;
        size_t pos1 = url.find("www.boomlings.com/database/");
        if (pos1 != std::string::npos) {
            if (Mod::get()->getSettingValue<bool>("enable-mirror")) {
                url.replace(pos1, 27, m_url);
            } else {
                url.replace(pos1, 27, m_www_url);
            }
        }

        CCApplication::openURL(url.c_str());
    }
};