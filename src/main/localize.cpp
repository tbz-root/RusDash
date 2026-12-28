using namespace geode::prelude;

#include <Geode/Geode.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCLabelTTF.hpp>
#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/CCMenuItemSpriteExtra.hpp>
#include <Geode/modify/CCSpriteFrameCache.hpp>
#include <Geode/modify/TextArea.hpp>
#if !defined(GEODE_IS_IOS)
#include <Geode/modify/MultilineBitmapFont.hpp>
#endif
#include <Geode/modify/CCTextInputNode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <matjson.hpp>
#include <asp/fs.hpp>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <string_view>
#include <optional>
#include <vector>
#include <filesystem>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>

#if !defined(_MSC_VER)
#include <cxxabi.h>
#endif

struct LocKeyEntry
{
    std::string id;
    std::string originalText;
    std::vector<std::string> nodeIds; // empty = no filter; match if node id is any of these
    std::optional<std::string> parentId;
    std::vector<std::string> layers; // empty = no filter; match if under any of these
    std::optional<float> maxWidth;
    float minScale = 0.25f;
    bool contains = false;
    bool caseSensitive = true;
    bool hasPlaceholders = false;
};

struct LocTranslation
{
    std::string text;
    float offsetX = 0.f;
    float offsetY = 0.f;
    float scaleMult = 1.f;
    bool hasOffset = false;
    bool hasScale = false;
    std::optional<float> maxWidth;
    float minScale = 0.25f;
};

struct LocMatchResult
{
    std::string text;
    float offsetX = 0.f;
    float offsetY = 0.f;
    float scaleMult = 1.f;
    bool hasOffset = false;
    bool hasScale = false;
    std::optional<float> maxWidth;
    float minScale = 0.25f;
};

struct LocNodeState
{
    std::string appliedText;
    std::string rawText;
    bool transformApplied = false;
    bool placeholderStyled = false; // true after we applied placeholder color once for this node
};

struct LocColorSpan
{
    size_t start;
    size_t end;
    ccColor3B color;
};

static bool g_locEnabled = false;
static bool g_locTexturesEnabled = false;
static bool g_locInHook = false;
static bool g_locInFrameHook = false;
static std::vector<LocKeyEntry> g_locKeys;
static std::unordered_map<std::string, LocTranslation> g_locTranslations;
static std::unordered_map<std::string, std::vector<size_t>> g_locExactIndex;
static std::unordered_map<void *, LocNodeState> g_locNodeStates;

// --- Global standalone sprite & frame replacement across ALL layers ---

static std::unordered_map<std::string, std::string> g_locButtonFiles;
static std::unordered_map<std::string, std::string> g_locButtonStemFiles;
static std::unordered_map<std::string, Ref<CCSpriteFrame>> g_locFrameCache;
static std::unordered_map<std::string, CCSize> g_locOrigFrameSizes;
static std::unordered_map<void *, CCPoint> g_locSpriteScaleMults;
static std::unordered_map<void *, CCSize> g_locSpriteOrigSizes;
static std::unordered_set<void *> g_locButtonSwappedSprites;
static std::unordered_map<void *, CCSize> g_locMenuItemTargetSizes;

static bool locShouldReplaceTextures()
{
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
    return false;
#else
    auto *director = CCDirector::get();
    return director && director->getLoadedTextureQuality() == TextureQuality::kTextureQualityHigh;
#endif
}

