using namespace geode::prelude;

#include <Geode/utils/web.hpp>
#include <Geode/modify/MenuLayer.hpp>
class $modify(SocialsMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        this->getChildByID("social-media-menu")->getChildByID("robtop-logo-button")->setVisible(false);
        this->getChildByID("social-media-menu")->getChildByID("facebook-button")->setVisible(false);
        this->getChildByID("social-media-menu")->getChildByID("twitter-button")->setVisible(false);
        this->getChildByID("social-media-menu")->getChildByID("twitch-button")->setVisible(false);
        this->getChildByID("social-media-menu")->getChildByID("discord-button")->setPosition(this->getChildByID("social-media-menu")->getChildByID("facebook-button")->getPosition());

        auto telegramSprite = CCSprite::createWithSpriteFrameName("gj_telegramIcon_001.png"_spr);
        telegramSprite->setScale(0.8f);

        auto telegramButton = CCMenuItemSpriteExtra::create(
            telegramSprite,
            this,
            menu_selector(SocialsMenuLayer::onTelegram)
        );

        telegramButton->setPosition(this->getChildByID("social-media-menu")->getChildByID("twitter-button")->getPosition());
        telegramButton->setID("telegram-button");

        this->getChildByID("social-media-menu")->addChild(telegramButton);

        auto rusDashSprite = CCSprite::createWithSpriteFrameName("textLogo.png"_spr);
        rusDashSprite->setScale(0.092f);

        auto rusDashButton = CCMenuItemSpriteExtra::create(
            rusDashSprite,
            this,
            menu_selector(SocialsMenuLayer::onRusDash)
        );

        rusDashButton->setPosition(this->getChildByID("social-media-menu")->getChildByID("robtop-logo-button")->getPosition());
        rusDashButton->setID("rusdash-button");

        this->getChildByID("social-media-menu")->addChild(rusDashButton);

        return true;
    }

    void onYouTube(CCObject* sender) {
        web::openLinkInBrowser("https://www.youtube.com/@tbzroot");
    }

    void onDiscord(CCObject* sender) {
        web::openLinkInBrowser("https://discord.com/invite/WyFPMG6x9a");
    }

    void onTelegram(CCObject* sender) {
        web::openLinkInBrowser("https://t.me/+AYThr6y_XFQ0OWIy");
    }

    void onRusDash(CCObject* sender) {
        Mod::get()->getSettingValue<bool>("enable-mirror") ? web::openLinkInBrowser("https://rustps.online/database/dashboard") : web::openLinkInBrowser("https://www.rustps.online/database/dashboard");
    }
};