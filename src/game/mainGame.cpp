#include <Geode/modify/GJGameLoadingLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/EditLevelLayer.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/cocos/CCDirector.h>
class $modify(GJGameLoadingLayer) {
    struct hop : public cocos2d::CCLayer {
        CREATE_FUNC(hop);

        bool m_editor = false;
        GJGameLevel* m_level = nullptr;
        float m_elapsed = 0.f;
        bool m_done = false;

        void update(float dt) override {
            if (m_done) return;
            m_elapsed += dt;

            tryTrigger();

            if (m_elapsed >= 10.f) {
                m_done = true;
                forceExit();
            }
        }

        void tryTrigger() {
            if (m_done) return;

            auto* scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return;

            auto* layer = scene->getChildByType<EditLevelLayer*>(0);

            if (!layer) return;

            m_done = true;
            unscheduleAllSelectors();

            if (m_editor) layer->onEdit(this);
            else layer->onPlay(this);

            this->removeFromParentAndCleanup(true);
        }

        void forceExit() {
            auto* scene = cocos2d::CCDirector::get()->getRunningScene();
            if (scene && scene->getChildByType<EditLevelLayer*>(0)) {
                this->removeFromParentAndCleanup(true);
                return;
            }

            if (auto* editor = LevelEditorLayer::get()) {
                if (m_level) {
                    auto* ell = EditLevelLayer::create(m_level);
                    if (ell) geode::cocos::switchToScene(ell, true);
                } else editor->onExit();
            }

            this->removeFromParentAndCleanup(true);
        }

        void onEnterTransitionDidFinish() override {
            CCLayer::onEnterTransitionDidFinish();
            this->scheduleUpdate();
            this->scheduleOnce(schedule_selector(hop::tryTriggerOnce), 0.15f);
        }

        void tryTriggerOnce(float) {
            tryTrigger();
        }
    };

    static GJGameLoadingLayer* transitionToLoadingLayer(GJGameLevel* level, bool editor) {
        if (LevelEditorLayer::get()) return GJGameLoadingLayer::transitionToLoadingLayer(level, editor);

        auto* layer = EditLevelLayer::create(level);
        if (!layer) return GJGameLoadingLayer::transitionToLoadingLayer(level, editor);

        geode::cocos::switchToScene(layer, true);

        layer->setScale(0.f);
        layer->setSkewX(editor ? 1.f : 0.f);
        layer->setKeypadEnabled(false);

        auto* h = hop::create();
        h->m_editor = editor;
        h->m_level = level;

        if (auto parent = layer->getParent()) parent->addChild(h);
        else layer->addChild(h);

        return nullptr;
    }
};