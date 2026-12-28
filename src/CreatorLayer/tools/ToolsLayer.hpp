#pragma once

#include <Geode/Geode.hpp>

class ToolsLayer : public cocos2d::CCLayer {
protected:
    bool init() override;

public:
    ~ToolsLayer() override;

    static ToolsLayer* create();
    static cocos2d::CCScene* scene();

    void onClose(CCObject* sender);
    void keyBackClicked() override;
    void onExit() override;
};