static std::string locLowerCopy(std::string s)
{
    for (char &c : s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

static std::string locStripExt(std::string name)
{
    auto dot = name.find_last_of('.');
    if (dot != std::string::npos)
    {
        name.erase(dot);
    }
    return name;
}

static std::string locNormalizeSpriteStem(std::string name)
{
    name = locStripExt(locLowerCopy(std::move(name)));
    for (char const *suffix : {"-uhd", "-hd", "_uhd", "_hd", "-sheet", "_sheet", "_001", "_002"})
    {
        size_t slen = std::strlen(suffix);
        if (name.size() > slen && name.compare(name.size() - slen, slen, suffix) == 0)
        {
            name.erase(name.size() - slen);
        }
    }
    return name;
}

static bool locIsAtlasOrFontName(std::string const &lowerName)
{
    if (lowerName.ends_with(".plist") || lowerName.ends_with(".fnt"))
        return true;
    if (lowerName.find("sheet") != std::string::npos)
        return true;
    if (lowerName.find("font") != std::string::npos)
        return true;
    return false;
}

static void locIndexDirectory(asp::fs::Path const &dir, bool flatFallback)
{
    if (!dir.exists() || !dir.isDir())
        return;
    auto iterRes = asp::fs::iterDir(dir);
    if (iterRes.isErr())
        return;

    std::unordered_set<std::string> plistStems;
    if (flatFallback)
    {
        for (auto const &entryRes : iterRes.unwrap())
        {
            if (entryRes.isErr())
                continue;
            auto const &entry = entryRes.unwrap();
            if (!entry.isFile())
                continue;
            auto nameOpt = entry.path.filename();
            if (!nameOpt)
                continue;
            std::string lower = locLowerCopy(nameOpt->string());
            if (lower.ends_with(".plist"))
            {
                plistStems.insert(locStripExt(lower));
            }
        }
        iterRes = asp::fs::iterDir(dir);
        if (iterRes.isErr())
            return;
    }

    for (auto const &entryRes : iterRes.unwrap())
    {
        if (entryRes.isErr())
            continue;
        auto const &entry = entryRes.unwrap();
        if (!entry.isFile())
            continue;

        auto nameOpt = entry.path.filename();
        if (!nameOpt)
            continue;
        std::string fileName = nameOpt->string();
        std::string lowerName = locLowerCopy(fileName);

        bool isImg =
            lowerName.ends_with(".png") ||
            lowerName.ends_with(".jpg") ||
            lowerName.ends_with(".jpeg") ||
            lowerName.ends_with(".webp");
        if (!isImg)
            continue;

        if (flatFallback)
        {
            if (locIsAtlasOrFontName(lowerName))
                continue;
            if (plistStems.count(locStripExt(lowerName)))
                continue;
        }

        std::string fullPath = entry.path.string();
        g_locButtonFiles.try_emplace(lowerName, fullPath);

        std::string stem = locNormalizeSpriteStem(lowerName);
        if (!stem.empty())
        {
            g_locButtonStemFiles.try_emplace(stem, fullPath);
        }
    }
}

static void locReloadButtonCatalog()
{
    g_locButtonFiles.clear();
    g_locButtonStemFiles.clear();
    g_locFrameCache.clear();
    g_locOrigFrameSizes.clear();
    g_locSpriteScaleMults.clear();
    g_locSpriteOrigSizes.clear();
    g_locButtonSwappedSprites.clear();
    g_locMenuItemTargetSizes.clear();

    if (!g_locTexturesEnabled)
    {
        log::info("[loc-btn] texture replacement disabled on this platform/quality");
        return;
    }

    auto resDir = Mod::get()->getResourcesDir();

    locIndexDirectory(resDir / "lang" / "buttons", false);
    locIndexDirectory(resDir / "tabz.rusdash" / "lang" / "buttons", false);

    if (g_locButtonFiles.empty())
    {
        locIndexDirectory(resDir, true);
    }

    log::info("[loc-btn] indexed {} button PNGs (resDir={})", g_locButtonFiles.size(), resDir.string());
}

static std::optional<std::string> locFindButtonPathByName(std::string_view name)
{
    if (!g_locTexturesEnabled || name.empty() || g_locButtonFiles.empty())
        return std::nullopt;
    std::string lower = locLowerCopy(std::string(name));
    if (auto it = g_locButtonFiles.find(lower); it != g_locButtonFiles.end())
    {
        return it->second;
    }
    std::string withPng = lower + ".png";
    if (auto it = g_locButtonFiles.find(withPng); it != g_locButtonFiles.end())
    {
        return it->second;
    }
    std::string stem = locNormalizeSpriteStem(lower);
    if (auto it = g_locButtonStemFiles.find(stem); it != g_locButtonStemFiles.end())
    {
        return it->second;
    }
    return std::nullopt;
}

static CCSpriteFrame *locGetOrCreateFrame(std::string_view name, std::string const &fullPath)
{
    if (!g_locTexturesEnabled)
        return nullptr;
    std::string key = locLowerCopy(std::string(name));
    if (auto it = g_locFrameCache.find(key); it != g_locFrameCache.end())
    {
        return it->second;
    }

    auto *img = new CCImage();
    if (!img->initWithImageFile(fullPath.c_str()))
    {
        img->release();
        return nullptr;
    }

    auto *tex = new CCTexture2D();
    if (!tex->initWithImage(img))
    {
        img->release();
        tex->release();
        return nullptr;
    }
    img->release();

    auto size = tex->getContentSize();
    auto *frame = CCSpriteFrame::createWithTexture(tex, {0.f, 0.f, size.width, size.height});
    tex->release();
    if (!frame)
        return nullptr;

    g_locFrameCache[key] = frame;
    return frame;
}

static std::optional<std::string> locMatchButtonPathForSprite(CCSprite *sprite)
{
    if (!g_locTexturesEnabled || !sprite || g_locButtonFiles.empty())
        return std::nullopt;

    if (auto *tagObj = typeinfo_cast<CCString *>(sprite->getUserObject("loc-orig-frame")))
    {
        if (auto p = locFindButtonPathByName(tagObj->getCString()))
        {
            return p;
        }
    }

    std::string idStr(sprite->getID());
    if (!idStr.empty())
    {
        if (auto p = locFindButtonPathByName(idStr))
        {
            return p;
        }
    }

    return std::nullopt;
}

static void locSyncMenuItemSize(CCNode *sprite, CCSize const &origSize)
{
    if (!g_locTexturesEnabled || !sprite || origSize.width <= 0.f || origSize.height <= 0.f)
        return;
    g_locSpriteOrigSizes[sprite] = origSize;
    CCNode *parent = sprite->getParent();
    if (!parent)
        return;
    if (typeinfo_cast<CCMenuItemSpriteExtra *>(parent) || typeinfo_cast<CCMenuItem *>(parent))
    {
        float pScale = parent->getScale();
        if (pScale <= 0.f)
            pScale = 1.f;
        CCSize targetContent = {origSize.width / pScale, origSize.height / pScale};
        parent->setContentSize(targetContent);
        sprite->setAnchorPoint({0.5f, 0.5f});
        sprite->setPosition(targetContent * 0.5f);
        if (auto *itemExtra = typeinfo_cast<CCMenuItemSpriteExtra *>(parent))
        {
            itemExtra->m_startPosition = itemExtra->getPosition();
        }
    }
}

static bool locScaleSpriteToOrigFrame(CCSprite *sprite, std::string_view origFrameName)
{
    if (!g_locTexturesEnabled || !sprite || origFrameName.empty())
        return false;
    std::string key = locLowerCopy(std::string(origFrameName));
    auto it = g_locOrigFrameSizes.find(key);
    if (it == g_locOrigFrameSizes.end())
        return false;

    const CCSize oldSize = it->second;
    const CCSize curSize = sprite->getContentSize();
    if (oldSize.width > 0.f && oldSize.height > 0.f && curSize.width > 0.f && curSize.height > 0.f)
    {
        float mx = oldSize.width / curSize.width;
        float my = oldSize.height / curSize.height;
        g_locSpriteScaleMults[sprite] = ccp(mx, my);
        g_locButtonSwappedSprites.insert(sprite);
        sprite->CCNode::setScaleX(mx);
        sprite->CCNode::setScaleY(my);
        locSyncMenuItemSize(sprite, oldSize);
        return true;
    }
    return false;
}

static bool locApplyButtonTextureToSprite(CCSprite *sprite, std::string const &fullPath, std::string_view origFrameName = "")
{
    if (!g_locTexturesEnabled || !sprite || fullPath.empty())
        return false;
    if (g_locButtonSwappedSprites.count(sprite))
        return true;

    auto *img = new CCImage();
    if (!img->initWithImageFile(fullPath.c_str()))
    {
        img->release();
        return false;
    }

    auto *tex = new CCTexture2D();
    if (!tex->initWithImage(img))
    {
        img->release();
        tex->release();
        return false;
    }
    img->release();

    CCSize oldSize = sprite->getContentSize();
    if (!origFrameName.empty())
    {
        std::string key = locLowerCopy(std::string(origFrameName));
        if (auto it = g_locOrigFrameSizes.find(key); it != g_locOrigFrameSizes.end())
        {
            oldSize = it->second;
        }
    }
    else if (auto *tagObj = typeinfo_cast<CCString *>(sprite->getUserObject("loc-orig-frame")))
    {
        std::string key = locLowerCopy(tagObj->getCString());
        if (auto it = g_locOrigFrameSizes.find(key); it != g_locOrigFrameSizes.end())
        {
            oldSize = it->second;
        }
    }

    const CCSize newSize = tex->getContentSize();

    g_locButtonSwappedSprites.insert(sprite);
    sprite->setTexture(tex);
    sprite->setTextureRect({0.f, 0.f, newSize.width, newSize.height});
    tex->release();

    if (oldSize.width > 0.f && oldSize.height > 0.f && newSize.width > 0.f && newSize.height > 0.f)
    {
        float mx = oldSize.width / newSize.width;
        float my = oldSize.height / newSize.height;
        g_locSpriteScaleMults[sprite] = ccp(mx, my);
        sprite->CCNode::setScaleX(mx);
        sprite->CCNode::setScaleY(my);
        locSyncMenuItemSize(sprite, oldSize);
    }

    return true;
}

static void locSwapSpritesRecursive(CCNode *node)
{
    if (!node || !g_locEnabled || !g_locTexturesEnabled || g_locButtonFiles.empty())
        return;

    if (auto *sprite = typeinfo_cast<CCSprite *>(node))
    {
        if (!g_locButtonSwappedSprites.count(sprite))
        {
            if (auto pathOpt = locMatchButtonPathForSprite(sprite))
            {
                locApplyButtonTextureToSprite(sprite, *pathOpt);
            }
        }
    }

    auto *children = node->getChildren();
    if (!children)
        return;
    for (auto *child : CCArrayExt<CCNode *>(children))
    {
        locSwapSpritesRecursive(child);
    }
}

static std::string locToLowerAscii(std::string const &s)
{
    std::string out = s;
    for (char &c : out)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

static size_t locUtf8Length(std::string const &s)
{
    size_t count = 0;
    for (unsigned char c : s)
    {
        if ((c & 0xC0) != 0x80)
        {
            ++count;
        }
    }
    return count;
}

static size_t locUtf8CharToByte(std::string const &s, size_t charIdx)
{
    size_t current = 0;
    for (size_t i = 0; i < s.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c & 0xC0) != 0x80)
        {
            if (current == charIdx)
                return i;
            ++current;
        }
    }
    return s.size();
}

static std::optional<ccColor3B> locParseTagColor(std::string const &tagContent)
{
    if (tagContent.size() < 2 || tagContent[0] != 'c')
        return std::nullopt;

    if (tagContent.size() == 2)
    {
        switch (tagContent[1])
        {
        case 'g':
            return ccColor3B{64, 227, 72};
        case 'r':
            return ccColor3B{255, 90, 90};
        case 'y':
            return ccColor3B{255, 255, 0};
        case 'b':
            return ccColor3B{74, 82, 225};
        case 'l':
            return ccColor3B{96, 171, 239};
        case 'o':
            return ccColor3B{255, 165, 75};
        case 'p':
            return ccColor3B{255, 0, 255};
        case 'j':
            return ccColor3B{50, 200, 255};
        case 'a':
            return ccColor3B{150, 50, 255};
        case 'd':
            return ccColor3B{255, 150, 255};
        case 's':
            return ccColor3B{255, 220, 65};
        case 'w':
            return ccColor3B{255, 255, 255};
        default:
            break;
        }
    }

    std::string hex = tagContent.substr(1);
    if (!hex.empty() && (hex[0] == '_' || hex[0] == '#' || hex[0] == '='))
    {
        hex = hex.substr(1);
    }

    if (hex.size() == 6)
    {
        char *endPtr = nullptr;
        unsigned long val = std::strtoul(hex.c_str(), &endPtr, 16);
        if (endPtr && *endPtr == '\0')
        {
            return ccColor3B{
                static_cast<GLubyte>((val >> 16) & 0xFF),
                static_cast<GLubyte>((val >> 8) & 0xFF),
                static_cast<GLubyte>(val & 0xFF)};
        }
    }

    return std::nullopt;
}

static std::pair<std::string, std::vector<LocColorSpan>> locParseColorTags(std::string const &str)
{
    std::string clean;
    clean.reserve(str.size());
    std::vector<LocColorSpan> spans;

    struct ActiveColor
    {
        size_t startCharIdx;
        ccColor3B color;
    };
    std::vector<ActiveColor> stack;
    size_t currentCharIdx = 0;

    for (size_t i = 0; i < str.size(); ++i)
    {
        if (str[i] == '<')
        {
            auto end = str.find('>', i);
            if (end != std::string::npos)
            {
                std::string inner = str.substr(i + 1, end - i - 1);

                if (inner == "/c")
                {
                    if (!stack.empty())
                    {
                        auto top = stack.back();
                        stack.pop_back();
                        if (currentCharIdx > top.startCharIdx)
                        {
                            spans.push_back({top.startCharIdx, currentCharIdx, top.color});
                        }
                    }
                    i = end;
                    continue;
                }

                if (auto col = locParseTagColor(inner))
                {
                    stack.push_back({currentCharIdx, *col});
                    i = end;
                    continue;
                }
            }
        }

        unsigned char c = static_cast<unsigned char>(str[i]);
        if (c == '\r')
        {
            continue;
        }
        if (c == '\n')
        {
            clean += '\n';
            continue;
        }
        if ((c & 0xC0) != 0x80)
        {
            ++currentCharIdx;
        }
        clean += str[i];
    }

    while (!stack.empty())
    {
        auto top = stack.back();
        stack.pop_back();
        if (currentCharIdx > top.startCharIdx)
        {
            spans.push_back({top.startCharIdx, currentCharIdx, top.color});
        }
    }

    return {clean, spans};
}

static std::string locStripTags(std::string const &str)
{
    return locParseColorTags(str).first;
}

static void locForceWhiteNodes(CCNode *node)
{
    if (!node)
        return;
    if (auto rgba = typeinfo_cast<CCRGBAProtocol *>(node))
    {
        rgba->setColor(ccColor3B{255, 255, 255});
    }
    if (auto children = node->getChildren())
    {
        for (auto child : CCArrayExt<CCNode *>(children))
        {
            locForceWhiteNodes(child);
        }
    }
}

static void locApplyBMFontColors(CCLabelBMFont *bm, std::vector<LocColorSpan> const &spans, size_t baseOffset = 0)
{
    if (!bm)
        return;

    bm->setColor(ccColor3B{255, 255, 255});

    auto children = bm->getChildren();
    if (!children)
        return;

    size_t localIdx = 0;
    for (auto child : CCArrayExt<CCNode *>(children))
    {
        if (auto sprite = typeinfo_cast<CCSprite *>(child))
        {
            size_t globalIdx = baseOffset + localIdx;
            ccColor3B targetColor = ccColor3B{255, 255, 255};
            for (auto const &span : spans)
            {
                if (globalIdx >= span.start && globalIdx < span.end)
                {
                    targetColor = span.color;
                }
            }
            sprite->setColor(targetColor);
            ++localIdx;
        }
    }
}

static void locApplyMultilineContainerColors(CCNode *container, std::string const &rawText)
{
    if (!container)
        return;

    locForceWhiteNodes(container);

    auto [cleanText, spans] = locParseColorTags(rawText);
    if (spans.empty())
        return;

    auto lines = container->getChildren();
    if (!lines)
        return;

    std::string cleanNoNewlines;
    cleanNoNewlines.reserve(cleanText.size());
    for (char ch : cleanText)
    {
        if (ch != '\n' && ch != '\r')
        {
            cleanNoNewlines += ch;
        }
    }

    size_t searchCharPos = 0;
    for (auto lineNode : CCArrayExt<CCNode *>(lines))
    {
        auto bm = typeinfo_cast<CCLabelBMFont *>(lineNode);
        if (!bm)
            continue;

        char const *rawLineStr = bm->getString();
        std::string lineStr = rawLineStr ? rawLineStr : "";
        if (lineStr.empty())
            continue;

        std::string trimmedLine = lineStr;
        while (!trimmedLine.empty() && trimmedLine.back() == ' ')
        {
            trimmedLine.pop_back();
        }

        size_t lineStartChar = searchCharPos;
        if (!trimmedLine.empty())
        {
            size_t byteSearchStart = locUtf8CharToByte(cleanNoNewlines, searchCharPos);
            size_t foundByte = cleanNoNewlines.find(trimmedLine, byteSearchStart);
            if (foundByte != std::string::npos)
            {
                lineStartChar = locUtf8Length(cleanNoNewlines.substr(0, foundByte));
            }
        }

        locApplyBMFontColors(bm, spans, lineStartChar);

        size_t trimmedLen = locUtf8Length(trimmedLine);
        searchCharPos = lineStartChar + trimmedLen;
        size_t nextByte = locUtf8CharToByte(cleanNoNewlines, searchCharPos);
        if (nextByte < cleanNoNewlines.size() && cleanNoNewlines[nextByte] == ' ')
        {
            ++searchCharPos;
        }
    }
}

static void locApplyTextAreaColors(TextArea *ta, std::string const &rawText)
{
    if (!ta)
        return;
    locForceWhiteNodes(ta);
    if (ta->m_label)
    {
        locApplyMultilineContainerColors(ta->m_label, rawText);
    }
}

// --- Placeholder Template Engine (%d, %i, %u, %f, %s, %c, %%) ---

struct LocFormatToken
{
    bool isPlaceholder = false;
    std::string literal;
    char spec = 0;
    int argIndex = 0;
};

static bool locContainsPlaceholder(std::string const &pattern)
{
    for (size_t i = 0; i + 1 < pattern.size(); ++i)
    {
        if (pattern[i] == '%')
        {
            if (pattern[i + 1] == '%')
            {
                ++i;
                continue;
            }
            size_t j = i + 1;
            while (j < pattern.size() && (std::isdigit(static_cast<unsigned char>(pattern[j])) || pattern[j] == '$' || pattern[j] == '.' || pattern[j] == '-' || pattern[j] == '+' || pattern[j] == 'l' || pattern[j] == 'z'))
            {
                ++j;
            }
            if (j < pattern.size())
            {
                char sp = pattern[j];
                if (sp == 'd' || sp == 'i' || sp == 'u' || sp == 'f' || sp == 's' || sp == 'c')
                {
                    return true;
                }
            }
        }
    }
    return false;
}

static std::vector<LocFormatToken> locTokenizePattern(std::string const &pattern)
{
    std::vector<LocFormatToken> tokens;
    std::string currentLit;
    int nextAutoIdx = 1;

    for (size_t i = 0; i < pattern.size(); ++i)
    {
        if (pattern[i] == '%' && i + 1 < pattern.size())
        {
            if (pattern[i + 1] == '%')
            {
                currentLit += '%';
                ++i;
                continue;
            }

            size_t j = i + 1;
            int posIdx = 0;

            size_t numStart = j;
            while (j < pattern.size() && std::isdigit(static_cast<unsigned char>(pattern[j])))
            {
                ++j;
            }
            if (j < pattern.size() && pattern[j] == '$' && j > numStart)
            {
                posIdx = std::atoi(pattern.substr(numStart, j - numStart).c_str());
                ++j;
            }
            else
            {
                j = i + 1;
            }

            while (j < pattern.size() && (std::isdigit(static_cast<unsigned char>(pattern[j])) || pattern[j] == '.' || pattern[j] == '-' || pattern[j] == '+' || pattern[j] == 'l' || pattern[j] == 'z'))
            {
                ++j;
            }

            if (j < pattern.size())
            {
                char sp = pattern[j];
                if (sp == 'd' || sp == 'i' || sp == 'u' || sp == 'f' || sp == 's' || sp == 'c')
                {
                    if (!currentLit.empty())
                    {
                        tokens.push_back({false, currentLit, 0, 0});
                        currentLit.clear();
                    }
                    LocFormatToken tok;
                    tok.isPlaceholder = true;
                    tok.spec = sp;
                    tok.argIndex = (posIdx > 0) ? posIdx : nextAutoIdx++;
                    tokens.push_back(std::move(tok));
                    i = j;
                    continue;
                }
            }
        }
        currentLit += pattern[i];
    }

    if (!currentLit.empty())
    {
        tokens.push_back({false, currentLit, 0, 0});
    }
    return tokens;
}

static bool locMatchPlaceholderRecursive(
    std::vector<LocFormatToken> const &tokens,
    size_t tokIdx,
    std::string const &input,
    size_t pos,
    bool caseSensitive,
    std::vector<std::string> &captured)
{
    if (tokIdx == tokens.size())
    {
        return pos == input.size();
    }

    auto const &tok = tokens[tokIdx];
    if (!tok.isPlaceholder)
    {
        size_t len = tok.literal.size();
        if (pos + len > input.size())
            return false;
        std::string sub = input.substr(pos, len);
        if (caseSensitive)
        {
            if (sub != tok.literal)
                return false;
        }
        else
        {
            if (locToLowerAscii(sub) != locToLowerAscii(tok.literal))
                return false;
        }
        return locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, pos + len, caseSensitive, captured);
    }

    if (tok.spec == 'c')
    {
        if (pos >= input.size())
            return false;
        size_t charBytes = 1;
        unsigned char c = static_cast<unsigned char>(input[pos]);
        if ((c & 0xE0) == 0xC0)
            charBytes = 2;
        else if ((c & 0xF0) == 0xE0)
            charBytes = 3;
        else if ((c & 0xF8) == 0xF0)
            charBytes = 4;
        if (pos + charBytes > input.size())
            charBytes = 1;

        captured.push_back(input.substr(pos, charBytes));
        if (locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, pos + charBytes, caseSensitive, captured))
        {
            return true;
        }
        captured.pop_back();
        return false;
    }

    if (tok.spec == 'd' || tok.spec == 'i' || tok.spec == 'u')
    {
        size_t end = pos;
        if (end < input.size() && (input[end] == '-' || input[end] == '+') && tok.spec != 'u')
        {
            ++end;
        }
        size_t digitsStart = end;
        while (end < input.size() && std::isdigit(static_cast<unsigned char>(input[end])))
        {
            ++end;
        }
        if (end == digitsStart)
            return false;

        for (size_t tryEnd = end; tryEnd > digitsStart; --tryEnd)
        {
            captured.push_back(input.substr(pos, tryEnd - pos));
            if (locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, tryEnd, caseSensitive, captured))
            {
                return true;
            }
            captured.pop_back();
        }
        return false;
    }

    if (tok.spec == 'f')
    {
        size_t end = pos;
        if (end < input.size() && (input[end] == '-' || input[end] == '+'))
        {
            ++end;
        }
        size_t numStart = end;
        bool hasDot = false;
        bool hasDigit = false;
        while (end < input.size())
        {
            char ch = input[end];
            if (std::isdigit(static_cast<unsigned char>(ch)))
            {
                hasDigit = true;
                ++end;
            }
            else if (ch == '.' && !hasDot)
            {
                hasDot = true;
                ++end;
            }
            else
            {
                break;
            }
        }
        if (!hasDigit || end == numStart)
            return false;

        for (size_t tryEnd = end; tryEnd > numStart; --tryEnd)
        {
            if (input[tryEnd - 1] == '.')
                continue;
            captured.push_back(input.substr(pos, tryEnd - pos));
            if (locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, tryEnd, caseSensitive, captured))
            {
                return true;
            }
            captured.pop_back();
        }
        return false;
    }

    if (tok.spec == 's')
    {
        if (tokIdx + 1 == tokens.size())
        {
            captured.push_back(input.substr(pos));
            return true;
        }

        auto const &nextTok = tokens[tokIdx + 1];
        if (!nextTok.isPlaceholder && !nextTok.literal.empty())
        {
            size_t searchPos = pos;
            while (searchPos <= input.size())
            {
                size_t found = std::string::npos;
                if (caseSensitive)
                {
                    found = input.find(nextTok.literal, searchPos);
                }
                else
                {
                    found = locToLowerAscii(input).find(locToLowerAscii(nextTok.literal), searchPos);
                }
                if (found == std::string::npos)
                    break;

                captured.push_back(input.substr(pos, found - pos));
                if (locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, found, caseSensitive, captured))
                {
                    return true;
                }
                captured.pop_back();
                searchPos = found + 1;
            }
            return false;
        }
        else
        {
            for (size_t tryEnd = pos; tryEnd <= input.size(); ++tryEnd)
            {
                captured.push_back(input.substr(pos, tryEnd - pos));
                if (locMatchPlaceholderRecursive(tokens, tokIdx + 1, input, tryEnd, caseSensitive, captured))
                {
                    return true;
                }
                captured.pop_back();
            }
            return false;
        }
    }

    return false;
}

