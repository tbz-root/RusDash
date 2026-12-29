using namespace geode::prelude;

#include "tools/ToolsLayer.hpp"
#include "dllist/DLLayer.hpp"
#include "../hpp/rd_net.hpp"
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/web.hpp>
#include <chrono>
static Ref<CCMenuItemSpriteExtra> g_globedBtn = nullptr;
static bool g_checkingGlobed = false;
static bool g_rusDashGlobedOnline = false;
static std::string g_lastServerUrl;
static std::chrono::steady_clock::time_point g_lastCheckTime{};
static async::TaskHolder<web::WebResponse> g_globedCheckTask;

static constexpr auto kCheckInterval = std::chrono::seconds(60);

static void applyRusDashGlobedUrl(std::string const& url) {
#ifdef GEODE_IS_WINDOWS
    if (url.empty()) {
        _putenv_s("GLOBED_MAIN_SERVER_URL", "");
    } else {
        _putenv_s("GLOBED_MAIN_SERVER_URL", url.c_str());
    }
#else
    if (url.empty()) {
        unsetenv("GLOBED_MAIN_SERVER_URL");
    } else {
        setenv("GLOBED_MAIN_SERVER_URL", url.c_str(), 1);
    }
#endif

    auto configDir = dirs::getModConfigDir() / "dankmeme.globed2";
    auto urlFile = configDir / "globed-server-url.txt";

    std::error_code ec;
    if (url.empty()) {
        std::filesystem::remove(urlFile.string(), ec);
        g_lastServerUrl.clear();
        return;
    }

    if (url == g_lastServerUrl) {
        return;
    }

    (void)file::createDirectoryAll(configDir);
    auto writeRes = file::writeString(urlFile, url);
    if (!writeRes) {
        log::warn("Failed to write globed-server-url.txt: {}", writeRes.unwrapErr());
    } else {
        log::info("Globed main server URL set to: {}", url);
        g_lastServerUrl = url;
    }
}

static void hideGlobedButtonFromMenu(CCLayer* menuLayer) {
    if (!menuLayer || !g_rusDashGlobedOnline) return;

    auto* bm = menuLayer->getChildByID("bottom-menu");
    if (!bm) return;

    auto* globedBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(
        bm->getChildByID("dankmeme.globed2/main-menu-button")
    );
    if (!globedBtn) return;

    if (!g_globedBtn) {
        g_globedBtn = globedBtn;
        globedBtn->removeFromParentAndCleanup(false);

        auto* hiddenMenu = CCMenu::create();
        hiddenMenu->setPosition({-9999.f, -9999.f});
        hiddenMenu->setID("rusdash-hidden-globed-menu");
        hiddenMenu->addChild(globedBtn);
        OverlayManager::get()->addChild(hiddenMenu);
    } else if (globedBtn->getParent() == bm) {
        globedBtn->removeFromParent();
    }

    bm->updateLayout();
}

static bool tryActivateGlobedButton() {
    if (g_globedBtn) {
        g_globedBtn->activate();
        return true;
    }

    if (auto* scene = CCDirector::get()->getRunningScene()) {
        if (auto* menuLayer = scene->getChildByType<MenuLayer*>(0)) {
            if (auto* bm = menuLayer->getChildByID("bottom-menu")) {
                if (auto* btn = typeinfo_cast<CCMenuItemSpriteExtra*>(
                    bm->getChildByID("dankmeme.globed2/main-menu-button")
                )) {
                    btn->activate();
                    return true;
                }
            }
        }
    }

    auto* tempMenu = MenuLayer::create();
    hideGlobedButtonFromMenu(tempMenu);
    if (g_globedBtn) {
        g_globedBtn->activate();
        return true;
    }

    return false;
}

static void showOfflineAlert(std::string const& reason = "") {
    std::string msg = reason.empty() ? "Сервер мультиплеера <cg>RusDash</c> в данный момент недоступен." : reason;
    FLAlertLayer::create("Мультиплеер", msg, "OK")->show();
}

