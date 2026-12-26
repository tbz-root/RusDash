using namespace geode::prelude;

/* #ifdef GEODE_IS_WINDOWS
#include <Windows.h>

static WNDPROC originalWndProc = nullptr;

static LRESULT CALLBACK customWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_CLOSE)
        return 0;

    return CallWindowProcW(originalWndProc, hwnd, msg, wParam, lParam);
}

static void blockExit() {
    if (originalWndProc) return;

    HDC hdc = wglGetCurrentDC();
    if (!hdc) return;

    HWND hwnd = WindowFromDC(hdc);
    if (!hwnd) return;

    SetLastError(0);

    auto previous = SetWindowLongPtrW(
        hwnd,
        GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(customWndProc)
    );

    if (previous || GetLastError() == 0) originalWndProc = reinterpret_cast<WNDPROC>(previous);
}
#endif

#include <Geode/utils/random.hpp>
#include <Geode/modify/LevelAreaInnerLayer.hpp>
class $modify(LevelAreaInnerLayer) {
    struct Fields {
        int clickCount = 0;
    };

    void onNextFloor(CCObject* sender) {
        m_fields.self()->clickCount++;

        if (m_fields.self()->clickCount == 10) {
            auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(this->getChildByID("main-node")->getChildByID("main-menu")->getChildByID("second-floor-button"));

            button->setEnabled(false);

            FMODAudioEngine::get()->playEffect("unlockPath.ogg");

            auto originalPos = button->getPosition();
            auto actions = CCArray::create();

            for (int i = 0; i < 24; i++) {
                float x = random::generate<float>(-4.f, 4.f);
                float y = random::generate<float>(-4.f, 4.f);

                actions->addObject(CCPlace::create({originalPos.x + x, originalPos.y + y}));
                actions->addObject(CCDelayTime::create(0.05f));
                actions->addObject(CCPlace::create(originalPos));
                actions->addObject(CCDelayTime::create(0.05f));
            }

            button->runAction(CCSequence::create(CCSequence::create(actions), CallFuncExt::create([button, originalPos]() {
                    button->setPosition(originalPos);
                    button->setEnabled(true);
                    
                    auto sprite = typeinfo_cast<CCSprite*>(button->getChildren()->objectAtIndex(0));
                    sprite->setDisplayFrame(CCSpriteFrameCache::get()->spriteFrameByName("towerUnlockedArrow_001.png"_spr));

                    auto flash = CCSprite::createWithSpriteFrame(sprite->displayFrame());
                    flash->setPosition(sprite->getPosition());
                    flash->setColor({255, 255, 255});
                    flash->setOpacity(255);
                    flash->setBlendFunc({GL_ONE, GL_ONE});

                    sprite->addChild(flash);

                    flash->runAction(CCSequence::create(CCFadeOut::create(1.f), CCRemoveSelf::create(), nullptr));
                }), nullptr
            ));
        } else if (m_fields.self()->clickCount >= 11) {
            auto backMenu = this->getChildByID("back-menu");
            auto button = this->getChildByID("main-node")->getChildByID("main-menu")->getChildByID("second-floor-button");

            this->setKeyboardEnabled(false);

            for (CCMenuItemSpriteExtra* button : backMenu->getChildrenExt<CCMenuItemSpriteExtra*>()) {
                button->setEnabled(false);
                button->runAction(CCEaseSineInOut::create(CCFadeOut::create(0.5f)));
            }

            button->runAction(CCEaseSineInOut::create(CCFadeOut::create(0.5f)));

            this->getChildByID("main-node")->runAction(CCEaseSineInOut::create(CCMoveTo::create(0.5f, ccp(
                            this->getChildByID("main-node")->getPositionX(),
                            this->getChildByID("main-node")->getPositionY() - CCDirector::sharedDirector()->getWinSize().height
                        )
                    )
                )
            );

            this->runAction(CCSequence::create(CCDelayTime::create(0.5f), CallFuncExt::create([backMenu, button]() {
                    backMenu->setVisible(false);

                    for (CCNode* node : backMenu->getChildrenExt()) {
                        node->setVisible(false);
                    }

                    button->setVisible(false);
                }), nullptr
            ));

            #ifdef GEODE_IS_WINDOWS
            blockExit();
            #endif
        } else {
            LevelAreaInnerLayer::onNextFloor(sender);
        }
    }
}; */