static std::optional<std::string> locFormatWithCaptured(
    std::string const &targetTemplate,
    std::vector<std::string> const &captured)
{
    auto outTokens = locTokenizePattern(targetTemplate);
    std::string result;
    for (auto const &tok : outTokens)
    {
        if (!tok.isPlaceholder)
        {
            result += tok.literal;
        }
        else
        {
            int idx = tok.argIndex - 1;
            if (idx < 0 || static_cast<size_t>(idx) >= captured.size())
            {
                return std::nullopt;
            }
            result += captured[idx];
        }
    }
    return result;
}

static std::optional<std::string> locTryMatchTemplate(
    std::string const &pattern,
    std::string const &targetTemplate,
    std::string const &currentText,
    bool caseSensitive)
{
    auto tokens = locTokenizePattern(pattern);
    if (tokens.empty())
        return std::nullopt;

    std::vector<std::string> captured;
    if (locMatchPlaceholderRecursive(tokens, 0, currentText, 0, caseSensitive, captured))
    {
        return locFormatWithCaptured(targetTemplate, captured);
    }
    return std::nullopt;
}

// --- JSON Loading & Parsing ---

static bool locIsRussian()
{
    return true;
}

static std::optional<matjson::Value> locLoadJson(std::string const &fileName, bool useLocal = false)
{
    auto resDir = Mod::get()->getResourcesDir();

    std::vector<asp::fs::Path> candidates;

    if (useLocal)
    {
        candidates.push_back(
            asp::fs::Path("C:/Users/Tima7/Documents/RusDash/resources/lang") / fileName);
    }
    else
    {
        candidates = {
            resDir / "lang" / fileName,
            resDir / fileName,
            resDir / "tabz.rusdash" / "lang" / fileName,
            resDir / "tabz.rusdash" / fileName,
        };
    }

    for (auto const &path : candidates)
    {
        if (!path.exists())
            continue;

        auto res = file::readJson(path);
        if (!res)
        {
            log::warn("Failed to parse {}: {}", path.string(), res.unwrapErr());
            continue;
        }

        log::info("Loaded localization JSON: {}", path.string());
        return *res;
    }

    log::warn("Localization JSON not found: {}", fileName);
    return std::nullopt;
}

