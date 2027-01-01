#include "ToolsLayer.hpp"
#include "../../nodes/DefaultButtonSprite.hpp"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fmt/format.h>
#include <string>

using namespace geode::prelude;

#if defined(GEODE_IS_WINDOWS) && defined(RD_HAS_WEBVIEW2)
#include <windows.h>
#include <wrl.h>
#include <WebView2.h>

#if defined(__has_include)
#if __has_include(<GLFW/glfw3native.h>)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#define RD_HAS_GLFW_WIN32 1
#endif
#endif

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {
    ComPtr<ICoreWebView2Controller> g_webViewController;
    ComPtr<ICoreWebView2> g_webView;
    EventRegistrationToken g_navCompletedToken{};
    bool g_hasNavToken = false;

    std::wstring utf8ToWide(const std::string& str) {
        if (str.empty()) return {};
        int len = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
        if (len <= 0) return {};
        std::wstring out(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), out.data(), len);
        return out;
    }

    std::string escapeJsString(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        for (char c : s) {
            switch (c) {
                case '\\': out += "\\\\"; break;
                case '"':  out += "\\\""; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                default:   out += c; break;
            }
        }
        return out;
    }

    HWND getGameHWND() {
#if defined(RD_HAS_GLFW_WIN32)
        if (auto* glView = CCEGLView::sharedOpenGLView()) {
            if (auto* glfwWin = glView->getWindow()) {
                if (HWND hwnd = glfwGetWin32Window(glfwWin)) {
                    return hwnd;
                }
            }
        }
#endif
        return GetActiveWindow();
    }

    RECT cocosRectToWinRect(HWND hwnd, CCRect cocosRect) {
        RECT clientRect{};
        GetClientRect(hwnd, &clientRect);
        const float clientW = static_cast<float>(clientRect.right - clientRect.left);
        const float clientH = static_cast<float>(clientRect.bottom - clientRect.top);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        const float scaleX = winSize.width > 0.f ? clientW / winSize.width : 1.f;
        const float scaleY = winSize.height > 0.f ? clientH / winSize.height : 1.f;

        RECT out{};
        out.left = static_cast<LONG>(cocosRect.getMinX() * scaleX);
        out.right = static_cast<LONG>(cocosRect.getMaxX() * scaleX);
        out.top = static_cast<LONG>((winSize.height - cocosRect.getMaxY()) * scaleY);
        out.bottom = static_cast<LONG>((winSize.height - cocosRect.getMinY()) * scaleY);
        return out;
    }

    void applyRoundedRegionToWebView(HWND parentHwnd, const RECT& bounds) {
        const int w = bounds.right - bounds.left;
        const int h = bounds.bottom - bounds.top;
        if (w <= 0 || h <= 0) return;

        struct EnumCtx {
            HWND parent;
            int w;
            int h;
        } ctx{parentHwnd, w, h};

        EnumChildWindows(
            parentHwnd,
            [](HWND child, LPARAM lParam) -> BOOL {
                auto* c = reinterpret_cast<EnumCtx*>(lParam);
                RECT r{};
                if (GetWindowRect(child, &r)) {
                    POINT pt{r.left, r.top};
                    ScreenToClient(c->parent, &pt);
                    if (pt.x >= -4 && pt.y >= -4) {
                        HRGN rgn = CreateRoundRectRgn(0, 0, c->w + 1, c->h + 1, 18, 18);
                        if (rgn) {
                            SetWindowRgn(child, rgn, TRUE);
                        }
                    }
                }
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&ctx)
        );
    }

    void destroyNativeWebView() {
        if (g_webView && g_hasNavToken) {
            g_webView->remove_NavigationCompleted(g_navCompletedToken);
            g_hasNavToken = false;
        }
        if (g_webViewController) {
            g_webViewController->put_IsVisible(FALSE);
            g_webViewController->Close();
            g_webViewController.Reset();
        }
        g_webView.Reset();
    }

    std::string buildAutoLoginScript(int accountID, const std::string& gjp2) {
        return fmt::format(
            R"((async () => {{
                if (sessionStorage.getItem('rd_autologin_done') === '1') return;
                sessionStorage.setItem('rd_autologin_done', '1');
                try {{
                    const body = new URLSearchParams({{
                        account_id: '{}',
                        gjp2: '{}'
                    }});
                    const res = await fetch('/dashboard/login/gdAutoLogin.php', {{
                        method: 'POST',
                        headers: {{ 'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8' }},
                        credentials: 'include',
                        body
                    }});
                    if (!res.ok) return;
                    const data = await res.json().catch(() => null);
                    if (data && data.ok) {{
                        location.reload();
                    }}
                }} catch (_) {{}}
            }})();)",
            accountID,
            escapeJsString(gjp2)
        );
    }

    void createWindowsWebView(const wchar_t* url, CCRect cocosFrameRect) {
        destroyNativeWebView();

        HWND hwnd = getGameHWND();
        if (!hwnd) return;

        std::wstring targetUrl(url ? url : L"");
        if (targetUrl.empty()) return;

        std::wstring userDataFolder;
        if (auto dir = Mod::get()->getSaveDir(); !dir.empty()) {
            std::filesystem::path fsDir(dir.c_str());
            userDataFolder = (fsDir / "webview2").wstring();
        }

        int accountID = 0;
        std::string gjp2;
        if (auto* accMgr = GJAccountManager::sharedState()) {
            accountID = accMgr->m_accountID;
            if (accountID > 0) {
                gjp2 = accMgr->m_GJP2;
            }
        }

        CreateCoreWebView2EnvironmentWithOptions(
            nullptr,
            userDataFolder.empty() ? nullptr : userDataFolder.c_str(),
            nullptr,
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
                [hwnd, targetUrl, cocosFrameRect, accountID, gjp2](HRESULT envResult, ICoreWebView2Environment* env) -> HRESULT {
                    if (FAILED(envResult) || !env) return envResult;

                    return env->CreateCoreWebView2Controller(
                        hwnd,
                        Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [hwnd, targetUrl, cocosFrameRect, accountID, gjp2](HRESULT ctrlResult, ICoreWebView2Controller* controller) -> HRESULT {
                                if (FAILED(ctrlResult) || !controller) return ctrlResult;

                                g_webViewController = controller;
                                g_webViewController->get_CoreWebView2(&g_webView);

                                ComPtr<ICoreWebView2Controller2> controller2;
                                if (SUCCEEDED(g_webViewController.As(&controller2)) && controller2) {
                                    COREWEBVIEW2_COLOR transparentBg{0, 0, 0, 0};
                                    controller2->put_DefaultBackgroundColor(transparentBg);
                                }

                                if (g_webView) {
                                    ComPtr<ICoreWebView2Settings> settings;
                                    if (SUCCEEDED(g_webView->get_Settings(&settings)) && settings) {
                                        settings->put_AreDefaultContextMenusEnabled(FALSE);
                                        ComPtr<ICoreWebView2Settings2> settings2;
                                        if (SUCCEEDED(settings.As(&settings2)) && settings2) {
                                            settings2->put_UserAgent(L"RusDash-GDPS/1.0 (Geode; Windows)");
                                        }
                                    }

                                    if (accountID > 0 && !gjp2.empty()) {
                                        ComPtr<ICoreWebView2_2> webView2;
                                        if (SUCCEEDED(g_webView.As(&webView2)) && webView2) {
                                            webView2->AddWebResourceRequestedFilter(
                                                L"https://www.rusdash.com/*",
                                                COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL
                                            );
                                            webView2->AddWebResourceRequestedFilter(
                                                L"https://www.rusdash.com/*",
                                                COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL
                                            );
                                            webView2->add_WebResourceRequested(
                                                Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                                                    [accountID, gjp2](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                                        ComPtr<ICoreWebView2WebResourceRequest> req;
                                                        if (FAILED(args->get_Request(&req)) || !req) return S_OK;

                                                        ComPtr<ICoreWebView2HttpRequestHeaders> headers;
                                                        if (FAILED(req->get_Headers(&headers)) || !headers) return S_OK;

                                                        std::wstring accWide = std::to_wstring(accountID);
                                                        std::wstring gjpWide = utf8ToWide(gjp2);

                                                        headers->SetHeader(L"X-GD-Account-ID", accWide.c_str());
                                                        if (!gjpWide.empty()) {
                                                            headers->SetHeader(L"X-GD-GJP2", gjpWide.c_str());
                                                        }
                                                        return S_OK;
                                                    }
                                                ).Get(),
                                                nullptr
                                            );
                                        }

                                        std::wstring scriptW = utf8ToWide(buildAutoLoginScript(accountID, gjp2));
                                        g_webView->add_NavigationCompleted(
                                            Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                                [scriptW](ICoreWebView2* sender, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                                                    BOOL success = FALSE;
                                                    if (args && SUCCEEDED(args->get_IsSuccess(&success)) && success && sender) {
                                                        sender->ExecuteScript(scriptW.c_str(), nullptr);
                                                    }
                                                    return S_OK;
                                                }
                                            ).Get(),
                                            &g_navCompletedToken
                                        );
                                        g_hasNavToken = true;
                                    }
                                }

                                RECT bounds = cocosRectToWinRect(hwnd, cocosFrameRect);
                                g_webViewController->put_Bounds(bounds);
                                g_webViewController->put_IsVisible(TRUE);
                                applyRoundedRegionToWebView(hwnd, bounds);

                                if (g_webView) {
                                    g_webView->Navigate(targetUrl.c_str());
                                }
                                return S_OK;
                            }
                        ).Get()
                    );
                }
            ).Get()
        );
    }
}
#endif

