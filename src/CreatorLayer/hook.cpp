using namespace geode::prelude;

#include "tools/ToolsLayer.hpp"
#include "dllist/DLLayer.hpp"
#include "../hpp/rd_net.hpp"
#include <Geode/modify/CreatorLayer.hpp>

void checkAndOpenGlobed(bool openAfterCheck);

class $modify(MyCreatorLayer, CreatorLayer) {
    bool init() {
        if (!CreatorLayer::init()) return false;

        auto* menu = this->getChildByID("creator-buttons-menu");
        if (!menu) return true;

        if (auto* vsBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(
            menu->getChildByID("versus-button")
        )) {
            int oldZ = vsBtn->getZOrder();
            vsBtn->removeFromParent();

            auto* vsSpr = CCSprite::createWithSpriteFrameName("GJ_versusBtn_001.png");
            vsSpr->setScale(0.75f);

            auto* newVsBtn = CCMenuItemExt::createSpriteExtra(vsSpr, [](CCMenuItem*) {
                checkAndOpenGlobed(true);
            });
            newVsBtn->setID("versus-button");
            newVsBtn->setZOrder(oldZ);
            menu->addChild(newVsBtn);
        }

        auto* toolsSprite = CCSprite::createWithSpriteFrameName("RD_toolsBtn_001.png"_spr);
        toolsSprite->setScale(0.75f);

        auto* toolsButton = CCMenuItemSpriteExtra::create(
            toolsSprite,
            this,
            menu_selector(MyCreatorLayer::onTools)
        );
        toolsButton->setID("tools-button");
        toolsButton->setZOrder(10);
        menu->addChild(toolsButton);

        auto* demonListSprite = CCSprite::createWithSpriteFrameName("RD_demonBtn_001.png"_spr);
        demonListSprite->setScale(0.75f);

        auto* demonListButton = CCMenuItemSpriteExtra::create(
            demonListSprite,
            this,
            menu_selector(MyCreatorLayer::onList)
        );
        demonListButton->setID("demonlist-button");
        demonListButton->setZOrder(4);
        menu->addChild(demonListButton);

        menu->setContentSize({
            menu->getContentWidth() + toolsButton->getContentWidth(),
            menu->getContentHeight()
        });

        std::vector<int> reserved;
        for (auto* child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (child->getZOrder() > 0) {
                reserved.push_back(child->getZOrder());
            }
        }
        std::sort(reserved.begin(), reserved.end());

        int z = 0;
        for (auto* child : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (child->getZOrder() == 0) {
                while (std::find(reserved.begin(), reserved.end(), z) != reserved.end()) {
                    ++z;
                }
                child->setZOrder(z++);
            }
        }

        menu->updateLayout();
        menu->setScale(0.95f);
        return true;
    }

    void onTools(CCObject* sender) {
        ToolsLayer::scene();
    }

    void onList(CCObject* sender) {
        DLLayer::scene();
    }
};