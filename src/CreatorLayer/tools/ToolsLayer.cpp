using namespace geode::prelude;

#include "ToolsLayer.hpp"
#include "../../nodes/DefaultButtonSprite.hpp"
bool ToolsLayer::init() {
    if (!ToolsBaseLayer::init()) return false;

    m_exitButton->setActivateCallback([this](Button*) {
        this->onClose(nullptr);
    });

    auto menu = NineSlice::create("square02_001.png");
    menu->setContentSize({400.f, 200.f});
    menu->setPosition({CCDirector::sharedDirector()->getWinSize().width / 2.f, CCDirector::sharedDirector()->getWinSize().height / 2.f - m_panel->getContentSize().height / 2.f});
    menu->setLayout(RowLayout::create()
            ->setAxisAlignment(AxisAlignment::Start)
            ->setCrossAxisAlignment(AxisAlignment::Center)
            ->setCrossAxisLineAlignment(AxisAlignment::Center)
            ->setAutoScale(false)
            ->setCrossAxisOverflow(false)
            ->setGrowCrossAxis(true)
            ->setGap(5.f)
            ->setPadding(Padding::uniform(5.f)));
    menu->setOpacity(75);
    menu->setID("menu");
    this->addChild(menu);

    auto setupPressDarken = [](Button* btn) {
        auto bg = static_cast<DefaultButtonSprite*>(btn->getDisplayNode())->m_background;
        auto label = static_cast<DefaultButtonSprite*>(btn->getDisplayNode())->m_label;
        bg->setOpacity(75);
        btn->setAnimationType(Button::AnimationType::None);
        btn->setSelectCallback([label, bg](Button*) {
            label->setColor({180, 180, 180});
            bg->setOpacity(140);
        });
        btn->setUnselectCallback([label, bg](Button*) {
            label->setColor({255, 255, 255});
            bg->setOpacity(75);
        });
    };

    auto levelsButton = Button::createWithNode(
        DefaultButtonSprite::create("Уровни", "bigFont.fnt", menu->getContentSize().width / 2.f - 10.f, menu->getContentSize().width / 4.f - 10.f, "square02_001.png"),
        [](Button*) {}
    );
    setupPressDarken(levelsButton);
    menu->addChild(levelsButton);

    auto songsButton = Button::createWithNode(
        DefaultButtonSprite::create("Песни", "bigFont.fnt", menu->getContentSize().width / 2.f - 10.f, menu->getContentSize().width / 4.f - 10.f, "square02_001.png"),
        [](Button*) {}
    );
    setupPressDarken(songsButton);
    menu->addChild(songsButton);

    auto clansButton = Button::createWithNode(
        DefaultButtonSprite::create("Кланы", "bigFont.fnt", menu->getContentSize().width / 2.f - 10.f, menu->getContentSize().width / 4.f - 10.f, "square02_001.png"),
        [](Button*) {}
    );
    setupPressDarken(clansButton);
    menu->addChild(clansButton);

    auto addSongButton = Button::createWithNode(
        DefaultButtonSprite::create("Добавить песню", "bigFont.fnt", menu->getContentSize().width / 2.f - 10.f, menu->getContentSize().width / 4.f - 10.f, "square02_001.png"),
        [](Button*) {}
    );
    setupPressDarken(addSongButton);
    menu->addChild(addSongButton);
    menu->updateLayout();

    return true;
}

ToolsLayer* ToolsLayer::create() {
    auto ret = new ToolsLayer();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

CCScene* ToolsLayer::scene() {
    auto scene = CCScene::create();
    scene->addChild(ToolsLayer::create());

    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));

    return scene;
}

void ToolsLayer::onClose(CCObject* sender) {
    this->setKeypadEnabled(false);
    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, CreatorLayer::scene()));
}

void ToolsLayer::keyBackClicked() {
    this->onClose(nullptr);
}