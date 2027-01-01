using namespace geode::prelude;

#include "../hpp/selectMenu.hpp"
#include "../hpp/rd_net.hpp"
#include "../ChatBubble/bubble.hpp"
#include <matjson.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/loader/Event.hpp>
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ProgressBar.hpp>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <asp/fs.hpp>

static TaskHolder<web::WebResponse> s_updateCheckTask;
static TaskHolder<web::WebResponse> s_downloadTask;
static bool s_updateDismissedThisSession = false;

// --- Globed check & button hiding (moved from hook.cpp) ---
static Ref<CCMenuItemSpriteExtra> g_globedBtn = nullptr;
static bool g_checkingGlobed = false;
static bool g_rusDashGlobedOnline = false;
static std::string g_lastServerUrl;
static std::chrono::steady_clock::time_point g_lastCheckTime{};
static async::TaskHolder<web::WebResponse> g_globedCheckTask;

static constexpr auto kGlobedCheckInterval = std::chrono::seconds(60);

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

static void showGlobedOfflineAlert(std::string const& reason = "") {
    std::string msg = reason.empty() ? "Сервер мультиплеера <cg>RusDash</c> в данный момент недоступен." : reason;
    FLAlertLayer::create("Мультиплеер", msg, "OK")->show();
}

void checkAndOpenGlobed(bool openAfterCheck) {
    if (g_checkingGlobed) return;

    auto now = std::chrono::steady_clock::now();
    if (g_rusDashGlobedOnline && !g_lastServerUrl.empty()) {
        if (openAfterCheck) {
            applyRusDashGlobedUrl(g_lastServerUrl);
            if (!tryActivateGlobedButton()) {
                showGlobedOfflineAlert("Не удалось открыть меню Globed. Попробуй ещё раз.");
            }
            return;
        }

        if (now - g_lastCheckTime < kGlobedCheckInterval) {
            return;
        }
    }

    g_checkingGlobed = true;

    std::string url = "https://www.rusdash.com/database/getGlobedStats.php";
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
                        showGlobedOfflineAlert(reason);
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
                        showGlobedOfflineAlert(
                            "Сервер готов, но не удалось открыть меню Globed.\n"
                            "Открой его вручную из главного меню."
                        );
                    }
                }
            });
        }
    );
}
// ----------------------------------------------------------

class UpdateCompletePopup : public Popup {
protected:
    bool init() override {
        if (!Popup::init(300.f, 160.f)) return false;

        this->setTitle("Update Complete");

        auto winSize = m_mainLayer->getContentSize();

        auto descLabel = CCLabelBMFont::create(
            "RusDash has been successfully updated!\nRestart the game to apply changes.",
            "chatFont.fnt"
        );
        descLabel->setAlignment(kCCTextAlignmentCenter);
        descLabel->setScale(0.85f);
        descLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 8.f });
        m_mainLayer->addChild(descLabel);

        auto btnSprite = ButtonSprite::create("Restart", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto btnItem = CCMenuItemSpriteExtra::create(
            btnSprite,
            this,
            menu_selector(UpdateCompletePopup::onRestart)
        );

        auto menu = CCMenu::create();
        menu->addChild(btnItem);
        menu->setPosition({ winSize.width / 2.f, 34.f });
        m_mainLayer->addChild(menu);

        if (m_closeBtn) {
            m_closeBtn->setVisible(false);
        }

        return true;
    }

    void onRestart(CCObject*) {
        game::restart(true, false);
    }

    void keyBackClicked() override {

    }

