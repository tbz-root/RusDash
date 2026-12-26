using namespace geode::prelude;

#include "ToolsLayer.hpp"
#include <Geode/modify/CreatorLayer.hpp>
class $modify(MyCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto globedSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        globedSprite->setScale(0.8f);
        
        auto globedButton = CCMenuItemSpriteExtra::create(
            globedSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );

        globedButton->setID("globed-button");
        globedButton->setZOrder(16);

        this->getChildByID("creator-buttons-menu")->addChild(globedButton);

        auto toolsSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        toolsSprite->setScale(0.8f);
        
        auto toolsButton = CCMenuItemSpriteExtra::create(
            toolsSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );

        toolsButton->setID("tools-button");
        toolsButton->setZOrder(10);

        this->getChildByID("creator-buttons-menu")->addChild(toolsButton);

        auto demonListSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        demonListSprite->setScale(0.8f);
        
        auto demonListButton = CCMenuItemSpriteExtra::create(
            demonListSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );

        demonListButton->setID("demonlist-button");
        demonListButton->setZOrder(4);

        this->getChildByID("creator-buttons-menu")->addChild(demonListButton);

        this->getChildByID("creator-buttons-menu")->setContentSize({this->getChildByID("creator-buttons-menu")->getContentWidth() + toolsButton->getContentWidth(), this->getChildByID("creator-buttons-menu")->getContentHeight()});

        std::vector<int> reserved;
        for (auto child : CCArrayExt<CCNode*>(this->getChildByID("creator-buttons-menu")->getChildren())) if (child->getZOrder() > 0) reserved.push_back(child->getZOrder());

        std::sort(reserved.begin(), reserved.end());

        int z = 0;
        for (auto child : CCArrayExt<CCNode*>(this->getChildByID("creator-buttons-menu")->getChildren())) {
            if (child->getZOrder() == 0) {
                while (std::find(reserved.begin(), reserved.end(), z) != reserved.end())
                    z++;
                child->setZOrder(z++);
            }
        }

        this->getChildByID("creator-buttons-menu")->updateLayout();

        return true;
    }

    void onTools(CCObject* sender) {
        ToolsLayer::scene();
    }
};