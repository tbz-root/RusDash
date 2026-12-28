#pragma once

class DefaultButtonSprite : public cocos2d::CCNode {
protected:
    bool init(std::string const& text, std::string const& font, float width, float height, geode::NineSlice* background);

public:
    geode::Ref<geode::NineSlice> m_background;
    geode::Ref<geode::Label> m_label;

    static DefaultButtonSprite* create(
        std::string const& text,
        std::string const& font,
        float width,
        float height,
        std::string const& spriteName
    );

    static DefaultButtonSprite* createWithSpriteFrameName(
        std::string const& text,
        std::string const& font,
        float width,
        float height,
        std::string const& spriteName
    );
};