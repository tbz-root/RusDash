using namespace geode::prelude;

#include "ToolsBaseLayer.hpp"
#include "../../nodes/DefaultButtonSprite.hpp"
bool ToolsBaseLayer::init() {
    if (!CCLayer::init()) return false;

    this->setKeypadEnabled(true);

    auto background = createLayerBG();
    background->setColor({80, 80, 80});
    background->setZOrder(-2);
    background->setID("background");
    this->addChild(background);

    m_exitButton = Button::createWithSpriteFrameName(
        "GJ_arrow_02_001.png",
        [this](auto) {}
    );

    auto exitMenu = CCMenu::create();
    exitMenu->setLayout(ColumnLayout::create()->setAxisAlignment(AxisAlignment::End));
    exitMenu->setPosition({25.f, CCDirector::sharedDirector()->getWinSize().height - 65.5f});
    exitMenu->setContentSize({m_exitButton->getContentSize().height, 125.f});
    exitMenu->setID("exit-menu");
    this->addChild(exitMenu);

    exitMenu->addChild(m_exitButton);
    exitMenu->updateLayout();

   auto profileButton = Button::createWithSpriteFrameName(
        "GJ_profileButton_001.png",
        [this](auto) {}
    );

    auto profileMenu = CCMenu::create();
    profileMenu->setLayout(ColumnLayout::create()->setAxisAlignment(AxisAlignment::End));
    profileMenu->setPosition({CCDirector::sharedDirector()->getWinSize().width - 25.f, CCDirector::sharedDirector()->getWinSize().height - 65.5f});
    profileMenu->setContentSize({profileButton->getContentSize().height, 125.f});
    profileMenu->setID("profile-menu");
    this->addChild(profileMenu);

    profileMenu->addChild(profileButton);
    profileMenu->updateLayout();

    m_panel = CCLayerColor::create({20, 20, 20, 255});
    m_panel->setAnchorPoint({0.f, 0.f});
    m_panel->setContentSize({CCDirector::sharedDirector()->getWinSize().width, 47.f});
    m_panel->setPosition({0.f, CCDirector::sharedDirector()->getWinSize().height - m_panel->getContentSize().height});
    m_panel->setZOrder(-1);
    m_panel->setLayout(RowLayout::create()
                ->setAxisAlignment(AxisAlignment::End)
                ->setAutoScale(false)
                ->setCrossAxisOverflow(false));
    m_panel->setID("panel");
    this->addChild(m_panel);

    auto panelOverlay = NineSlice::create("square02b_001.png");
    panelOverlay->setContentSize({CCDirector::sharedDirector()->getWinSize().width / 1.5f, 40.f});
    panelOverlay->setPosition({m_panel->getContentSize().width / 2.f, m_panel->getPositionY() + m_panel->getContentSize().height / 2.f});
    panelOverlay->setColor({40, 40, 40});
    panelOverlay->setZOrder(0);
    panelOverlay->setID("panel-overlay");
    this->addChild(panelOverlay);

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

        this->addChild(snow, 999);
    }

    return true;
}

ToolsBaseLayer* ToolsBaseLayer::create() {
    auto ret = new ToolsBaseLayer();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}