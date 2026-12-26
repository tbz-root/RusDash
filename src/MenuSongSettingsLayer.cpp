using namespace geode::prelude;

#include "hpp/MenuSongSettingsLayer.hpp"
bool MenuSongSettingsLayer::init() {
    if (!Popup::init(360.f, 260.f, "GJ_square06.png"))
        return false;

    this->setTitle("Menu Song");
    m_title->setFont("bigFont.fnt");
    m_bgSprite->setID("background");
    m_bgSprite->setColor({80, 87, 105});

    m_bgOutlineSprite = NineSlice::create("GJ_square07.png");
    m_bgOutlineSprite->setContentSize(m_bgSprite->getContentSize());
    m_bgOutlineSprite->setPosition(m_bgSprite->getPosition());
    m_bgOutlineSprite->setID("background-outline");

    m_mainLayer->addChild(m_bgOutlineSprite);

    auto scrollBG = NineSlice::create("square02_001.png");
    scrollBG->setContentSize(m_bgSprite->getContentSize() / 1.5f);
    scrollBG->setPosition({m_bgSprite->getPositionX(), m_bgSprite->getPositionY()});
    scrollBG->setOpacity(127);
    scrollBG->setID("scroll-bg");

    m_mainLayer->addChild(scrollBG);

    auto scroll = ScrollLayer::create(CCSize(m_bgSprite->getContentSize() / 1.5f), true, true);
    scroll->setPosition({m_bgSprite->getPositionX(), m_bgSprite->getPositionY()});
    scroll->setID("scroll");

    m_mainLayer->addChild(scroll);

    scroll->m_contentLayer->setLayout(ScrollLayer::createDefaultListLayout());
    scroll->m_contentLayer->addChild(CCLabelBMFont::create("test", "bigFont.fnt"));
    scroll->m_contentLayer->updateLayout();

    return true;
}

void MenuSongSettingsLayer::onClose(CCObject* sender) {
    Popup::onClose(sender);
}

MenuSongSettingsLayer* MenuSongSettingsLayer::create() {
    auto ret = new MenuSongSettingsLayer();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}