bool ToolsLayer::init() {
    if (!CCLayer::init()) return false;

    this->setKeypadEnabled(true);

    auto winSize = CCDirector::sharedDirector()->getWinSize();

    auto background = createLayerBG();
    background->setColor({80, 80, 80});
    background->setZOrder(-2);
    background->setID("background");
    this->addChild(background);

    const float panelHeight = 47.f;
    auto panel = CCLayerColor::create({20, 20, 20, 255});
    panel->setAnchorPoint({0.f, 0.f});
    panel->setContentSize({winSize.width, panelHeight});
    panel->setPosition({0.f, winSize.height - panelHeight});
    panel->setZOrder(-1);
    panel->setID("panel");
    this->addChild(panel);

    auto exitButton = Button::createWithSpriteFrameName(
        "GJ_arrow_02_001.png",
        [this](auto) {
            this->onClose(nullptr);
        }
    );
    exitButton->setScale(0.75f);

    auto exitMenu = CCMenu::create();
    exitMenu->setPosition({26.f, winSize.height - panelHeight / 2.f});
    exitMenu->setID("close-menu");
    exitMenu->addChild(exitButton);
    this->addChild(exitMenu, 1000);

    std::time_t now = std::time(nullptr);
    std::tm local{};
    if (Mod::get()->getSettingValue<bool>("winter-snow") &&
    #if defined(_WIN32)
        localtime_s(&local, &now) == 0 &&
    #else
        localtime_r(&now, &local) != nullptr &&
    #endif
    (local.tm_mon == 11 || local.tm_mon == 0 || local.tm_mon == 1)) {
        auto* snow = CCParticleSnow::createWithTotalParticles(700);
        snow->setID("snow");
        this->addChild(snow, 900);
    }

    const float padding = 16.f;
    CCSize frameSize{
        std::max(320.f, winSize.width - padding * 2.f),
        std::max(200.f, winSize.height - panelHeight - padding * 2.f)
    };
    CCPoint frameCenter{
        winSize.width / 2.f,
        (winSize.height - panelHeight) / 2.f
    };

    auto frame = NineSlice::create("square02_001.png");
    frame->setContentSize(frameSize);
    frame->setPosition(frameCenter);
    frame->setOpacity(120);
    frame->setID("dashboard-frame");
    this->addChild(frame, 1);

    const float inset = 10.f;
    CCRect webRect{
        frameCenter.x - frameSize.width / 2.f + inset,
        frameCenter.y - frameSize.height / 2.f + inset,
        frameSize.width - inset * 2.f,
        frameSize.height - inset * 2.f
    };

#if defined(GEODE_IS_WINDOWS) && defined(RD_HAS_WEBVIEW2)
    createWindowsWebView(L"https://www.rusdash.com/dashboard", webRect);
#elif defined(GEODE_IS_ANDROID)
    (void)webRect;
    auto label = CCLabelBMFont::create(
        "Dashboard on Android opens in browser",
        "bigFont.fnt"
    );
    label->setScale(0.55f);
    label->setPosition({frameCenter.x, frameCenter.y + 28.f});
    this->addChild(label, 2);

    auto openSprite = ButtonSprite::create("Open Dashboard");
    auto openSprite = ButtonSprite::create("Open Dashboard");
    auto openBtn = CCMenuItemExt::createSpriteExtra(openSprite, [](CCMenuItem*) {
        geode::utils::web::openLinkInBrowser("https://www.rusdash.com/dashboard");
    });
    
    openBtn->setCallback([](CCObject*) {
        geode::utils::web::openLinkInBrowser("https://www.rusdash.com/dashboard");
    });

    auto menu = CCMenu::create();
    menu->setPosition({frameCenter.x, frameCenter.y - 18.f});
    menu->addChild(openBtn);
    this->addChild(menu, 2);
#else
    (void)webRect;
    auto fallback = CCLabelBMFont::create(
        "WebView не подключён для этой платформы",
        "bigFont.fnt"
    );
    fallback->setScale(0.55f);
    fallback->setPosition(frameCenter);
    this->addChild(fallback, 2);
#endif

    return true;
}

ToolsLayer* ToolsLayer::create() {
    auto ret = new ToolsLayer();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

CCScene* ToolsLayer::scene() {
    auto scene = CCScene::create();
    scene->addChild(ToolsLayer::create());

    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));

    return scene;
}

void ToolsLayer::onExit() {
#if defined(GEODE_IS_WINDOWS) && defined(RD_HAS_WEBVIEW2)
    destroyNativeWebView();
#endif
    CCLayer::onExit();
}

ToolsLayer::~ToolsLayer() {
#if defined(GEODE_IS_WINDOWS) && defined(RD_HAS_WEBVIEW2)
    destroyNativeWebView();
#endif
}

void ToolsLayer::onClose(CCObject* sender) {
    (void)sender;
#if defined(GEODE_IS_WINDOWS) && defined(RD_HAS_WEBVIEW2)
    destroyNativeWebView();
#endif
    this->setKeypadEnabled(false);
    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, CreatorLayer::scene()));
}

void ToolsLayer::keyBackClicked() {
    this->onClose(nullptr);
}
