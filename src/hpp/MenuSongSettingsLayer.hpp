#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
class MenuSongSettingsLayer : public geode::Popup {
protected:
    cocos2d::CCMenu* m_buttonsMenu = nullptr;
    geode::NineSlice* m_bgOutlineSprite = nullptr;

    bool init() override;
    void onClose(cocos2d::CCObject* sender) override;

public:
    static MenuSongSettingsLayer* create();
};