static std::string locJsonString(matjson::Value const &v, char const *key)
{
    if (!v.contains(key))
        return "";
    auto r = v[key].asString();
    return r ? *r : "";
}

static std::vector<std::string> locJsonStringOrArray(matjson::Value const &v, char const *key)
{
    std::vector<std::string> out;
    if (!v.contains(key))
        return out;
    auto const &val = v[key];
    if (val.isString())
    {
        if (auto s = val.asString())
        {
            if (!(*s).empty())
                out.push_back(*s);
        }
    }
    else if (val.isArray())
    {
        for (auto const &item : val)
        {
            if (auto s = item.asString())
            {
                if (!(*s).empty())
                    out.push_back(*s);
            }
        }
    }
    return out;
}

static std::optional<double> locJsonNumber(matjson::Value const &v, char const *key)
{
    if (!v.contains(key))
        return std::nullopt;
    auto r = v[key].asDouble();
    if (r)
        return *r;
    auto ri = v[key].asInt();
    if (ri)
        return static_cast<double>(*ri);
    return std::nullopt;
}

static std::optional<bool> locJsonBool(matjson::Value const &v, char const *key)
{
    if (!v.contains(key))
        return std::nullopt;
    auto r = v[key].asBool();
    if (r)
        return *r;
    return std::nullopt;
}

static void locAddKeyEntry(
    std::string const &keyId,
    matjson::Value const &val,
    std::optional<std::string> const &groupLayer)
{
    LocKeyEntry e;
    e.id = keyId;
    if (groupLayer && !groupLayer->empty())
    {
        e.layers.push_back(*groupLayer);
    }

    if (val.isString())
    {
        e.originalText = val.asString().unwrapOr("");
    }
    else if (val.isObject())
    {
        e.originalText = locJsonString(val, "text");

        auto nodes = locJsonStringOrArray(val, "node");
        if (nodes.empty())
            nodes = locJsonStringOrArray(val, "nodeId");
        e.nodeIds = std::move(nodes);

        if (auto s = locJsonString(val, "parent"); !s.empty())
            e.parentId = s;
        if (auto s = locJsonString(val, "parentId"); !s.empty())
            e.parentId = s;

        auto layers = locJsonStringOrArray(val, "layer");
        if (layers.empty())
            layers = locJsonStringOrArray(val, "layerName");
        for (auto &l : layers)
        {
            e.layers.push_back(std::move(l));
        }

        if (auto mw = locJsonNumber(val, "maxWidth"))
            e.maxWidth = static_cast<float>(*mw);
        else if (auto lw = locJsonNumber(val, "limitWidth"))
            e.maxWidth = static_cast<float>(*lw);

        if (auto ms = locJsonNumber(val, "minScale"))
            e.minScale = static_cast<float>(*ms);
        if (auto c = locJsonBool(val, "contains"))
            e.contains = *c;
        if (auto cs = locJsonBool(val, "caseSensitive"))
            e.caseSensitive = *cs;
    }
    else
    {
        return;
    }

    if (e.originalText.empty())
        return;

    e.hasPlaceholders = locContainsPlaceholder(e.originalText);
    size_t idx = g_locKeys.size();

    if (!e.contains && !e.hasPlaceholders)
    {
        g_locExactIndex[e.originalText].push_back(idx);
        auto stripped = locStripTags(e.originalText);
        if (stripped != e.originalText)
        {
            g_locExactIndex[stripped].push_back(idx);
        }
    }

    g_locKeys.push_back(std::move(e));
}

static void locParseKeys(matjson::Value const &root)
{
    g_locKeys.clear();
    g_locExactIndex.clear();

    if (!root.isObject())
    {
        log::error("keys.json must be an object");
        return;
    }

    for (auto const &[keyId, val] : root)
    {
        if (val.isObject() && !val.contains("text"))
        {
            for (auto const &[subKeyId, subVal] : val)
            {
                locAddKeyEntry(subKeyId, subVal, keyId);
            }
        }
        else
        {
            locAddKeyEntry(keyId, val, std::nullopt);
        }
    }
}

static void locParseTranslations(matjson::Value const &root)
{
    g_locTranslations.clear();

    if (!root.isObject())
    {
        log::error("ru_RU.json must be an object");
        return;
    }

    for (auto const &[keyId, val] : root)
    {
        LocTranslation t;
        if (val.isString())
        {
            t.text = val.asString().unwrapOr("");
        }
        else if (val.isObject())
        {
            t.text = locJsonString(val, "text");
            if (t.text.empty())
                t.text = locJsonString(val, "translation");

            if (auto x = locJsonNumber(val, "x"))
            {
                t.offsetX = static_cast<float>(*x);
                t.hasOffset = true;
            }
            if (auto y = locJsonNumber(val, "y"))
            {
                t.offsetY = static_cast<float>(*y);
                t.hasOffset = true;
            }
            if (val.contains("offset") && val["offset"].isArray())
            {
                auto const &arr = val["offset"];
                if (arr.size() >= 1)
                {
                    if (auto n = arr[0].asDouble())
                        t.offsetX = static_cast<float>(*n);
                    else if (auto n = arr[0].asInt())
                        t.offsetX = static_cast<float>(*n);
                }
                if (arr.size() >= 2)
                {
                    if (auto n = arr[1].asDouble())
                        t.offsetY = static_cast<float>(*n);
                    else if (auto n = arr[1].asInt())
                        t.offsetY = static_cast<float>(*n);
                }
                t.hasOffset = true;
            }
            if (auto s = locJsonNumber(val, "scale"))
            {
                t.scaleMult = static_cast<float>(*s);
                t.hasScale = true;
            }
            else if (auto s = locJsonNumber(val, "size"))
            {
                t.scaleMult = static_cast<float>(*s);
                t.hasScale = true;
            }

            if (auto mw = locJsonNumber(val, "maxWidth"))
                t.maxWidth = static_cast<float>(*mw);
            else if (auto lw = locJsonNumber(val, "limitWidth"))
                t.maxWidth = static_cast<float>(*lw);

            if (auto ms = locJsonNumber(val, "minScale"))
                t.minScale = static_cast<float>(*ms);
        }
        else
        {
            continue;
        }

        if (!t.text.empty())
        {
            g_locTranslations[keyId] = std::move(t);
        }
    }
}

static void locUnload()
{
    g_locKeys.clear();
    g_locTranslations.clear();
    g_locExactIndex.clear();
    g_locNodeStates.clear();
    g_locButtonFiles.clear();
    g_locButtonStemFiles.clear();
    g_locFrameCache.clear();
    g_locOrigFrameSizes.clear();
    g_locSpriteScaleMults.clear();
    g_locSpriteOrigSizes.clear();
    g_locButtonSwappedSprites.clear();
    g_locMenuItemTargetSizes.clear();
    g_locEnabled = false;
    g_locTexturesEnabled = false;
}

