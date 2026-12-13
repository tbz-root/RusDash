#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(SocialsMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto socialMenu = this->getChildByID("social-media-menu");
        if (!socialMenu) return true;

        auto robtopBtn = socialMenu->getChildByID("robtop-logo-button");
        auto fbBtn = socialMenu->getChildByID("facebook-button");
        auto twitterBtn = socialMenu->getChildByID("twitter-button");
        auto twitchBtn = socialMenu->getChildByID("twitch-button");
        auto discordBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(socialMenu->getChildByID("discord-button"));
        auto youtubeBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(socialMenu->getChildByID("youtube-button"));

        if (robtopBtn) robtopBtn->setVisible(false);
        if (fbBtn) fbBtn->setVisible(false);
        if (twitterBtn) twitterBtn->setVisible(false);
        if (twitchBtn) twitchBtn->setVisible(false);

        if (discordBtn) {
            if (fbBtn) discordBtn->setPosition(fbBtn->getPosition());
            discordBtn->setTarget(this, menu_selector(SocialsMenuLayer::onCustomDiscord));
        }

        if (youtubeBtn) {
            youtubeBtn->setTarget(this, menu_selector(SocialsMenuLayer::onCustomYouTube));
        }

        auto telegramSprite = CCSprite::createWithSpriteFrameName("gj_telegramIcon_001.png"_spr);
        if (telegramSprite) {
            telegramSprite->setScale(0.8f);
            auto telegramButton = CCMenuItemSpriteExtra::create(
                telegramSprite,
                this,
                menu_selector(SocialsMenuLayer::onTelegram)
            );
            if (twitterBtn) telegramButton->setPosition(twitterBtn->getPosition());
            telegramButton->setID("telegram-button");
            socialMenu->addChild(telegramButton);
        }

        auto rusDashSprite = CCSprite::createWithSpriteFrameName("textLogo.png"_spr);
        if (rusDashSprite) {
            rusDashSprite->setScale(0.092f);
            auto rusDashButton = CCMenuItemSpriteExtra::create(
                rusDashSprite,
                this,
                menu_selector(SocialsMenuLayer::onRusDash)
            );
            if (robtopBtn) rusDashButton->setPosition(robtopBtn->getPosition());
            rusDashButton->setID("rusdash-button");
            socialMenu->addChild(rusDashButton);
        }

        return true;
    }

    void onCustomYouTube(CCObject* sender) {
        createQuickPopup(
            "YouTube",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Вы уверены что хотите открыть YouTube?" : "You are sure you want to open YouTube?",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Отменить" : "Cancel",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Открыть" : "Open",
            [](auto, bool confirmed) {
                if (confirmed) {
                    web::openLinkInBrowser("https://www.youtube.com/@tbzroot");
                }
            }
        );
    }

    void onCustomDiscord(CCObject* sender) {
        createQuickPopup(
            "Discord",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Вы уверены что хотите открыть Discord?" : "You are sure you want to open Discord?",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Отменить" : "Cancel",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Открыть" : "Open",
            [](auto, bool confirmed) {
                if (confirmed) {
                    web::openLinkInBrowser("https://discord.com/invite/WyFPMG6x9a");
                }
            }
        );
    }

    void onTelegram(CCObject* sender) {
        createQuickPopup(
            "Telegram",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Вы уверены что хотите открыть Telegram?" : "You are sure you want to open Telegram?",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Отменить" : "Cancel",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Открыть" : "Open",
            [](auto, bool confirmed) {
                if (confirmed) {
                    web::openLinkInBrowser("https://t.me/+AYThr6y_XFQ0OWIy");
                }
            }
        );
    }

    void onRusDash(CCObject* sender) {
        createQuickPopup(
            "Dashboard",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Вы уверены что хотите открыть Dashboard?" : "You are sure you want to open Dashboard?",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Отменить" : "Cancel",
            Mod::get()->getSettingValue<std::string>("language") == "Русский" ? "Открыть" : "Open",
            [](auto, bool confirmed) {
                if (confirmed) {
                    if (Mod::get()->getSettingValue<bool>("enable-mirror")) {
                        web::openLinkInBrowser("https://rustps.online/database/dashboard");
                    } else {
                        web::openLinkInBrowser("https://www.rustps.online/database/dashboard");
                    }
                }
            }
        );
    }
};
