using namespace geode::prelude;

#include <matjson.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/loader/Event.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include "../hpp/rd_net.hpp"
#include <future>
#include <dasshu.badgified/Badgified.hpp>

using namespace dasshu::badgified;

static std::unordered_map<int, std::vector<std::string>> s_userBadgesCache;
static std::unordered_map<int, std::vector<std::function<void()>>> s_pendingCallbacks;
static std::unordered_map<int, TaskHolder<web::WebResponse>> s_globalTasks;
static TaskHolder<web::WebResponse> s_themeTask;
static std::unordered_map<int, std::string> s_userThemeCache;

void fetchBadgesForUser(int accountID, std::function<void()> onComplete) {
    if (s_userBadgesCache.find(accountID) != s_userBadgesCache.end()) {
        onComplete();
        return;
    }

    if (s_pendingCallbacks.count(accountID)) {
        s_pendingCallbacks[accountID].push_back(onComplete);
        return;
    }

    s_pendingCallbacks[accountID] = {onComplete};

    std::string reqBody = "accountID=" + std::to_string(accountID);
    auto url = "https://www.rustps.online/database/getGJUserBadges22.php";

    auto req = web::WebRequest();
    req.bodyString(reqBody);
    req.timeout(asp::Duration::fromSecs(15));
    rd_net::signRequest(req, url, reqBody);

    s_globalTasks[accountID].spawn(
        req.post(url),
        [accountID](web::WebResponse res) {
            auto callbacks = std::move(s_pendingCallbacks[accountID]);
            s_pendingCallbacks.erase(accountID);
            s_globalTasks.erase(accountID);

            if (!res.ok()) {
                s_userBadgesCache[accountID] = {};
                for (auto const& cb : callbacks) cb();
                return;
            }

            auto jsonResult = res.json();
            if (!jsonResult) {
                s_userBadgesCache[accountID] = {};
                for (auto const& cb : callbacks) cb();
                return;
            }

            auto json = jsonResult.unwrap();
            std::vector<std::string> userBadges;

            if (json.isObject() && json.contains("badges") && json["badges"].isArray()) {
                for (auto const &bVal : json["badges"]) {
                    if (auto idResult = bVal.asString()) {
                        userBadges.push_back(idResult.unwrap());
                    }
                }
            }

            s_userBadgesCache[accountID] = userBadges;
            for (auto const& cb : callbacks) cb();
        }
    );
}

void handleBadgeCheck(const Badge &badge, const std::string &badgeID, const std::string &spriteName) {
    if (!badge.user)
        return;

    int accountID = badge.user->m_accountID;

    if (s_userBadgesCache.find(accountID) != s_userBadgesCache.end()) {
        auto &badges = s_userBadgesCache[accountID];
        if (std::find(badges.begin(), badges.end(), badgeID) != badges.end()) {
            showBadge(badge, CCSprite::create(spriteName.c_str()));
        }
        return;
    }

    fetchBadgesForUser(accountID, [badge, badgeID, spriteName]() {
        CCNode* targetNode = badge.target.data();
        if (!targetNode) return;

        auto& badges = s_userBadgesCache[badge.user->m_accountID];
        if (std::find(badges.begin(), badges.end(), badgeID) != badges.end()) {
            showBadge(badge, CCSprite::create(spriteName.c_str()));
        }}
    );
}

class $modify(MyProfilePage, ProfilePage) {
    struct Fields {
        TaskHolder<web::WebResponse> profileThemeTask;
    };

    bool init(int accountID, bool something) {
        if (!ProfilePage::init(accountID, something)) {
            return false;
        }

        fetchAndApplyProfileTheme(accountID);
        return true;
    }

    #ifndef GEODE_IS_IOS
        void onUpdate(CCObject* sender) {
            if (m_score) {
            s_userBadgesCache.erase(m_score->m_accountID);
            s_pendingCallbacks.erase(m_score->m_accountID);
            s_userThemeCache.erase(m_score->m_accountID);

            int accId = m_score->m_accountID;
            fetchBadgesForUser(accId, [this]() {});
            fetchAndApplyProfileTheme(accId);
            }
            
            ProfilePage::onUpdate(sender);
        }
    #else
        void loadPageFromUserInfo(GJUserScore* score) {
            if (m_score) {
            s_userBadgesCache.erase(m_score->m_accountID);
            s_pendingCallbacks.erase(m_score->m_accountID);
            s_userThemeCache.erase(m_score->m_accountID);

            int accId = m_score->m_accountID;
            fetchBadgesForUser(accId, [this]() {});
            fetchAndApplyProfileTheme(accId);
            }
            ProfilePage::loadPageFromUserInfo(score);
        }
    #endif