static void locReload()
{
    locUnload();

    g_locEnabled = locIsRussian();
    if (!g_locEnabled)
        return;

    g_locTexturesEnabled = locShouldReplaceTextures();

    asp::fs::Path localLangDir(
        "C:/Users/Tima7/Documents/RusDash/resources/lang");

    bool useLocal =
        (localLangDir / "keys.json").exists() &&
        (localLangDir / "ru_RU.json").exists();

    if (useLocal)
    {
        log::info("Using local development localization");
    }
    else
    {
        log::info("Using bundled mod localization");
    }

    if (auto keys = locLoadJson("keys.json", useLocal))
    {
        locParseKeys(*keys);
    }

    if (auto tr = locLoadJson("ru_RU.json", useLocal))
    {
        locParseTranslations(*tr);
    }

    locReloadButtonCatalog();
}

// --- Node Matching & Resolution ---

static std::string locNodeId(CCNode *node)
{
    if (!node)
        return "";
    return std::string(node->getID());
}

static std::string locClassName(CCNode *n)
{
    if (!n)
        return "";
    auto typeName = typeid(*n).name();
    if (!typeName)
        return "";

#if defined(_MSC_VER)
    std::string tn = typeName;
    if (tn.rfind("class ", 0) == 0)
        tn = tn.substr(6);
    else if (tn.rfind("struct ", 0) == 0)
        tn = tn.substr(7);
    return tn;
#else
    int status = 0;
    char *demangled = abi::__cxa_demangle(typeName, nullptr, nullptr, &status);
    if (status == 0 && demangled)
    {
        std::string result = demangled;
        std::free(demangled);
        auto pos = result.rfind("::");
        if (pos != std::string::npos)
        {
            result = result.substr(pos + 2);
        }
        return result;
    }
    return std::string(typeName);
#endif
}

static bool locIsUnder(CCNode *node, std::string const &name)
{
    if (name.empty() || !node)
        return false;
    for (auto n = node; n; n = n->getParent())
    {
        auto tn = locClassName(n);
        if (tn.empty())
            continue;
        if (tn == name || tn.find(name) != std::string::npos)
            return true;
    }
    return false;
}

static bool locCheckNodeContext(LocKeyEntry const &e, CCNode *labelNode)
{
    if (!e.nodeIds.empty())
    {
        if (!labelNode)
            return false;
        auto id = locNodeId(labelNode);
        bool matched = false;
        for (auto const &nid : e.nodeIds)
        {
            if (id == nid)
            {
                matched = true;
                break;
            }
        }
        if (!matched)
            return false;
    }
    if (e.parentId)
    {
        if (!labelNode)
            return false;
        auto parent = labelNode->getParent();
        if (!parent || locNodeId(parent) != *e.parentId)
            return false;
    }

    if (!e.layers.empty())
    {
        if (!labelNode)
            return false;
        bool matched = false;
        for (auto const &layerName : e.layers)
        {
            if (locIsUnder(labelNode, layerName))
            {
                matched = true;
                break;
            }
        }
        if (!matched)
            return false;
    }
    return true;
}

static LocMatchResult locBuildResult(LocKeyEntry const &e, LocTranslation const &tr, std::string finalText)
{
    LocMatchResult res;
    res.text = std::move(finalText);
    res.offsetX = tr.offsetX;
    res.offsetY = tr.offsetY;
    res.scaleMult = tr.scaleMult;
    res.hasOffset = tr.hasOffset;
    res.hasScale = tr.hasScale;
    res.maxWidth = tr.maxWidth.has_value() ? tr.maxWidth : e.maxWidth;
    res.minScale = tr.maxWidth.has_value() ? tr.minScale : e.minScale;
    return res;
}

static std::string locReplaceSubstring(
    std::string const &source,
    std::string const &needle,
    std::string const &replacement,
    bool caseSensitive)
{
    if (needle.empty())
        return source;
    std::string result = source;

    if (caseSensitive)
    {
        size_t pos = 0;
        while ((pos = result.find(needle, pos)) != std::string::npos)
        {
            result.replace(pos, needle.size(), replacement);
            pos += replacement.size();
        }
    }
    else
    {
        std::string lowerNeedle = locToLowerAscii(needle);
        size_t pos = 0;
        while (pos < result.size())
        {
            std::string lowerRes = locToLowerAscii(result);
            size_t found = lowerRes.find(lowerNeedle, pos);
            if (found == std::string::npos)
                break;
            result.replace(found, needle.size(), replacement);
            pos = found + replacement.size();
        }
    }
    return result;
}

static std::optional<LocMatchResult> locFind(CCNode *labelNode, std::string const &currentText)
{
    if (!g_locEnabled || currentText.empty())
        return std::nullopt;

    std::string strippedCurrent = locStripTags(currentText);

    auto tryExact = [&](std::string const &query) -> std::optional<LocMatchResult>
    {
        auto it = g_locExactIndex.find(query);
        if (it == g_locExactIndex.end())
            return std::nullopt;

        for (size_t idx : it->second)
        {
            auto const &e = g_locKeys[idx];
            if (!locCheckNodeContext(e, labelNode))
                continue;

            if (e.originalText != currentText && locStripTags(e.originalText) != strippedCurrent)
            {
                continue;
            }

            if (auto tit = g_locTranslations.find(e.id); tit != g_locTranslations.end())
            {
                return locBuildResult(e, tit->second, tit->second.text);
            }
        }
        return std::nullopt;
    };

    if (auto res = tryExact(currentText))
        return res;
    if (strippedCurrent != currentText)
    {
        if (auto res = tryExact(strippedCurrent))
            return res;
    }

    for (auto const &e : g_locKeys)
    {
        if (!e.hasPlaceholders || e.contains)
            continue;
        if (!locCheckNodeContext(e, labelNode))
            continue;

        auto tit = g_locTranslations.find(e.id);
        if (tit == g_locTranslations.end())
            continue;

        if (auto formatted = locTryMatchTemplate(e.originalText, tit->second.text, currentText, e.caseSensitive))
        {
            return locBuildResult(e, tit->second, *formatted);
        }
        if (strippedCurrent != currentText)
        {
            auto strippedPattern = locStripTags(e.originalText);
            if (auto formatted = locTryMatchTemplate(strippedPattern, tit->second.text, strippedCurrent, e.caseSensitive))
            {
                return locBuildResult(e, tit->second, *formatted);
            }
        }
    }

    std::string workingText = currentText;
    bool anyReplaced = false;
    LocKeyEntry const *lastMatchedEntry = nullptr;
    LocTranslation const *lastMatchedTr = nullptr;

    for (auto const &e : g_locKeys)
    {
        if (!e.contains)
            continue;
        if (!locCheckNodeContext(e, labelNode))
            continue;

        auto tit = g_locTranslations.find(e.id);
        if (tit == g_locTranslations.end())
            continue;

        std::string nextText = locReplaceSubstring(workingText, e.originalText, tit->second.text, e.caseSensitive);
        if (nextText != workingText)
        {
            workingText = std::move(nextText);
            anyReplaced = true;
            lastMatchedEntry = &e;
            lastMatchedTr = &tit->second;
        }
    }

    if (anyReplaced && lastMatchedEntry && lastMatchedTr)
    {
        return locBuildResult(*lastMatchedEntry, *lastMatchedTr, workingText);
    }

    return std::nullopt;
}

// --- Applying Translations & Visual Adjustments ---

static void locApplyTransform(CCNode *node, LocMatchResult const &res, LocNodeState &state)
{
    if (!state.transformApplied)
    {
        if (res.hasOffset)
        {
            auto pos = node->getPosition();
            node->setPosition({pos.x + res.offsetX, pos.y + res.offsetY});
        }
        if (res.hasScale)
        {
            node->setScale(node->getScale() * res.scaleMult);
        }
        state.transformApplied = true;
    }

    if (res.maxWidth)
    {
        if (auto bm = typeinfo_cast<CCLabelBMFont *>(node))
        {
            bm->limitLabelWidth(*res.maxWidth, bm->getScale(), res.minScale);
        }
    }
}

static std::vector<std::string> locExtractContainerLines(CCNode *container)
{
    std::vector<std::string> lines;
    if (!container)
        return lines;

    if (auto children = container->getChildren())
    {
        for (auto child : CCArrayExt<CCNode *>(children))
        {
            if (auto bm = typeinfo_cast<CCLabelBMFont *>(child))
            {
                char const *s = bm->getString();
                std::string line = s ? s : "";
                while (!line.empty() && (line.back() == ' ' || line.back() == '\r' || line.back() == '\n'))
                {
                    line.pop_back();
                }
                lines.push_back(std::move(line));
            }
        }
    }
    return lines;
}

static std::string locJoinLines(std::vector<std::string> const &lines, char const *sep)
{
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        if (i > 0)
            out += sep;
        out += lines[i];
    }
    return out;
}

static std::optional<LocMatchResult> locFindForMultilineContainer(CCNode *targetNode, CCNode *linesContainer)
{
    auto lines = locExtractContainerLines(linesContainer);
    if (lines.empty())
        return std::nullopt;

    if (lines.size() > 1)
    {
        std::string withNewlines = locJoinLines(lines, "\n");
        if (auto found = locFind(targetNode, withNewlines))
        {
            return found;
        }
    }

    std::string withSpaces = locJoinLines(lines, " ");
    return locFind(targetNode, withSpaces);
}

static void locMarkContainerChildren(CCNode *container)
{
    if (!container)
        return;
    g_locNodeStates[container].transformApplied = true;
    if (auto children = container->getChildren())
    {
        for (auto child : CCArrayExt<CCNode *>(children))
        {
            g_locNodeStates[child].transformApplied = true;
        }
    }
}

static CCTextInputNode *locFindParentTextInput(CCNode *node)
{
    for (auto n = node; n; n = n->getParent())
    {
        if (auto input = typeinfo_cast<CCTextInputNode *>(n))
        {
            return input;
        }
    }
    return nullptr;
}

