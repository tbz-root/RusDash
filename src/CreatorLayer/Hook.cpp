using namespace geode::prelude;

#include "tools/ToolsLayer.hpp"
#include "dllist/DLLayer.hpp"
#include "../hpp/rd_net.hpp"
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/web.hpp>

static Ref<CCMenuItemSpriteExtra> g_globedBtn = nullptr;
static bool g_checkingGlobed = false;
static bool g_rusDashGlobedOnline = false;
static async::TaskHolder<web::WebResponse> g_globedCheckTask;

static void applyRusDashGlobedUrl(std::string const& url) {
    #ifdef GEODE_IS_WINDOWS
    _putenv_s("GLOBED_MAIN_SERVER_URL", url.c_str());
    #else
    if (url.empty()) {
        unsetenv("GLOBED_MAIN_SERVER_URL");
    } else {
        setenv("GLOBED_MAIN_SERVER_URL", url.c_str(), 1);
    }
    #endif

    auto configDir = dirs::getModConfigDir() / "dankmeme.globed2";
    auto urlFile = configDir / "globed-server-url.txt";

    if (url.empty()) {
        std::error_code ec;
        std::filesystem::remove(urlFile.string(), ec);
        return;
    }

    (void)file::createDirectoryAll(configDir);
    (void)file::writeString(urlFile, url);
}

static void hideGlobedButtonFromMenu(CCLayer* menuLayer) {
    if (!menuLayer || !g_rusDashGlobedOnline) return;
    if (auto bm = menuLayer->getChildByID("bottom-menu")) {
        if (auto globedBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(bm->getChildByID("dankmeme.globed2/main-menu-button"))) {
            if (!g_globedBtn) {
                g_globedBtn = globedBtn;
                globedBtn->removeFromParentAndCleanup(false);

                auto hiddenMenu = CCMenu::create();
                hiddenMenu->setPosition({-9999.f, -9999.f});
                hiddenMenu->addChild(globedBtn);
                OverlayManager::get()->addChild(hiddenMenu);
            } else {
                globedBtn->removeFromParent();
            }
            bm->updateLayout();
        }
    }
}

static void checkAndOpenGlobed(bool openAfterCheck) {
    if (g_checkingGlobed) return;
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

                if (!res.ok()) {
                    g_rusDashGlobedOnline = false;
                    applyRusDashGlobedUrl("");
                    if (openAfterCheck) {
                        FLAlertLayer::create(
                            "Мультиплеер",
                            "Сервер мультиплеера <cg>RusDash</c> в данный момент недоступен.",
                            "OK"
                        )->show();
                    }
                    return;
                }

                auto jsonRes = res.json();
                if (!jsonRes) {
                    g_rusDashGlobedOnline = false;
                    applyRusDashGlobedUrl("");
                    if (openAfterCheck) {
                        FLAlertLayer::create(
                            "Мультиплеер",
                            "Сервер мультиплеера <cg>RusDash</c> в данный момент недоступен.",
                            "OK"
                        )->show();
                    }
                    return;
                }

                auto json = jsonRes.unwrap();
                bool isOnline = json["online"].asBool().unwrapOr(false);
                std::string serverUrl = json["url"].asString().unwrapOr("");
                std::string reason = json["message"].asString().unwrapOr("");

                if (!isOnline || serverUrl.empty()) {
                    g_rusDashGlobedOnline = false;
                    applyRusDashGlobedUrl("");
                    if (openAfterCheck) {
                        std::string msg = reason.empty()
                            ? "Сервер мультиплеера <cg>RusDash</c> в данный момент недоступен."
                            : reason;
                        FLAlertLayer::create("Мультиплеер", msg, "OK")->show();
                    }
                    return;
                }

                g_rusDashGlobedOnline = true;
                applyRusDashGlobedUrl(serverUrl);

                if (auto scene = CCDirector::get()->getRunningScene()) {
                    if (auto menuLayer = scene->getChildByType<MenuLayer*>(0)) {
                        hideGlobedButtonFromMenu(menuLayer);
                    }
                }

                if (openAfterCheck) {
                    if (!g_globedBtn) {
                        auto tempMenu = MenuLayer::create();
                        hideGlobedButtonFromMenu(tempMenu);
                    }
                    if (g_globedBtn) {
                        g_globedBtn->activate();
                    }
                }
            });
        }
    );
}

$on_mod(Loaded) {
    checkAndOpenGlobed(false);
}

class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        queueInMainThread([self = Ref(this)]() {
            if (g_rusDashGlobedOnline) {
                hideGlobedButtonFromMenu(self);
            }
        });

        return true;
    }
};

class $modify(MyCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto menu = this->getChildByID("creator-buttons-menu");
        if (!menu) return true;

        if (auto vsBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(menu->getChildByID("versus-button"))) {
            int oldZ = vsBtn->getZOrder();
            vsBtn->removeFromParent();

            auto vsSpr = CCSprite::createWithSpriteFrameName("GJ_versusBtn_001.png");
            vsSpr->setScale(0.75f);

            auto newVsBtn = CCMenuItemExt::createSpriteExtra(vsSpr, [](CCMenuItem*) {
                checkAndOpenGlobed(true);
            });
            newVsBtn->setID("versus-button");
            newVsBtn->setZOrder(oldZ);
            menu->addChild(newVsBtn);
        }

        auto toolsSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        toolsSprite->setScale(0.75f);
        
        auto toolsButton = CCMenuItemSpriteExtra::create(
            toolsSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );

        toolsButton->setID("tools-button");
        toolsButton->setZOrder(10);

        menu->addChild(toolsButton);

        auto demonListSprite = CCSprite::createWithSpriteFrameName("RD_demonBtn_001.png"_spr);
        demonListSprite->setScale(0.75f);
        
        auto demonListButton = CCMenuItemSpriteExtra::create(
            demonListSprite,
            this,
            menu_selector(MyCreatorLayer::onList)
        );

        demonListButton->setID("demonlist-button");
        demonListButton->setZOrder(4);

        menu->addChild(demonListButton);

        menu->setContentSize({menu->getContentWidth() + toolsButton->getContentWidth(), menu->getContentHeight()});

        std::vector<int> reserved;
        for (auto child : CCArrayExt<CCNode*>(menu->getChildren())) if (child->getZOrder() > 0) reserved.push_back(child->getZOrder());

        std::sort(reserved.begin(), reserved.end());

        int z = 0;
        for (auto child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (child->getZOrder() == 0) {
                while (std::find(reserved.begin(), reserved.end(), z) != reserved.end())
                    z++;
                child->setZOrder(z++);
            }
        }

        menu->updateLayout();

        return true;
    }

    void onTools(CCObject* sender) {
        ToolsLayer::scene();
    }

    void onList(CCObject* sender) {
        DLLayer::scene();
    }
};