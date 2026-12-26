#pragma once

class DLLayer : public LevelBrowserLayer {
protected:
    bool init(GJSearchObject* search);

public:
    static DLLayer* create();
    static cocos2d::CCScene* scene();

    void onClose(CCObject* sender);
    void keyBackClicked() override;
};