static bool locIsTextInputLabel(CCNode *labelNode, CCTextInputNode **outInput = nullptr)
{
    if (!labelNode)
        return false;

    auto input = locFindParentTextInput(labelNode);
    if (!input)
        return false;

    bool isLabel = false;
    if (input->m_textField && static_cast<void *>(input->m_textField) == static_cast<void *>(labelNode))
    {
        isLabel = true;
    }
    if (auto textLabel = input->getTextLabel())
    {
        if (static_cast<void *>(textLabel) == static_cast<void *>(labelNode))
        {
            isLabel = true;
        }
    }

    if (!isLabel)
    {
        if (typeinfo_cast<CCLabelBMFont *>(labelNode) || typeinfo_cast<CCLabelTTF *>(labelNode))
        {
            isLabel = true;
        }
    }

    if (isLabel && outInput)
    {
        *outInput = input;
    }
    return isLabel;
}

static void locSyncTextInputPlaceholder(CCNode *labelNode, std::string const &cleanText)
{
    if (!labelNode)
        return;
    CCTextInputNode *input = nullptr;
    if (locIsTextInputLabel(labelNode, &input) && input)
    {
        input->m_caption = cleanText;
    }
}

static std::string locDetectFntFile(CCNode *container)
{
    if (container)
    {
        if (auto children = container->getChildren())
        {
            for (auto child : CCArrayExt<CCNode *>(children))
            {
                if (auto bm = typeinfo_cast<CCLabelBMFont *>(child))
                {
                    if (char const *fnt = bm->getFntFile(); fnt && *fnt)
                    {
                        return std::string(fnt);
                    }
                }
            }
        }
    }
    return "bigFont.fnt";
}

static void locApplyPlaceholderOnly(CCTextInputNode* input, LocMatchResult const& res) {
    if (!input || g_locInHook) return;

    auto cleanText = locParseColorTags(res.text).first;
    if (cleanText.empty()) return;

    g_locInHook = true;
    struct HookGuard { ~HookGuard() { g_locInHook = false; } } guard;

    input->m_caption = cleanText;

    if (std::string_view(input->getString()).empty()) {
        if (auto* label = input->getTextLabel()) {
            if (auto* bm = typeinfo_cast<CCLabelBMFont*>(label)) {
                auto& state = g_locNodeStates[bm];
                if (state.appliedText != cleanText) {
                    bm->setString(cleanText.c_str());
                    state.appliedText = cleanText;
                }
                state.rawText = res.text;
                locApplyBMFontColors(bm, locParseColorTags(res.text).second);
            } else if (auto* ttf = typeinfo_cast<CCLabelTTF*>(label)) {
                auto& state = g_locNodeStates[ttf];
                if (state.appliedText != cleanText) {
                    ttf->setString(cleanText.c_str());
                    state.appliedText = cleanText;
                }
                state.rawText = res.text;
            }
        }
    }
}

static void locApply(CCNode *node, LocMatchResult const &res)
{
    if (!node || g_locInHook)
        return;

    auto &state = g_locNodeStates[node];

    g_locInHook = true;
    struct HookGuard
    {
        ~HookGuard() { g_locInHook = false; }
    } guard;

    if (auto ta = typeinfo_cast<TextArea *>(node))
    {
        auto [cleanText, spans] = locParseColorTags(res.text);
        ta->m_disableColor = true;
        locForceWhiteNodes(ta);

        if (state.appliedText != cleanText)
        {
            ta->setString(cleanText);
            state.appliedText = cleanText;
        }
        state.rawText = res.text;

        locApplyTextAreaColors(ta, res.text);
        locApplyTransform(ta, res, state);
        if (ta->m_label)
        {
            locMarkContainerChildren(ta->m_label);
        }

        Ref<TextArea> safeTa = ta;
        std::string savedRaw = res.text;
        Loader::get()->queueInMainThread([safeTa, savedRaw]()
                                         {
            if (g_locEnabled && safeTa) {
                locApplyTextAreaColors(safeTa, savedRaw);
            } });
        return;
    }

    if (auto mbf = typeinfo_cast<MultilineBitmapFont *>(node))
    {
        auto [cleanText, spans] = locParseColorTags(res.text);
        locForceWhiteNodes(mbf);

        if (state.appliedText != cleanText)
        {
            std::string fnt = locDetectFntFile(mbf);
            float scale = 1.0f;
            if (auto children = mbf->getChildren(); children && children->count() > 0)
            {
                if (auto firstBm = typeinfo_cast<CCLabelBMFont *>(children->objectAtIndex(0)))
                {
                    scale = firstBm->getScale();
                }
            }
            float width = mbf->getContentSize().width;
            CCPoint anchor = mbf->getAnchorPoint();

            mbf->removeAllChildrenWithCleanup(true);
#if defined(GEODE_IS_IOS)
            std::vector<std::string> newLines;
            size_t startPos = 0;
            while (true)
            {
                size_t nl = cleanText.find('\n', startPos);
                if (nl == std::string::npos)
                {
                    newLines.push_back(cleanText.substr(startPos));
                    break;
                }
                newLines.push_back(cleanText.substr(startPos, nl - startPos));
                startPos = nl + 1;
            }

            float lineSpacing = 28.0f * scale;
            float maxLineW = 0.f;
            std::vector<CCLabelBMFont *> createdLines;

            for (auto const &ln : newLines)
            {
                auto bmLine = CCLabelBMFont::create(ln.c_str(), fnt.c_str());
                if (bmLine)
                {
                    bmLine->setScale(scale);
                    bmLine->setAnchorPoint(anchor);
                    float w = bmLine->getContentSize().width * scale;
                    if (w > maxLineW)
                        maxLineW = w;
                    if (bmLine->getContentSize().height > 0.f)
                    {
                        lineSpacing = bmLine->getContentSize().height * scale;
                    }
                    createdLines.push_back(bmLine);
                }
            }

            float totalHeight = lineSpacing * static_cast<float>(createdLines.size());
            float finalWidth = width > 0.f ? width : maxLineW;
            mbf->setContentSize({finalWidth, totalHeight});

            for (size_t i = 0; i < createdLines.size(); ++i)
            {
                float posX = finalWidth * anchor.x;
                float posY = totalHeight - (static_cast<float>(i) + (1.0f - anchor.y)) * lineSpacing;
                createdLines[i]->setPosition({posX, posY});
                mbf->addChild(createdLines[i]);
            }
#else
            mbf->initWithFont(
                fnt.c_str(), cleanText, scale, width > 0.f ? width : 300.f,
                anchor, 0, true, false, 0, 0.f);
#endif
            state.appliedText = cleanText;
        }
        state.rawText = res.text;

        locApplyMultilineContainerColors(mbf, res.text);
        locApplyTransform(mbf, res, state);
        locMarkContainerChildren(mbf);

        Ref<MultilineBitmapFont> safeMbf = mbf;
        std::string savedRaw = res.text;
        Loader::get()->queueInMainThread([safeMbf, savedRaw]()
                                         {
            if (g_locEnabled && safeMbf) {
                locApplyMultilineContainerColors(safeMbf, savedRaw);
            } });
        return;
    }

        if (auto bm = typeinfo_cast<CCLabelBMFont*>(node)) {
        auto [cleanText, spans] = locParseColorTags(res.text);

        CCTextInputNode* inputNode = nullptr;
        if (locIsTextInputLabel(bm, &inputNode) && inputNode) {
            inputNode->m_caption = cleanText;
            if (std::string_view(inputNode->getString()).empty()) {
                auto& state = g_locNodeStates[bm];
                if (state.appliedText != cleanText) {
                    bm->setString(cleanText.c_str());
                    state.appliedText = cleanText;
                }
                state.rawText = res.text;
                locApplyBMFontColors(bm, spans);
            }
            return;
        }

        locForceWhiteNodes(bm);

        if (state.appliedText != cleanText) {
            bm->setString(cleanText.c_str());
            state.appliedText = cleanText;
            locSyncTextInputPlaceholder(bm, cleanText);
        }
        state.rawText = res.text;

        locApplyBMFontColors(bm, spans);
        locApplyTransform(bm, res, state);
        return;
    }

    if (auto ttf = typeinfo_cast<CCLabelTTF *>(node))
    {
        auto [cleanText, spans] = locParseColorTags(res.text);

        CCTextInputNode *inputNode = nullptr;
        if (locIsTextInputLabel(ttf, &inputNode) && inputNode)
        {
            inputNode->m_caption = cleanText;
            state.rawText = res.text;
            locApplyTransform(ttf, res, state);
            return;
        }

        if (state.appliedText != cleanText)
        {
            ttf->setString(cleanText.c_str());
            state.appliedText = cleanText;
            locSyncTextInputPlaceholder(ttf, cleanText);
        }
        state.rawText = res.text;

        if (!spans.empty())
        {
            ttf->setColor(spans[0].color);
        }
        else
        {
            ttf->setColor(ccColor3B{255, 255, 255});
        }
        locApplyTransform(ttf, res, state);
    }
}

