#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/AppDelegate.hpp>

#ifdef GEODE_IS_DESKTOP
#include <discord-rpc.hpp>
#endif

using namespace geode::prelude;

constexpr const char* APPLICATION_ID = "1556986752181473370";

class RusDashRPC {
public:
    static inline std::time_t s_startTime = 0;
    static void init() {
#ifdef GEODE_IS_DESKTOP
        s_startTime = std::time(nullptr);
        auto& rpc = discord::RPCManager::get();
        rpc.setClientID(APPLICATION_ID);

        rpc.onReady([](const discord::User& user) {
            log::info("[RusDash RPC] Подключено к Discord: {}", user.username);
            discord::Presence::get().refresh();
        });

        rpc.onErrored([](int code, std::string_view message) {
            log::error("[RusDash RPC] Ошибка ({}): {}", code, message);
        });

        rpc.initialize();
#endif
    }

    static void update(const std::string& details, const std::string& state = "", const std::string& smallIcon = "") {
#ifdef GEODE_IS_DESKTOP
        auto& presence = discord::Presence::get();
        presence.clear()
            .setDetails(details)
            .setState(state)
            .setStartTimestamp(s_startTime)
            .setLargeImageKey("rusdash_logo")
            .setLargeImageText("RusDash");

        if (!smallIcon.empty()) {
            presence.setSmallImageKey(smallIcon);
        }

        presence.refresh();
#endif
    }

    static void shutdown() {
#ifdef GEODE_IS_DESKTOP
        discord::RPCManager::get().shutdown();
#endif
    }
};

$on_mod(Loaded) {
    RusDashRPC::init();
    RusDashRPC::update("В главном меню", "Выбирает уровень");
}

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        RusDashRPC::update("В главном меню", "Выбирает уровень");
        return true;
    }
};

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        std::string levelName = level->m_levelName;
        std::string creator = level->m_creatorName.empty() ? "RobTop" : level->m_creatorName;

        RusDashRPC::update("Проходит " + levelName, "от " + creator, "play_icon");
        return true;
    }
    void onQuit() {
        PlayLayer::onQuit();
        RusDashRPC::update("В главном меню", "Выбирает уровень");
    }
};

class $modify(LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        std::string levelName = level->m_levelName.empty() ? "Без названия" : level->m_levelName;
        RusDashRPC::update("Строит в редакторе", "Уровень: " + levelName, "editor_icon");
        return true;
    }
    void onExit() {
        LevelEditorLayer::onExit();
        RusDashRPC::update("В главном меню", "Выбирает уровень");
    }
};

class $modify(GJGarageLayer) {
    bool init() {
        if (!GJGarageLayer::init()) return false;
        RusDashRPC::update("В гараже", "Настраивает иконки", "garage_icon");
        return true;
    }
    void onBack(CCObject* sender) {
        GJGarageLayer::onBack(sender);
        RusDashRPC::update("В главном меню", "Выбирает уровень");
    }
};

class $modify(AppDelegate) {
    void applicationWillTerminate() {
        RusDashRPC::shutdown();
        AppDelegate::applicationWillTerminate();
    }
};