    void fetchAndApplyProfileTheme(int accountID) {
        if (s_userThemeCache.find(accountID) != s_userThemeCache.end()) {
            applyThemeToProfile(s_userThemeCache[accountID]);
            return;
        }

        std::string body = "accountID=" + std::to_string(accountID);
        auto url = "https://www.rustps.online/database/getGJProfileTheme22.php";

        auto req = web::WebRequest();
        req.bodyString(body);
        req.timeout(asp::Duration::fromSecs(15));
        rd_net::signRequest(req, url, body);

        m_fields->profileThemeTask.spawn(
            req.post(url),
            [this, accountID](web::WebResponse res) {
                std::string themeID = "default";
                if (res.ok()) {
                    std::string responseStr = res.string().unwrapOr("default");
                    while (!responseStr.empty() && (responseStr.back() == '\n' || responseStr.back() == '\r' || responseStr.back() == ' ')) {
                        responseStr.pop_back();
                    }
                    
                    if (!responseStr.empty()) {
                        themeID = responseStr;
                    }
                }

                s_userThemeCache[accountID] = themeID;
                applyThemeToProfile(themeID);
            }
        );
    }

    void applyThemeToProfile(std::string themeID) {
        auto profileOriginalCard = this->getChildByIndex(0);
        if (!profileOriginalCard)
            return;

        if (themeID.empty() || themeID == "default" || themeID == "-1")
            return;

        if (profileOriginalCard->getChildren()) {
            for (auto child : cocos::CCArrayExt<CCNode *>(profileOriginalCard->getChildren())) {
                if (auto gradient = dynamic_cast<CCLayerGradient *>(child)) {
                    gradient->setVisible(false);
                }
            }
        }

        auto customProfiles = profileOriginalCard->getChildByID("background");
        if (customProfiles) {
            std::string frameName = fmt::format("{}_card.png", themeID);
            std::string geodeFrameName = Mod::get()->expandSpriteName(frameName.c_str());

            auto newProfileBack = CCSprite::createWithSpriteFrameName(geodeFrameName.c_str());
            if (newProfileBack) {
                newProfileBack->setPosition(customProfiles->getPosition());
                newProfileBack->setScale(customProfiles->getScale() + 0.3f);
                newProfileBack->setZOrder(-6);
                profileOriginalCard->addChild(newProfileBack);
            }
        }

        auto applyButtonModifications = [themeID](CCNode *container, const std::string &menuName) {
            if (!container || !container->getChildren())
                return;

            for (auto child : cocos::CCArrayExt<CCNode *>(container->getChildren())) {
                if (auto button = dynamic_cast<CCMenuItemSpriteExtra *>(child)) {
                    if (menuName == "main" && (button->getID() == "copy-username-button" || button->getID() == "follow-button" || button->getID() == "info-button"))
                        continue;

                    std::string frameName = themeID + "_" + button->getID() + ".png";
                    std::string geodeFrameName = Mod::get()->expandSpriteName(frameName.c_str());

                    auto replacement = CCSprite::createWithSpriteFrameName(geodeFrameName.c_str());

                    if (replacement) {
                        if (button->getChildren()) {
                            for (auto buttonChild : cocos::CCArrayExt<CCNode *>(button->getChildren())) {
                                buttonChild->setVisible(false);
                            }
                        }

                        float targetSize = 42.0f;
                        button->setContentSize({targetSize, targetSize});

                        auto newSize = replacement->getContentSize();
                        float scaleX = targetSize / newSize.width;
                        float scaleY = targetSize / newSize.height;
                        float finalScale = std::min(scaleX, scaleY);

                        replacement->setScale(finalScale + 0.25f);
                        replacement->setPosition({targetSize / 2, targetSize / 2});
                        replacement->setVisible(true);

                        button->addChild(replacement);
                        button->setScale(1.0f);
                    }
                }
            }
        };

        applyButtonModifications(profileOriginalCard->getChildByID("bottom-menu"), "bottom");
        applyButtonModifications(profileOriginalCard->getChildByID("main-menu"), "main");
        applyButtonModifications(profileOriginalCard->getChildByID("left-menu"), "left");
    }
};

