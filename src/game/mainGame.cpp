#include <Geode/modify/GJGameLoadingLayer.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
class $modify(GJGameLoadingLayer) {
    class hop : public cocos2d::CCLayer {
    public:
        CREATE_FUNC(hop);
        void sch(float) {
            geode::Ref layer = getParent()->getChildByType<EditLevelLayer*>(0);
            if (!layer) return;
            layer->getSkewX() ? layer->onEdit(this) : layer->onPlay(this);
        }

		void onEnterTransitionDidFinish() override {
            cocos2d::CCLayer::onEnterTransitionDidFinish();
            scheduleOnce(schedule_selector(hop::sch), 0.1f);
        };
    };
    
    static GJGameLoadingLayer* transitionToLoadingLayer(GJGameLevel* level, bool editor) {
        if (LevelEditorLayer::get() != nullptr) {
            return GJGameLoadingLayer::transitionToLoadingLayer(level, editor);
        }

        geode::Ref layer = EditLevelLayer::create(level);

        geode::cocos::switchToScene(layer, true);

        layer->setScale(0.f);
        layer->setSkewX(editor);
        layer->setKeypadEnabled(false);
        if (auto parent = layer->getParent()) {
            parent->addChild(hop::create());
        }

        return nullptr;
    }
};