static void locNormalizeMenuButtonsInTree(CCNode *root)
{
    if (!root || !g_locEnabled || !g_locTexturesEnabled)
        return;

    if (auto *item = typeinfo_cast<CCMenuItemSpriteExtra *>(root))
    {
        CCNode *normalSprite = item->getNormalImage();
        if (normalSprite)
        {
            std::optional<CCSize> targetOpt;
            if (auto it = g_locSpriteOrigSizes.find(normalSprite); it != g_locSpriteOrigSizes.end())
            {
                targetOpt = it->second;
            }
            else if (auto *tagObj = typeinfo_cast<CCString *>(normalSprite->getUserObject("loc-orig-frame")))
            {
                std::string key = locLowerCopy(tagObj->getCString());
                if (auto it = g_locOrigFrameSizes.find(key); it != g_locOrigFrameSizes.end())
                {
                    targetOpt = it->second;
                }
            }

            if (targetOpt && targetOpt->width > 0.f && targetOpt->height > 0.f)
            {
                const CCSize origSize = *targetOpt;
                if (auto *spr = typeinfo_cast<CCSprite *>(normalSprite))
                {
                    const CCSize curSize = spr->getContentSize();
                    if (curSize.width > 0.f && curSize.height > 0.f)
                    {
                        float mx = origSize.width / curSize.width;
                        float my = origSize.height / curSize.height;
                        g_locSpriteScaleMults[spr] = ccp(mx, my);
                        spr->CCNode::setScaleX(mx);
                        spr->CCNode::setScaleY(my);
                    }
                }

                float itemScale = item->getScale();
                if (itemScale <= 0.f)
                    itemScale = 1.f;
                CCSize itemSize = item->getContentSize();
                CCSize expectedSize = {origSize.width / itemScale, origSize.height / itemScale};

                if (std::fabs(itemSize.width - expectedSize.width) > 0.5f ||
                    std::fabs(itemSize.height - expectedSize.height) > 0.5f)
                {
                    log::info(
                        "[loc-btn] mismatch id='{}' orig={}x{} itemSize={}x{} scale={}",
                        item->getID(), origSize.width, origSize.height,
                        itemSize.width, itemSize.height, itemScale);
                }

                g_locMenuItemTargetSizes[item] = origSize;
                item->setContentSize(origSize);
                item->m_baseScale = itemScale;
                item->m_startPosition = item->getPosition();
                normalSprite->setAnchorPoint({0.5f, 0.5f});
                normalSprite->setPosition(origSize * 0.5f);
            }
        }
    }

    auto *children = root->getChildren();
    if (!children)
        return;
    for (auto *child : CCArrayExt<CCNode *>(children))
    {
        locNormalizeMenuButtonsInTree(child);
    }
}

static void locRecursive(CCNode *node)
{
    if (!node || !g_locEnabled)
        return;

    if (g_locTexturesEnabled)
    {
        locSwapSpritesRecursive(node);
    }

    if (auto* input = typeinfo_cast<CCTextInputNode*>(node)) {
        if (!input->m_caption.empty()) {
            if (auto found = locFind(input, input->m_caption)) {
                locApplyPlaceholderOnly(input, *found);
            } else if (auto foundGlobal = locFind(nullptr, input->m_caption)) {
                locApplyPlaceholderOnly(input, *foundGlobal);
            }
        }
        return;
    }

    if (auto ta = typeinfo_cast<TextArea *>(node))
    {
        if (auto found = locFindForMultilineContainer(ta, ta->m_label))
        {
            locApply(ta, *found);
        }
        return;
    }

    if (auto mbf = typeinfo_cast<MultilineBitmapFont *>(node))
    {
        if (auto found = locFindForMultilineContainer(mbf, mbf))
        {
            locApply(mbf, *found);
        }
        return;
    }

    if (auto bm = typeinfo_cast<CCLabelBMFont *>(node))
    {
        if (!locIsUnder(bm, "TextArea") && !locIsUnder(bm, "MultilineBitmapFont"))
        {
            char const *s = bm->getString();
            std::string text = s ? s : "";
            if (auto found = locFind(bm, text))
            {
                locApply(bm, *found);
            }
        }
    }
    else if (auto ttf = typeinfo_cast<CCLabelTTF *>(node))
    {
        char const *s = ttf->getString();
        std::string text = s ? s : "";
        if (auto found = locFind(ttf, text))
        {
            locApply(ttf, *found);
        }
    }

    auto children = node->getChildren();
    if (!children)
        return;
    for (auto child : CCArrayExt<CCNode *>(children))
    {
        locRecursive(child);
    }
    if (g_locTexturesEnabled)
    {
        locNormalizeMenuButtonsInTree(node);
    }
}

static void locScene()
{
    if (!g_locEnabled)
        return;
    if (auto scene = CCDirector::get()->getRunningScene())
    {
        locRecursive(scene);
    }
}

static void locOnSceneChanged()
{
    if (!g_locEnabled)
        return;
    g_locNodeStates.clear();
    locScene();
    if (g_locTexturesEnabled)
    {
        Loader::get()->queueInMainThread([]()
                                         {
            if (!g_locEnabled || !g_locTexturesEnabled) return;
            if (auto scene = CCDirector::get()->getRunningScene()) {
                locNormalizeMenuButtonsInTree(scene);
            } });
    }
}

// --- Hooks ---

class $modify(LocSpriteFrameCache, CCSpriteFrameCache)
{
    CCSpriteFrame *spriteFrameByName(char const *name)
    {
        CCSpriteFrame *frame = CCSpriteFrameCache::spriteFrameByName(name);
        if (!g_locEnabled || !g_locTexturesEnabled || g_locInFrameHook || !name || !*name)
            return frame;

        if (auto pathOpt = locFindButtonPathByName(name))
        {
            std::string key = locLowerCopy(name);
            if (frame && !g_locOrigFrameSizes.count(key))
            {
                CCSize origSz = frame->getOriginalSize();
                if (origSz.width <= 0.f || origSz.height <= 0.f)
                {
                    origSz = frame->getRect().size;
                }
                if (origSz.width > 0.f && origSz.height > 0.f)
                {
                    g_locOrigFrameSizes[key] = origSz;
                }
            }
            g_locInFrameHook = true;
            auto *custom = locGetOrCreateFrame(name, *pathOpt);
            g_locInFrameHook = false;
            if (custom)
                return custom;
        }
        return frame;
    }

    void addSpriteFramesWithFile(char const *plist)
    {
        CCSpriteFrameCache::addSpriteFramesWithFile(plist);
        if (g_locEnabled && g_locTexturesEnabled)
        {
            g_locFrameCache.clear();
            g_locOrigFrameSizes.clear();
        }
    }
};

class $modify(LocSprite, CCSprite)
{
    bool initWithSpriteFrameName(char const *spriteFrameName)
    {
        if (!CCSprite::initWithSpriteFrameName(spriteFrameName))
        {
            return false;
        }
        if (g_locEnabled && g_locTexturesEnabled && spriteFrameName && *spriteFrameName)
        {
            if (auto pathOpt = locFindButtonPathByName(spriteFrameName))
            {
                this->setUserObject("loc-orig-frame", CCString::create(spriteFrameName));
                if (!locScaleSpriteToOrigFrame(this, spriteFrameName))
                {
                    locApplyButtonTextureToSprite(this, *pathOpt, spriteFrameName);
                }
            }
        }
        return true;
    }

    void setDisplayFrame(CCSpriteFrame *pNewFrame)
    {
        CCSprite::setDisplayFrame(pNewFrame);
        if (!g_locEnabled || !g_locTexturesEnabled || !pNewFrame)
            return;
        if (auto *tagObj = typeinfo_cast<CCString *>(this->getUserObject("loc-orig-frame")))
        {
            std::string frameNameStr(tagObj->getCString());
            if (!locScaleSpriteToOrigFrame(this, frameNameStr))
            {
                if (auto pathOpt = locFindButtonPathByName(frameNameStr))
                {
                    locApplyButtonTextureToSprite(this, *pathOpt, frameNameStr);
                }
            }
        }
    }

    void setScale(float fScale)
    {
        if (g_locEnabled && g_locTexturesEnabled)
        {
            if (auto it = g_locSpriteScaleMults.find(this); it != g_locSpriteScaleMults.end())
            {
                CCSprite::setScaleX(fScale * it->second.x);
                CCSprite::setScaleY(fScale * it->second.y);
                return;
            }
        }
        CCSprite::setScale(fScale);
    }

    void setScaleX(float fScaleX)
    {
        if (g_locEnabled && g_locTexturesEnabled)
        {
            if (auto it = g_locSpriteScaleMults.find(this); it != g_locSpriteScaleMults.end())
            {
                CCSprite::setScaleX(fScaleX * it->second.x);
                return;
            }
        }
        CCSprite::setScaleX(fScaleX);
    }

    void setScaleY(float fScaleY)
    {
        if (g_locEnabled && g_locTexturesEnabled)
        {
            if (auto it = g_locSpriteScaleMults.find(this); it != g_locSpriteScaleMults.end())
            {
                CCSprite::setScaleY(fScaleY * it->second.y);
                return;
            }
        }
        CCSprite::setScaleY(fScaleY);
    }
};

class $modify(LocMenuItemSpriteExtra, CCMenuItemSpriteExtra)
{
    bool init(CCNode *normalSprite, CCNode *selectedSprite, CCObject *target, SEL_MenuHandler selector)
    {
        if (!CCMenuItemSpriteExtra::init(normalSprite, selectedSprite, target, selector))
        {
            return false;
        }
        if (g_locEnabled && g_locTexturesEnabled && normalSprite)
        {
            auto it = g_locSpriteOrigSizes.find(normalSprite);
            if (it != g_locSpriteOrigSizes.end())
            {
                CCSize origSize = it->second;
                if (auto *spr = typeinfo_cast<CCSprite *>(normalSprite))
                {
                    const CCSize curSize = spr->getContentSize();
                    if (curSize.width > 0.f && curSize.height > 0.f)
                    {
                        float mx = origSize.width / curSize.width;
                        float my = origSize.height / curSize.height;
                        g_locSpriteScaleMults[spr] = ccp(mx, my);
                        spr->CCNode::setScaleX(mx);
                        spr->CCNode::setScaleY(my);
                    }
                }
                this->setContentSize(origSize);
                this->m_baseScale = this->getScale();
                normalSprite->setAnchorPoint({0.5f, 0.5f});
                normalSprite->setPosition(origSize * 0.5f);
                log::debug("[loc-btn] synced menu item '{}' to {}x{}", this->getID(), origSize.width, origSize.height);
            }
        }
        return true;
    }
};