static void checkAndOpenGlobed(bool openAfterCheck) {
    if (g_checkingGlobed) return;

    auto now = std::chrono::steady_clock::now();
    if (g_rusDashGlobedOnline && !g_lastServerUrl.empty()) {
        if (openAfterCheck) {
            applyRusDashGlobedUrl(g_lastServerUrl);
            if (!tryActivateGlobedButton()) {
                showOfflineAlert("Не удалось открыть меню Globed. Попробуй ещё раз.");
            }
            return;
        }

        if (now - g_lastCheckTime < kCheckInterval) {
            return;
        }
    }

    g_checkingGlobed = true;

    std::string url = "https://www.rustps.online/database/getGlobedStats.php";
    std::string body = "modVersion=" + Mod::get()->getVersion().toVString();

    auto req = web::WebRequest();
    req.bodyString(body);
    req.timeout(asp::Duration(15, 0));
    rd_net::signRequest(req, url, body);

    g_globedCheckTask.spawn(
        req.post(url),
        [openAfterCheck](web::WebResponse res) {
            Loader::get()->queueInMainThread([openAfterCheck, res = std::move(res)]() mutable {
                g_checkingGlobed = false;

                auto fail = [&](std::string const& reason = "") {
                    g_rusDashGlobedOnline = false;
                    g_lastServerUrl.clear();
                    applyRusDashGlobedUrl("");
                    if (openAfterCheck) {
                        showOfflineAlert(reason);
                    }
                };

                if (!res.ok()) {
                    log::warn("Globed stats request failed: HTTP {}", res.code());
                    fail();
                    return;
                }

                auto jsonRes = res.json();
                if (!jsonRes) {
                    log::warn("Globed stats: invalid JSON");
                    fail();
                    return;
                }

                auto json = jsonRes.unwrap();
                bool isOnline = json["online"].asBool().unwrapOr(false);
                std::string serverUrl = json["url"].asString().unwrapOr("");
                std::string reason = json["message"].asString().unwrapOr("");

                g_lastCheckTime = std::chrono::steady_clock::now();

                if (!isOnline || serverUrl.empty()) {
                    log::info("Globed server offline: {}", reason);
                    fail(reason);
                    return;
                }

                g_rusDashGlobedOnline = true;
                g_lastServerUrl = serverUrl;
                applyRusDashGlobedUrl(serverUrl);

                if (auto* scene = CCDirector::get()->getRunningScene()) {
                    if (auto* menuLayer = scene->getChildByType<MenuLayer>(0)) {
                        hideGlobedButtonFromMenu(menuLayer);
                    }
                }

                if (openAfterCheck) {
                    if (!tryActivateGlobedButton()) {
                        showOfflineAlert(
                            "Сервер готов, но не удалось открыть меню Globed.\n"
                            "Открой его вручную из главного меню."
                        );
                    }
                }
            });
        }
    );
}

$on_mod(Loaded) {
    checkAndOpenGlobed(false);
}

// class $modify(MyMenuLayer, MenuLayer) {
//     bool init() {
//         if (!MenuLayer::init()) return false;

//         queueInMainThread([self = Ref(this)]() {
//             if (g_rusDashGlobedOnline) {
//                 hideGlobedButtonFromMenu(self);
//             }
//         });

//         return true;
//     }
// };

class $modify(MyCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto* menu = this->getChildByID("creator-buttons-menu");
        if (!menu) return true;

        if (auto* vsBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(
            menu->getChildByID("versus-button")
        )) {
            int oldZ = vsBtn->getZOrder();
            vsBtn->removeFromParent();

            auto* vsSpr = CCSprite::createWithSpriteFrameName("GJ_versusBtn_001.png");
            vsSpr->setScale(0.75f);

            auto* newVsBtn = CCMenuItemExt::createSpriteExtra(vsSpr, [](CCMenuItem*) {
                checkAndOpenGlobed(true);
            });
            newVsBtn->setID("versus-button");
            newVsBtn->setZOrder(oldZ);
            menu->addChild(newVsBtn);
        }

        auto* toolsSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        toolsSprite->setScale(0.75f);

        auto* toolsButton = CCMenuItemSpriteExtra::create(
            toolsSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );
        toolsButton->setID("tools-button");
        toolsButton->setZOrder(10);
        menu->addChild(toolsButton);

        auto* demonListSprite = CCSprite::createWithSpriteFrameName("RD_demonBtn_001.png"_spr);
        demonListSprite->setScale(0.75f);

        auto* demonListButton = CCMenuItemSpriteExtra::create(
            demonListSprite,
            this,
            menu_selector(MyCreatorLayer::onList)
        );
        demonListButton->setID("demonlist-button");
        demonListButton->setZOrder(4);
        menu->addChild(demonListButton);

        menu->setContentSize({
            menu->getContentWidth() + toolsButton->getContentWidth(),
            menu->getContentHeight()
        });

        std::vector<int> reserved;
        for (auto* child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (child->getZOrder() > 0) {
                reserved.push_back(child->getZOrder());
            }
        }
        std::sort(reserved.begin(), reserved.end());

        int z = 0;
        for (auto* child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (child->getZOrder() == 0) {
                while (std::find(reserved.begin(), reserved.end(), z) != reserved.end()) {
                    ++z;
                }
                child->setZOrder(z++);
            }
        }

        menu->updateLayout();
        menu->setScale(0.95f);
        return true;
    }

    void onTools(CCObject* sender) {
        ToolsLayer::scene();
    }

    void onList(CCObject* sender) {
        DLLayer::scene();
    }
};