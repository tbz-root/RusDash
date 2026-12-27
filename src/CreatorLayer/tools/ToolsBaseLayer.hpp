#pragma once

class ToolsBaseLayer : public CCLayer {
protected:
    bool init() override;

public:
    static ToolsBaseLayer* create();

    CCLayerColor* m_panel = nullptr;
};