class $modify(LocTextArea, TextArea)
{
    static TextArea *create(
        std::string str, char const *font, float scale, float width,
        CCPoint anchor, float lineHeight, bool disableColor, int maxEmoji)
    {
        if (g_locEnabled && !g_locInHook)
        {
            if (auto found = locFind(nullptr, str))
            {
                auto [cleanText, spans] = locParseColorTags(found->text);
                g_locInHook = true;
                auto ta = TextArea::create(
                    cleanText, font, scale, width, anchor, lineHeight, true, maxEmoji);
                g_locInHook = false;

                if (ta)
                {
                    ta->m_disableColor = true;
                    locApplyTextAreaColors(ta, found->text);

                    auto &st = g_locNodeStates[ta];
                    st.appliedText = cleanText;
                    st.rawText = found->text;
                    locApplyTransform(ta, *found, st);
                    if (ta->m_label)
                    {
                        locMarkContainerChildren(ta->m_label);
                    }

                    Ref<TextArea> safeTa = ta;
                    std::string savedRaw = found->text;
                    Loader::get()->queueInMainThread([safeTa, savedRaw]()
                                                     {
                        if (g_locEnabled && safeTa) {
                            locApplyTextAreaColors(safeTa, savedRaw);
                        } });
                }
                return ta;
            }
        }
        return TextArea::create(str, font, scale, width, anchor, lineHeight, disableColor, maxEmoji);
    }

    void setString(std::string str)
    {
        if (g_locEnabled && !g_locInHook)
        {
            auto it = g_locNodeStates.find(this);
            if (it != g_locNodeStates.end() && it->second.appliedText == str)
            {
                this->m_disableColor = true;
                locForceWhiteNodes(this);
                g_locInHook = true;
                TextArea::setString(str);
                g_locInHook = false;
                if (!it->second.rawText.empty())
                {
                    locApplyTextAreaColors(this, it->second.rawText);
                }
                return;
            }

            if (auto found = locFind(this, str))
            {
                locApply(this, *found);
                return;
            }
        }
        TextArea::setString(str);
    }
};

#if !defined(GEODE_IS_IOS)
class $modify(LocMultilineBitmapFont, MultilineBitmapFont)
{
    bool initWithFont(
        char const *font, std::string text, float scale, float width,
        CCPoint anchor, int height, bool disableColor, bool p7, int p8, float p9)
    {
        if (g_locEnabled && !g_locInHook)
        {
            if (auto found = locFind(nullptr, text))
            {
                auto [cleanText, spans] = locParseColorTags(found->text);
                g_locInHook = true;
                bool ok = MultilineBitmapFont::initWithFont(
                    font, cleanText, scale, width, anchor, height, true, p7, p8, p9);
                g_locInHook = false;

                if (ok)
                {
                    locApplyMultilineContainerColors(this, found->text);
                    auto &st = g_locNodeStates[this];
                    st.appliedText = cleanText;
                    st.rawText = found->text;
                    locMarkContainerChildren(this);
                }
                return ok;
            }
        }
        return MultilineBitmapFont::initWithFont(
            font, text, scale, width, anchor, height, disableColor, p7, p8, p9);
    }
};
#endif

class $modify(CCLabelBMFont)
{
    bool initWithString(char const *str, char const *fntFile, float width, CCTextAlignment alignment, CCPoint imageOffset)
    {
        if (!CCLabelBMFont::initWithString(str, fntFile, width, alignment, imageOffset))
        {
            return false;
        }
        if (g_locEnabled && !g_locInHook && str)
        {
            if (!locIsUnder(this, "TextArea") && !locIsUnder(this, "MultilineBitmapFont"))
            {
                if (auto found = locFind(this, str))
                {
                    locApply(this, *found);
                }
            }
        }
        return true;
    }

    void setString(char const *newString, bool needUpdateLabel)
    {
        if (!g_locEnabled || !newString || g_locInHook)
        {
            CCLabelBMFont::setString(newString, needUpdateLabel);
            return;
        }

        if (locIsUnder(this, "TextArea") || locIsUnder(this, "MultilineBitmapFont"))
        {
            CCLabelBMFont::setString(newString, needUpdateLabel);
            return;
        }

        CCTextInputNode *inputNode = nullptr;
        if (locIsTextInputLabel(this, &inputNode) && inputNode)
        {
            std::string userText = inputNode->getString();
            if (!userText.empty() && static_cast<void *>(this) == static_cast<void *>(inputNode->m_textField))
            {
                CCLabelBMFont::setString(newString, needUpdateLabel);
                return;
            }
        }

        std::string incoming(newString);

        auto it = g_locNodeStates.find(this);
        if (it != g_locNodeStates.end() && it->second.appliedText == incoming)
        {
            CCLabelBMFont::setString(newString, needUpdateLabel);
            return;
        }

        if (auto found = locFind(this, incoming))
        {
            locApply(this, *found);
            return;
        }

        CCLabelBMFont::setString(newString, needUpdateLabel);
    }
};

class $modify(CCLabelTTF)
{
    void setString(char const *newString)
    {
        if (!g_locEnabled || !newString || g_locInHook)
        {
            CCLabelTTF::setString(newString);
            return;
        }

        CCTextInputNode *inputNode = nullptr;
        if (locIsTextInputLabel(this, &inputNode) && inputNode)
        {
            CCLabelTTF::setString(newString);
            return;
        }

        std::string incoming(newString);

        auto it = g_locNodeStates.find(this);
        if (it != g_locNodeStates.end() && it->second.appliedText == incoming)
        {
            CCLabelTTF::setString(newString);
            return;
        }

        if (auto found = locFind(this, incoming))
        {
            locApply(this, *found);
            return;
        }

        CCLabelTTF::setString(newString);
    }
};

class $modify(LocTextInputNode, CCTextInputNode) {
    bool init(float width, float height, char const* caption, char const* thonburi, int maxCharCount, char const* font) {
        std::string initialCaption = caption ? caption : "";
        std::optional<LocMatchResult> found;
        std::string cleanCaption = initialCaption;

        if (g_locEnabled && !g_locInHook && !initialCaption.empty()) {
            found = locFind(this, initialCaption);
            if (!found) {
                found = locFind(nullptr, initialCaption);
            }
            if (found) {
                cleanCaption = locParseColorTags(found->text).first;
            }
        }

        bool ok = CCTextInputNode::init(width, height, cleanCaption.c_str(), thonburi, maxCharCount, font);
        if (ok && found) {
            locApplyPlaceholderOnly(this, *found);
        }
        return ok;
    }
};

class $modify(CCDirector)
{
    void replaceScene(CCScene *scene)
    {
        CCDirector::replaceScene(scene);
        locOnSceneChanged();
    }

    void pushScene(CCScene *scene)
    {
        CCDirector::pushScene(scene);
        locOnSceneChanged();
    }

    void popScene()
    {
        CCDirector::popScene();
        locOnSceneChanged();
    }
};

class $modify(LocNode, CCNode)
{
    void cleanup()
    {
        g_locNodeStates.erase(this);
        g_locSpriteScaleMults.erase(this);
        g_locSpriteOrigSizes.erase(this);
        g_locButtonSwappedSprites.erase(this);
        g_locMenuItemTargetSizes.erase(this);
        CCNode::cleanup();
    }

    void onEnter()
    {
        CCNode::onEnter();
        if (!g_locEnabled)
            return;

        auto it = g_locNodeStates.find(this);
        if (it != g_locNodeStates.end() && !it->second.rawText.empty())
        {
            if (auto ta = typeinfo_cast<TextArea *>(this))
            {
                locApplyTextAreaColors(ta, it->second.rawText);
            }
            else if (auto mbf = typeinfo_cast<MultilineBitmapFont *>(this))
            {
                locApplyMultilineContainerColors(mbf, it->second.rawText);
            }
        }
    }

    void addChild(CCNode *child)
    {
        CCNode::addChild(child);
        if (!g_locEnabled || !child)
            return;

        if (g_locTexturesEnabled)
        {
            if (auto *spr = typeinfo_cast<CCSprite *>(child))
            {
                if (auto *tagObj = typeinfo_cast<CCString *>(spr->getUserObject("loc-orig-frame")))
                {
                    std::string key = locLowerCopy(tagObj->getCString());
                    if (auto it = g_locOrigFrameSizes.find(key); it != g_locOrigFrameSizes.end())
                    {
                        locSyncMenuItemSize(spr, it->second);
                    }
                }
            }
        }

        std::string id(getID());

        bool looksLikeLayer =
            id.find("Layer") != std::string::npos || id.find("Popup") != std::string::npos || typeinfo_cast<CCLayer *>(child) != nullptr || typeinfo_cast<FLAlertLayer *>(child) != nullptr;

        if (looksLikeLayer)
        {
            Ref<CCNode> safeChild = child;

            Loader::get()->queueInMainThread([safeChild]()
                                             {
                if (g_locEnabled && safeChild) {
                    locRecursive(safeChild);
                } });
        }
    }
};

$on_mod(Loaded)
{
    listenForSettingChanges<std::string>("language", [](std::string)
                                         {
        locReload();
        locScene(); });
}

$on_game(TexturesLoaded)
{
    locReload();
}

$on_game(TexturesUnloaded)
{
    locUnload();
}