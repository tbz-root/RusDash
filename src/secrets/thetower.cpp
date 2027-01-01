using namespace geode::prelude;

#ifdef GEODE_IS_WINDOWS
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

namespace {
    void runTowerEasterEgg(LevelAreaInnerLayer* layer, int clickCount) {
        if (!layer) return;

        if (clickCount == 10) {
            auto mainNode = layer->getChildByID("main-node");
            auto mainMenu = mainNode ? mainNode->getChildByID("main-menu") : nullptr;
            auto button = mainMenu ? typeinfo_cast<CCMenuItemSpriteExtra*>(mainMenu->getChildByID("second-floor-button")) : nullptr;
            if (!button) return;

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
                    if (!sprite) return;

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
        } else if (clickCount >= 11) {
            auto backMenu = layer->getChildByID("back-menu");
            auto mainNode = layer->getChildByID("main-node");
            auto mainMenu = mainNode ? mainNode->getChildByID("main-menu") : nullptr;
            auto button = mainMenu ? mainMenu->getChildByID("second-floor-button") : nullptr;

            layer->setKeyboardEnabled(false);

            if (backMenu) {
                for (CCMenuItemSpriteExtra* btn : backMenu->getChildrenExt<CCMenuItemSpriteExtra*>()) {
                    btn->setEnabled(false);
                    btn->runAction(CCEaseSineInOut::create(CCFadeOut::create(0.5f)));
                }
            }

            if (button) {
                button->runAction(CCEaseSineInOut::create(CCFadeOut::create(0.5f)));
            }

            if (mainNode) {
                mainNode->runAction(CCEaseSineInOut::create(CCMoveTo::create(0.5f, ccp(
                            mainNode->getPositionX(),
                            mainNode->getPositionY() - CCDirector::sharedDirector()->getWinSize().height
                        )
                    )
                ));
            }

            layer->runAction(CCSequence::create(CCDelayTime::create(0.5f), CallFuncExt::create([backMenu, button]() {
                    if (backMenu) {
                        backMenu->setVisible(false);

                        for (CCNode* node : backMenu->getChildrenExt()) {
                            node->setVisible(false);
                        }
                    }

                    if (button) {
                        button->setVisible(false);
                    }
                }), nullptr
            ));

            #ifdef GEODE_IS_WINDOWS
            blockExit();
            #endif
        }
    }
}

#ifndef GEODE_IS_IOS
#include <Geode/modify/LevelAreaInnerLayer.hpp>
class $modify(LevelAreaInnerLayer) {
    struct Fields {
        int clickCount = 0;
    };

    void onNextFloor(CCObject* sender) {
        auto& count = m_fields.self()->clickCount;
        count++;

        if (count == 10 || count >= 11) {
            runTowerEasterEgg(this, count);
        } else {
            LevelAreaInnerLayer::onNextFloor(sender);
        }
    }
};
#endif
