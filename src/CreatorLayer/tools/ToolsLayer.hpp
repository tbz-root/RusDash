#pragma once

class ToolsLayer : public CCLayer {
protected:
    bool init() override;

public:
    static ToolsLayer* create();
    static cocos2d::CCScene* scene();

    void onClose(CCObject* sender);
    void keyBackClicked() override;
};