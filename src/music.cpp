using namespace geode::prelude;

#include <Geode/modify/FMODAudioEngine.hpp>
class $modify(FMODAudioEngine) {
    void playMusic(std::string filename, bool shouldLoop, float fadeInTime, int channel) {
        if (filename == "menuLoop.mp3") {
            filename = "musics/default.mp3"_spr;
        }

        FMODAudioEngine::playMusic(filename, shouldLoop, fadeInTime, channel);
    }
};

/* #include "nodes/DefaultButtonSprite.hpp"
#include "hpp/MenuSongSettingsLayer.hpp"
#include <Geode/modify/OptionsLayer.hpp>
class $modify(MyOptionsLayer, OptionsLayer) {
    virtual void customSetup() override {
        OptionsLayer::customSetup();

        m_mainLayer->getChildByID("options-menu")->getChildByID("parental-button")->setVisible(false);
        m_mainLayer->getChildByID("options-menu")->getChildByID("help-button")->setZOrder(1);

        auto menuSongButton = CCMenuItemSpriteExtra::create(
            DefaultButtonSprite::create("Menu Song", "goldFont.fnt", 94.f, 28.f, "GJ_button_01.png"),
            this,
            menu_selector(MyOptionsLayer::onMenuSongButton)
        );

        m_mainLayer->getChildByID("options-menu")->addChild(menuSongButton);
        m_mainLayer->getChildByID("options-menu")->updateLayout();
    }

    void onMenuSongButton(CCObject* sender) {
        MenuSongSettingsLayer::create()->show();
    }
}; */