public:
    static UpdateCompletePopup* create() {
        auto ret = new UpdateCompletePopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class UpdateDownloadPopup : public geode::Popup {
protected:
    geode::ProgressBar* m_progressBar = nullptr;
    CCLabelBMFont* m_percentLabel = nullptr;
    CCLabelBMFont* m_mbLabel = nullptr;

    bool init(std::string const& downloadUrl) {
        if (!Popup::init(340.f, 150.f)) return false;

        this->setTitle("Downloading Update...");

        if (m_closeBtn) {
            m_closeBtn->setVisible(false);
        }

        auto winSize = m_mainLayer->getContentSize();
        float centerY = winSize.height / 2.f + 4.f;

        m_progressBar = geode::ProgressBar::create(geode::ProgressBar::Style::Level);
        m_progressBar->setFillColor({ 0, 255, 60 });
        m_progressBar->setScale(0.95f);
        float barX = winSize.width / 2.f - 20.f;
        m_progressBar->setPosition({ barX, centerY });
        m_mainLayer->addChild(m_progressBar, 2);

        m_percentLabel = CCLabelBMFont::create("0%", "bigFont.fnt");
        m_percentLabel->setAnchorPoint({ 0.f, 0.5f });
        m_percentLabel->setScale(0.45f);
        m_percentLabel->setPosition({
            barX + m_progressBar->getScaledContentWidth() / 2.f + 8.f,
            centerY + 1.f
        });
        m_mainLayer->addChild(m_percentLabel, 3);

        m_mbLabel = CCLabelBMFont::create("0.0 MB downloaded", "chatFont.fnt");
        m_mbLabel->setScale(0.8f);
        m_mbLabel->setPosition({ winSize.width / 2.f, centerY - 24.f });
        m_mainLayer->addChild(m_mbLabel, 3);

        this->startDownload(downloadUrl);
        return true;
    }

    void keyBackClicked() override {

    }

    void updateProgress(double downloadedBytes, double totalBytes) {
        double downloadedMB = downloadedBytes / (1024.0 * 1024.0);

        if (totalBytes > 0.0) {
            double totalMB = totalBytes / (1024.0 * 1024.0);
            m_mbLabel->setString(fmt::format("{:.1f} / {:.1f} MB", downloadedMB, totalMB).c_str());

            float percent = std::clamp(static_cast<float>((downloadedBytes / totalBytes) * 100.0), 0.f, 100.f);
            m_percentLabel->setString(fmt::format("{}%", static_cast<int>(percent)).c_str());

            if (m_progressBar) {
                m_progressBar->updateProgress(percent);
            }
        } else {
            m_mbLabel->setString(fmt::format("{:.1f} MB downloaded", downloadedMB).c_str());
            m_percentLabel->setString("...");
        }
    }

    void startDownload(std::string const& downloadUrl) {
        auto newModPath = dirs::getModsDir() / (Mod::get()->getID() + ".geode.new");

        auto req = web::WebRequest();
        req.header("User-Agent", "RusDash-Updater");

        Ref<UpdateDownloadPopup> self = this;

        req.onProgress([self](web::WebProgress const& progress) {
            double downloaded = static_cast<double>(progress.downloaded());
            double total = static_cast<double>(progress.downloadTotal());

            Loader::get()->queueInMainThread([self, downloaded, total]() {
                if (self && self->getParent()) {
                    self->updateProgress(downloaded, total);
                }
            });
        });

        s_downloadTask.spawn(
            req.get(downloadUrl),
            [self, newModPath](web::WebResponse res) {
                if (!res.ok() || res.code() != 200) {
                    log::error("Update download failed. HTTP {}", res.code());
                    Loader::get()->queueInMainThread([self]() {
                        if (self) self->onClose(nullptr);
                        Notification::create("Download failed!", NotificationIcon::Error, 3.0f)->show();
                    });
                    return;
                }

                auto bytes = res.data();
                if (bytes.empty()) {
                    Loader::get()->queueInMainThread([self]() {
                        if (self) self->onClose(nullptr);
                        Notification::create("Downloaded file is empty!", NotificationIcon::Error, 3.0f)->show();
                    });
                    return;
                }

                std::ofstream file(newModPath.string(), std::ios::binary | std::ios::trunc);
                if (file.is_open()) {
                    file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
                    file.close();
                    log::info("New version staged as .geode.new ({} bytes)", bytes.size());

                    auto currentModPath = dirs::getModsDir() / (Mod::get()->getID() + ".geode");
                    auto rmRes = asp::fs::remove(currentModPath);
                    if (rmRes.isOk()) {
                        (void)asp::fs::rename(newModPath, currentModPath);
                    }

                    if (auto unzippedDirRes = (dirs::getGeodeDir() / "unzipped" / Mod::get()->getID()).toStdPath(); unzippedDirRes.isOk()) {
                        auto unzippedDir = unzippedDirRes.unwrap();
                        std::error_code ec;
                        if (std::filesystem::exists(unzippedDir, ec)) {
                            std::filesystem::remove_all(unzippedDir, ec);
                        }
                    }

                    Loader::get()->queueInMainThread([self]() {
                        if (self) self->onClose(nullptr);
                        if (auto popup = UpdateCompletePopup::create()) {
                            popup->show();
                        }
                    });
                } else {
                    Loader::get()->queueInMainThread([self]() {
                        if (self) self->onClose(nullptr);
                        Notification::create("Installation failed!", NotificationIcon::Error, 3.0f)->show();
                    });
                }
            }
        );
    }

public:
    static UpdateDownloadPopup* create(std::string const& downloadUrl) {
        auto ret = new UpdateDownloadPopup();
        if (ret && ret->init(downloadUrl)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class UpdateAvailablePopup : public geode::Popup {
protected:
    std::string m_downloadUrl;
    bool m_isCritical = false;

    bool init(std::string const& downloadUrl, bool isCritical) {
        if (!Popup::init(360.f, isCritical ? 200.f : 185.f)) return false;

        m_downloadUrl = downloadUrl;
        m_isCritical = isCritical;
        this->setTitle("Update Available");

        auto winSize = m_mainLayer->getContentSize();

        std::string descText = isCritical
            ? "You are currently using an outdated version of <cy>RusDash</c>.\n"
              "A new update is ready with <cg>new features</c>, improvements, and bug fixes!\n"
              "<cr>This is a critical update. You must update to continue playing.</c>"
            : "You are currently using an outdated version of <cy>RusDash</c>.\n"
              "A new update is ready with <cg>new features</c>, improvements, and bug fixes!";

        auto descArea = MDTextArea::create(
            descText,
            { winSize.width - 45.f, isCritical ? 95.f : 80.f }
        );
        descArea->setAnchorPoint({ 0.5f, 0.5f });
        descArea->setPosition({ winSize.width / 2.f, winSize.height / 2.f + 8.f });
        if (auto bg = descArea->getChildByType<CCScale9Sprite>(0)) {
            bg->setVisible(false);
        }
        m_mainLayer->addChild(descArea);

        auto updateSpr = ButtonSprite::create("Update now", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto updateBtn = CCMenuItemSpriteExtra::create(
            updateSpr,
            this,
            menu_selector(UpdateAvailablePopup::onUpdateNow)
        );

        auto menu = CCMenu::create();
        menu->addChild(updateBtn);

        if (!isCritical) {
            auto laterSpr = ButtonSprite::create("Maybe Later", "goldFont.fnt", "GJ_button_06.png", 0.8f);
            auto laterBtn = CCMenuItemSpriteExtra::create(
                laterSpr,
                this,
                menu_selector(UpdateAvailablePopup::onMaybeLater)
            );
            menu->addChild(laterBtn);
            menu->alignItemsHorizontallyWithPadding(15.f);
        } else {
            if (m_closeBtn) {
                m_closeBtn->setVisible(false);
            }
        }

        menu->setPosition({ winSize.width / 2.f, 32.f });
        m_mainLayer->addChild(menu);

        return true;
    }

    void onUpdateNow(CCObject*) {
        std::string url = m_downloadUrl;
        Popup::onClose(nullptr);
        if (auto dlPopup = UpdateDownloadPopup::create(url)) {
            dlPopup->show();
        }
    }

    void onMaybeLater(CCObject*) {
        if (m_isCritical) return;
        s_updateDismissedThisSession = true;
        Popup::onClose(nullptr);
    }

    void onClose(CCObject* sender) override {
        if (m_isCritical) return;
        s_updateDismissedThisSession = true;
        Popup::onClose(sender);
    }

    void keyBackClicked() override {
        if (m_isCritical) return;
        s_updateDismissedThisSession = true;
        Popup::keyBackClicked();
    }

public:
    static UpdateAvailablePopup* create(std::string const& downloadUrl, bool isCritical) {
        auto ret = new UpdateAvailablePopup();
        if (ret && ret->init(downloadUrl, isCritical)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

#include <Geode/modify/MenuLayer.hpp>
class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        std::string modVersion = Mod::get()->getVersion().toVString();

        #ifdef BRELEASE
        if (!s_updateDismissedThisSession) {
            std::string body = "modVersion=" + modVersion;
            std::string url = "https://www.rusdash.com/database/getGJVersion22.php";

            auto req = web::WebRequest();
            req.bodyString(body);
            req.timeout(asp::Duration(15, 0));
            rd_net::signRequest(req, url, body);

            s_updateCheckTask.spawn(
                req.post(url),
                [](web::WebResponse res) {
                    if (!res.ok()) return;

                    auto body = res.string();
                    if (!body) return;

                    std::string responseStr = body.unwrap();

                    while (!responseStr.empty() && std::isspace(static_cast<unsigned char>(responseStr.back()))) responseStr.pop_back();
                    while (!responseStr.empty() && std::isspace(static_cast<unsigned char>(responseStr.front()))) responseStr.erase(responseStr.begin());

                    if (responseStr == "1" || responseStr == "true" || responseStr.empty()) return;

                    std::string downloadUrl;
                    bool isCritical = false;

                    if (auto sepPos = responseStr.find('|'); sepPos != std::string::npos) {
                        std::string typeStr = responseStr.substr(0, sepPos);
                        downloadUrl = responseStr.substr(sepPos + 1);
                        if (typeStr == "critical" || typeStr == "1" || typeStr == "true") {
                            isCritical = true;
                        }
                    }
                    else {
                        downloadUrl = responseStr;
                    }

                    if (!downloadUrl.starts_with("http://") && !downloadUrl.starts_with("https://")) return;

                    Loader::get()->queueInMainThread([downloadUrl, isCritical]() {
                        if (!isCritical && s_updateDismissedThisSession) return;
                        if (auto popup = UpdateAvailablePopup::create(downloadUrl, isCritical)) {
                            popup->show();
                        }
                    });
                }
            );
        }
        #endif

        if (!MenuLayer::init()) return false;

        int accountId = GJAccountManager::sharedState()->m_accountID;
        log::info("[chat-ws] MenuLayer accountId={}", accountId);
        ChatBubbleManager::get().setAccountId(accountId);
        ChatBubbleSocket::get().start("ws://82.148.249.186:8788", accountId);
        ChatBubbleManager::get().setInChatList(false);
        ChatBubbleManager::get().setActiveChatId("");
        ChatBubbleManager::get().syncWithCurrentScene();

        #ifdef BDEBUG
        Loader::get()->queueInMainThread([]() {
            ChatBubbleManager::get().debugSpawnSamples();
        });
        #endif

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto themesButton = CCMenuItemSpriteExtra::create(
            CircleButtonSprite::createWithSpriteFrameName("tabsek.png"_spr, 0.85f, CircleBaseColor::Blue, CircleBaseSize::MediumAlt),
            this,
            menu_selector(MyMenuLayer::onOpenSettings)
        );

        themesButton->setID("themes-button"_spr);

        if (auto bottomMenu = this->getChildByID("bottom-menu")) {
            bottomMenu->addChild(themesButton);
            bottomMenu->updateLayout();
        }

        // Hide Globed button from main menu if RusDash Globed is online
        queueInMainThread([self = Ref(this)]() {
            if (g_rusDashGlobedOnline) {
                hideGlobedButtonFromMenu(self);
            }
        });

        auto versionLabel = Label::create(
            modVersion,
            "bigFont.fnt"
        );

        versionLabel->setScale(0.7f);
        versionLabel->setID("version"_spr);
        versionLabel->setPosition({winSize.width / 2.f, winSize.height - versionLabel->getContentSize().height / 2.f - 2.f});
        versionLabel->setOpacity(100);

        this->addChild(versionLabel);

        return true;
    }

    static auto onModify(auto) {
        CCTexturePack rd;
        rd.m_id = std::string(Mod::get()->getID());
        rd.m_paths.push_back((Mod::get()->getResourcesDir() / "resources").string());
        CCFileUtils::get()->addTexturePack(rd);
    }

    void onOpenSettings(CCObject *) {
        if (GJAccountManager::sharedState()->m_accountID > 0) {
            ThemePopup::create()->show();
        } else {
            openSettingsPopup(Mod::get());
        }
    }
};

$on_mod(Loaded) {
    checkAndOpenGlobed(false);

    auto currentModPath = dirs::getModsDir() / (Mod::get()->getID() + ".geode");
    auto stagedModPath = dirs::getModsDir() / (Mod::get()->getID() + ".geode.new");

    if (stagedModPath.exists()) {
        if (currentModPath.exists()) {
            auto rm = asp::fs::remove(currentModPath);
            if (rm.isErr()) {
                log::warn("Could not remove old .geode directly, trying rename fallback: {}", rm.unwrapErr());
                auto backupPath = dirs::getModsDir() / (Mod::get()->getID() + ".geode.old");
                (void)asp::fs::remove(backupPath);
                (void)asp::fs::rename(currentModPath, backupPath);
            }
        }
        auto ren = asp::fs::rename(stagedModPath, currentModPath);
        if (ren.isOk()) {
            log::info("RusDash successfully auto-replaced on startup!");
            if (auto unzippedDirRes = (dirs::getGeodeDir() / "unzipped" / Mod::get()->getID()).toStdPath(); unzippedDirRes.isOk()) {
                auto unzippedDir = unzippedDirRes.unwrap();
                std::error_code ec;
                if (std::filesystem::exists(unzippedDir, ec)) {
                    std::filesystem::remove_all(unzippedDir, ec);
                }
            }
            game::restart(true, false);
        } else {
            log::error("Failed to apply update on startup: {}", ren.unwrapErr());
        }
    }

    ChatBubbleManager::get().setSupportedScenePredicate([](CCScene* scene) {
        if (!scene) return false;
        auto* children = scene->getChildren();
        if (!children) return false;
        for (unsigned int i = 0; i < children->count(); ++i) {
            auto* child = children->objectAtIndex(i);
            if (dynamic_cast<LoadingLayer*>(child) || dynamic_cast<PlayLayer*>(child)) {
                return false;
            }
        }
        return true;
    });

    ChatBubbleManager::get().setOpenChatHandler([](std::string const& chatId) {
        if (PlayLayer::get()) return;
        auto threadId = geode::utils::numFromString<int>(chatId).unwrapOr(0);
        if (threadId <= 0) return;
        ChatBubbleManager::get().dismissChat(chatId);
    });
}

#include <Geode/modify/GameManager.hpp>
class $modify(GameManager) {
    bool getGameVariable(char const* tag) {
        if (std::string(tag) == "0024") return true;
        if (std::string(tag) == "0128") return false;

        return GameManager::getGameVariable(tag);
    };
};

#include <Geode/modify/PlayLayer.hpp>
class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects))
            return false;

        ChatBubbleManager::get().clearAll();

        #ifdef GEODE_IS_DESKTOP
        if (auto ui = this->getChildByID("UILayer")) {
            if (auto pauseMenu = ui->getChildByID("pause-button-menu")) {
                pauseMenu->setVisible(false);
            }
        }
        #endif

        return true;
    }
};

#include <Geode/modify/LoadingLayer.hpp>
class $modify(LoadingLayer) {
    bool init(bool refresh) {
        if (!LoadingLayer::init(refresh)) return false;

        ChatBubbleManager::get().clearAll();

        if (auto logo = this->getChildByID("gd-logo")) {
            logo->setScale(1.25f);
        }

        return true;
    }
};

#include <Geode/modify/CCDirector.hpp>
class $modify(RDDirector, CCDirector) {
    bool replaceScene(CCScene* scene) {
        ChatBubbleManager::get().onWillChangeScene(scene);
        return CCDirector::replaceScene(scene);
    }

    void pushScene(CCScene* scene) {
        ChatBubbleManager::get().onWillChangeScene(scene);
        CCDirector::pushScene(scene);
    }

    void popScene() {
        ChatBubbleManager::get().onWillChangeScene(nullptr);
        CCDirector::popScene();
    }
};

#ifdef BDEBUG
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/utils/Keyboard.hpp>
class $modify(LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI))
            return false;

        this->addEventListener("",
            KeyboardInputEvent(KEY_K),
            [this](KeyboardInputData& data) {
                if (data.action == KeyboardInputData::Action::Press) {
                    clipboard::write(getLevelString());
                }

                return ListenerResult::Propagate;
            }
        );

        return true;
    }
};
#endif