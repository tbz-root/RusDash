using namespace geode::prelude;

#if !defined(GEODE_IS_IOS)
#include <Geode/modify/VideoOptionsLayer.hpp>
class $modify(VideoOptionsLayer) {
    bool init() {
        if (!VideoOptionsLayer::init())
            return false;

        if (m_textureQuality == 1) {
            this->updateTextureQuality(2);
        }

        return true;
    }

    void updateTextureQuality(int quality) {
        if (quality == 1) {
            quality = 2;
        }

        VideoOptionsLayer::updateTextureQuality(quality);
    }

    void onTextureQualityPrev(CCObject* sender) {
        if (m_textureQuality == 2) {
            this->updateTextureQuality(0);
            return;
        }

        VideoOptionsLayer::onTextureQualityPrev(sender);

        if (m_textureQuality == 1) {
            this->updateTextureQuality(0);
        }
    }

    void onTextureQualityNext(CCObject* sender) {
        VideoOptionsLayer::onTextureQualityNext(sender);

        if (m_textureQuality == 1) {
            this->updateTextureQuality(2);
        }
    }
};

#include <Geode/modify/GameManager.hpp>
class $modify(GameManager) {
    void dataLoaded(DS_Dictionary* dict) {
        GameManager::dataLoaded(dict);

        if (m_texQuality == 1) {
            m_texQuality = 2;
        }
    }
};
#endif