$execute {
    registerBadge(
        "example_badge"_spr, "Название бейджа", "Описание бейджа будет отображаться здесь.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "example_badge", "example_badge.png"_spr); });

    registerBadge(
        "coowner"_spr, "Со-владелец", "Этот бейдж выдаётся со-владельцу RusDash. На данный момент, со-владельцем RusDash является CMDxsus. Со-владельца сервера может выбрать только владелец.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "coowner", "coowner_badge.png"_spr); });

    registerBadge(
        "owner"_spr, "Владелец", "Этот бейдж выдаётся владельцу RusDash. На данный момент, владельцем RusDash является Tabs.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "owner", "owner_badge.png"_spr); });

    registerBadge(
        "creator"_spr, "Креатор", "Бейдж для активных креаторов. Вы можете получить его, если количество креатор поинтов на вашем аккаунте более или равно 50.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "creator", "creator01_badge.png"_spr); });

    registerBadge(
        "creativness"_spr, "Креативность", "Бейдж для очень активных креаторов. Вы можете получить его, если количество креатор поинтов на вашем аккаунте более или равно 100.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "creativness", "creator02_badge.png"_spr); });

    registerBadge(
        "inviter"_spr, "Инвайтер", "Бейдж для тех, кто приглашает других активных игроков в RusDash! Вы можете получить его, если опубликуете популярное видео о RusDash или пригласите более 30 игроков в любую социальную сеть RusDash!",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "inviter", "inviter_badge.png"_spr); });

    registerBadge(
        "neko"_spr, "Neko Badge", "That badge is from secrets one! Find way to get it by yourself. 0-0",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "neko", "neko_badge.png"_spr); });

    registerBadge(
        "telegram"_spr, "Телеграм", "Этот бейдж выдаётся тем, кто является активным админом и остаётся на своём посту более 1 месяца. Список админов постоянно меняется, поэтому этот бейдж может быть выдан только тем, кто является админом на данный момент, а может быть изъят у того, кто перестал им быть.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "telegram", "telegram01_badge.png"_spr); });

    registerBadge(
        "trash"_spr, "Мусорка", "Этот бейдж выдаётся по-приколу, по решению Tabs. Он не имеет никакого значения и не даёт никаких преимуществ.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "trash", "trash_badge.png"_spr); });

    registerBadge(
        "hunting"_spr, "Охотник", "Бейдж для тех, кто стремится получить максимум.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "hunting", "neko05_badge.png"_spr); });

    registerBadge(
        "luck"_spr, "Удача", "С этим значком вам определённо сопутствует удача, но вот с его получением, боюсь, вам не повезло. Вы могли уже прочитать это или прочтёте где-то ещё.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "luck", "neko04_badge.png"_spr); });

    registerBadge(
        "aluck"_spr, "Везение?", "С этим значком вам определённо повезло, а вот с его получением — увы, не очень. Возможно, вы уже читали об этом или ещё где-нибудь прочтёте.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "aluck", "neko03_badge.png"_spr); });

    registerBadge(
        "tiger"_spr, "Тигр", "Это действительно тигр? Не, просто бейдж.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "tiger", "neko02_badge.png"_spr); });

    registerBadge(
        "top01"_spr, "Топ Гриндер", "Бейдж для лучшего гриндера звёзд в RusDash. Вы можете получить его, если количество звёзд на вашем аккаунте более или равно 1000.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "top01", "top01_badge.png"_spr); });

    registerBadge(
        "YT01"_spr, "Ютубер", "Бейдж для ютубера в RusDash. Необходимо иметь более 500 подписчиков на YouTube и пригласить более 30 игроков через ваши видео!",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "YT01", "YT01_badge.png"_spr); });

    registerBadge(
        "creator03"_spr, "Алмазный Креатор", "Этот бейдж выдаётся одним из самых активных креаторов на RusDash. Необходимо получить более 150 очков создателя, чтобы завладеть им.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "creator03", "creator03_badge.png"_spr); });

    registerBadge(
        "creator04"_spr, "Рубиновый Креатор", "Бейдж для божественно сильного создателя! Необходимо иметь более 200 очков создателя, чтобы завладеть им. Этот бейдж сопровождается уникальным оформлением для вашего профиля, которое вы можете выбрать в настройках мода.",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "creator04", "creator04_badge.png"_spr); });

    registerBadge(
        "tt01"_spr, "ТикТокер", "Бейдж для тиктокера в RusDash. Необходимо иметь более 1000 подписчиков на TikTok и пригласить более 50 игроков через ваши видео!",
        [](const Badge &badge)
        { handleBadgeCheck(badge, "tt01", "tt01_badge.png"_spr); });
}