using namespace geode::prelude;

#include <Geode/utils/crypto.hpp>
#include <unordered_map>
#include <fstream>
struct LevelData {
    std::string levelName;
    GJDifficulty difficulty = GJDifficulty::Normal;
    int stars = 0;
    int requiredCoins = 0;
    int audioTrack = 0;
};

static int g_levelsCount = 0;

#include <Geode/loader/Log.hpp>
static std::unordered_map<int, LevelData> loadLevels() {
    std::unordered_map<int, LevelData> levels;

    auto path = Mod::get()->getResourcesDir() / "levels.txt";

    std::ifstream hashFile(path.string(), std::ios::binary);
    if (hashFile.is_open()) {
        Sha256Hasher configHasher;
        std::array<char, 8192> buffer;
        while (hashFile.read(buffer.data(), buffer.size()) || hashFile.gcount() > 0) {
            configHasher.update(buffer.data(), static_cast<size_t>(hashFile.gcount()));
        }
        std::string currentHash = configHasher.finish().toString();

        std::string expectedHash = "0939d4040dc7a18861865a035c23c92a8da1ca16b51d1f3e02c1df8e9911438c";

        if (currentHash != expectedHash) {
            return levels;
        }
    }

    std::ifstream file(path.string());
    if (!file.is_open()) {
        log::error("Failed to open {}", path);
        return levels;
    }

    std::string line;
    int currentID = -1;
    bool inConfig = false;

    LevelData current;

    auto saveCurrent = [&]() {
        if (currentID != -1) {
            levels[currentID] = current;
        }
    };

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (line.empty())
            continue;

        if (line.front() == '[' && line.back() == ']') {
            saveCurrent();

            std::string section =
                line.substr(1, line.size() - 2);

            if (section == "Config") {
                currentID = -1;
                inConfig = true;
            }
            else {
                currentID = utils::numFromString<int>(section).unwrapOr(0);;
                inConfig = false;
                current = LevelData{};
            }

            continue;
        }

        auto pos = line.find('=');

        if (pos == std::string::npos)
            continue;

        std::string key = line.substr(0, pos);
        std::string value = line.substr(pos + 1);

        while (!key.empty() && key.front() == ' ')
            key.erase(key.begin());

        while (!key.empty() && key.back() == ' ')
            key.pop_back();

        while (!value.empty() && value.front() == ' ')
            value.erase(value.begin());

        while (!value.empty() && value.back() == ' ')
            value.pop_back();

        if (value.size() >= 2 &&
            value.front() == '"' &&
            value.back() == '"') {

            value = value.substr(1, value.size() - 2);
        }

        if (inConfig) {
            if (key == "levels") {
                g_levelsCount = utils::numFromString<int>(value).unwrapOr(0);
            }

            continue;
        }

        if (key == "m_levelName") {
            current.levelName = value;
        }

        else if (key == "m_difficulty") {
            if (value == "GJDifficulty::NA")
                current.difficulty = GJDifficulty::NA;
            else if (value == "GJDifficulty::Easy")
                current.difficulty = GJDifficulty::Easy;
            else if (value == "GJDifficulty::Normal")
                current.difficulty = GJDifficulty::Normal;
            else if (value == "GJDifficulty::Hard")
                current.difficulty = GJDifficulty::Hard;
            else if (value == "GJDifficulty::Harder")
                current.difficulty = GJDifficulty::Harder;
            else if (value == "GJDifficulty::Insane")
                current.difficulty = GJDifficulty::Insane;
            else if (value == "GJDifficulty::Demon")
                current.difficulty = GJDifficulty::Demon;
            else if (value == "GJDifficulty::DemonEasy")
                current.difficulty = GJDifficulty::DemonEasy;
            else if (value == "GJDifficulty::DemonMedium")
                current.difficulty = GJDifficulty::DemonMedium;
            else if (value == "GJDifficulty::DemonInsane")
                current.difficulty = GJDifficulty::DemonInsane;
            else if (value == "GJDifficulty::DemonExtreme")
                current.difficulty = GJDifficulty::DemonExtreme;
        }

        else if (key == "m_stars") {
            current.stars = utils::numFromString<int>(value).unwrapOr(0);;
        }

        else if (key == "m_requiredCoins") {
            current.requiredCoins = utils::numFromString<int>(value).unwrapOr(0);;
        }

        else if (key == "m_audioTrack") {
            current.audioTrack = utils::numFromString<int>(value).unwrapOr(0);;
        }
    }

    saveCurrent();

    return levels;
}

static const std::unordered_map<int, std::string> g_levelHashes = {
    {1, "6c699c18015f73c331eb7a15480355432ef2e5e0264603a6941ffe40bced17a6"},
    {2, "40A9B11D0AD1D2DE9FB256F89B6F0F241EA4391662E61465805E3DA63D3A8F77"},
    {3, "C85ADE754FAE33D3ACF4B22853382BF42BEF1C97BE63076A804BF00CABDCC9F9"},
    {4, "E7AC23A306EBF10B7C334988F6B3E14D6AB57312E21339F79C966309E134735A"},
    {5, "A4D6C6FAF925054AD3466805293EFA369B1072DF26B50417AF6338FC09EA2E64"},
    {6, "AEDD11106FDA2B56294B2D802CD203AE6B82B71DA40A54824D84AD2187A384A4"},
    {7, "E3DEA95CE616F049353D4048F38FEB743A7E4602091DC12B632C31937FB7784F"},
    {8, "97809861FCD56A600EE753E7A7DAB58D7E2365B2EEB233B333FAE0C6C6F67C83"},
    {9, "CCAA09C05AF5808D5235AC666AF1E00B58E4299121FE2CCB5DD8E5BECE0E79FF"},
    {10, "34E8E96925225550701C8056C160B0BE438D0A190F7CA2391B502BB2F0931E07"},
    {11, "9E466FAFFC11380D236E333EF57CCF66671DECCF63A5CBD734F0D9CED45BC327"},
    {12, "F333780A16ED7739AC0394AD961867CDDAA3B46A871124CE25F7D7D05E218655"},
    {13, "7F5264CA2D336BE80636ADCAB81F2DF22F2E495CAE7BA97255D5B749A10EA720"},
    {14, "702BC957D852DF84561E49C21FD5D74DCC4775AFDAEC486911D799BC2928BE7B"},
    {15, "E9BC02770421CA7E41C787F282E3A0A8B349A0C78AE3D847975794A2D8711312"},
    {16, "A55B5A664ED56E8085F7588BC467C8562F295D950F9C0A9F387FAFF2502A7F52"},
    {17, "68A9694981E851682A2DEE451B53E3365486C1E1C59CD1CB17788238DDBE1144"},
    {18, "2CF53443D7A30D2423C3B69238B6C292FABB0CC56B3DA1BE60A5737650087B57"},
    {19, "6C4B38EFBA0EF3DBD7610130FC001896DFBCE87050978ED868422D89500DBA81"},
    {20, "C0C9E7554A1C7FDE35A26ED01FF4484EEF5CBF8D0F6B8D3166F696650ADC0E43"},
    {21, "0F95F73C72E885353B9709B9E298512491FAECFCEB4D7F8756AEBEF05B97795F"},
    {22, "B2942B6D99E3BE6011E8D3855FA7BCEC8C045E816EA4CA28DA95510752AA265A"},
    {23, "500130F48B757305E1B167A08D8323818246C9A27631C126286B212CFE75A242"},
    {24, "EFB4B01535EFFC45A34C85BE060DF02F645BF3FEC4799DA06BDA15DD82BD73E9"},
    {3001, "0229C5A3792A9E28032E60F9971D8808244E61320D3A44AA65D1FB58B22C5D7E"},
    {5001, "B25A37281E632BF3A369F05298D8E2BC49C3D5B445A53F16C01795E59FA3D4B6"},
    {5002, "C9DB9E016DE3E95BFA37B7272ED9EFBBDEE6F00E1657ED3992EF810AEA8501A2"},
    {5003, "2025625A20170E025CD0FC34C63CC054BD92DA5CB0A6C09B711EA706BD69B77F"},
    {5004, "4F7BE8D5E3AAA41ED010872D847E37A04ACB423587C5D054A4B5A6EB97B67C6F"},
};

static bool verifyCustomLevel(int levelID) {
    auto it = g_levelHashes.find(levelID);

    if (it == g_levelHashes.end()) {
        log::error("No hash registered for level {}", levelID);
        return false;
    }

    auto file = Mod::get()->getResourcesDir() / "levels" / fmt::format("{}.txt", levelID);

    std::ifstream stream(file.string(), std::ios::binary);

    if (!stream.is_open()) {
        log::error("Failed to open level: {}", file);
        return false;
    }

    Sha256Hasher hasher;

    std::array<char, 8192> buffer;

    while (stream.read(buffer.data(), buffer.size()) ||
           stream.gcount() > 0) {
        hasher.update(
            buffer.data(),
            static_cast<size_t>(stream.gcount())
        );
    }

    auto hash = hasher.finish();

    std::string calculatedHash = hash.toString();

    std::string expectedHash = it->second;

    std::transform(
        expectedHash.begin(),
        expectedHash.end(),
        expectedHash.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    if (calculatedHash != expectedHash) {
        log::error("Level {} integrity check failed", levelID);
        log::debug("Level {}: expected={}, calculated={}", levelID, expectedHash, calculatedHash);

        return false;
    }

    return true;
}

#include <Geode/modify/LevelTools.hpp>
class $modify(LevelTools) {
    static bool verifyLevelIntegrity(std::string verifyString, int levelID) {
        return verifyCustomLevel(levelID);
    }

    #ifndef GEODE_IS_IOS
    static GJGameLevel* getLevel(int levelID, bool loaded) {
        auto level = LevelTools::getLevel(levelID, loaded);

        static auto levels = loadLevels();
        auto it = levels.find(levelID);
        if (it == levels.end()) return level;

        auto& data = it->second;
        level->m_levelID = levelID;
        level->m_levelType = GJLevelType::Main;
        level->m_levelName = data.levelName;
        level->m_difficulty = data.difficulty;
        level->m_stars = data.stars;
        level->m_requiredCoins = data.requiredCoins;
        level->m_audioTrack = data.audioTrack;

        return level;
    }
    #endif

static std::string getAudioFileName(int id) {
        if (id == 17500) {
            return (Mod::get()->getResourcesDir() / fmt::format("{}.mp3", "UltimateDestruction")).string();
        }

        if (id == 17501) {
            return (Mod::get()->getResourcesDir() / fmt::format("{}.mp3", "Active")).string();
        }

        return LevelTools::getAudioFileName(id);
    }

    static std::string getAudioTitle(int id) {
        if (id == 17500) return "Ultimate Destruction";
        if (id == 17501) return "Active";
        return LevelTools::getAudioTitle(id);
    }

    static SongInfoObject* getSongObject(int id) {
        if (id == 17500 || id == 17501) {
            auto song = SongInfoObject::create(id, getAudioTitle(id), id == 17500 ? "TMM43" : "Unknown", 0, 0.f, "", 0, "", false, 0, 0);
            return song;
        }

        return LevelTools::getSongObject(id);
    }
};

#ifdef GEODE_IS_IOS
#include <Geode/modify/GameLevelManager.hpp>
class $modify(GameLevelManager) {
    GJGameLevel* getMainLevel(int levelID, bool dontGetLevelString) {
        auto level = GameLevelManager::getMainLevel(levelID, dontGetLevelString);

        static auto levels = loadLevels();
        auto it = levels.find(levelID);
        if (it != levels.end() && level) {
            auto& data = it->second;
            level->m_levelID = levelID;
            level->m_levelType = GJLevelType::Main;
            level->m_levelName = data.levelName;
            level->m_difficulty = data.difficulty;
            level->m_stars = data.stars;
            level->m_requiredCoins = data.requiredCoins;
            level->m_audioTrack = data.audioTrack;
        }
        return level;
    }
};
#endif

#include <vector>
#include <algorithm>
#include <Geode/modify/LevelSelectLayer.hpp>
class $modify(LevelSelectLayer) {
    bool init(int page) {
        static auto levels = loadLevels();

        std::vector<int> levelIDs;
        levelIDs.reserve(levels.size());
        for (auto const& [id, data] : levels) {
            levelIDs.push_back(id);
        }
        std::sort(levelIDs.begin(), levelIDs.end());

        int targetPage = page;
        auto foundIt = std::find(levelIDs.begin(), levelIDs.end(), page + 1);
        if (foundIt != levelIDs.end()) {
            targetPage = static_cast<int>(std::distance(levelIDs.begin(), foundIt));
        }

        if (!LevelSelectLayer::init(targetPage))
            return false;

        m_scrollLayer->m_dynamicObjects->removeAllObjects();

        auto dotsArray = CCArrayExt<CCSprite*>(m_scrollLayer->m_dots);
        for (CCSprite* dot : dotsArray) {
            dot->removeFromParent();
        }
        m_scrollLayer->m_dots->removeAllObjects();

        for (int id : levelIDs) {
            auto level = GameLevelManager::get()->getMainLevel(id, true);
            if (level) {
                m_scrollLayer->m_dynamicObjects->addObject(level);
            }
        }

        auto comingSoon = GJGameLevel::create();
        comingSoon->m_levelID = -1;

        auto theTower = GJGameLevel::create();
        theTower->m_levelID = -2;

        m_scrollLayer->m_dynamicObjects->addObject(comingSoon);
        m_scrollLayer->m_dynamicObjects->addObject(theTower);

        auto batchNode = CCSpriteBatchNode::create("smallDot.png", 29);
        m_scrollLayer->addChild(batchNode, 5);

        for (int i = 0; i < m_scrollLayer->m_dynamicObjects->count(); i++) {
            auto sprite = CCSprite::create("smallDot.png");
            batchNode->addChild(sprite);
            m_scrollLayer->m_dots->addObject(sprite);
        }

        m_scrollLayer->updateDots(0.f);
        m_scrollLayer->updatePages();
        m_scrollLayer->repositionPagesLooped();
        m_scrollLayer->instantMoveToPage(targetPage);

        return true;
    }

    ccColor3B colorForPage(int page) {
        switch (page) {
            case 22:
                return GameManager::sharedState()->colorForIdx(10);

            case 23:
                return GameManager::sharedState()->colorForIdx(9);

            case 24:
                return GameManager::sharedState()->colorForIdx(1);

            case 25:
                return GameManager::sharedState()->colorForIdx(1);
        }

        return LevelSelectLayer::colorForPage(page);
    }
};

#include <Geode/modify/LocalLevelManager.hpp>
class $modify(LocalLevelManager) {
    std::string getMainLevelString(int id) {
        asp::fs::Path file = Mod::get()->getResourcesDir() / "levels" / fmt::format("{}.txt", id);

        std::ifstream stream(file.string(), std::ios::binary);

        if (!stream.is_open()) {
            return LocalLevelManager::getMainLevelString(id);
        }

        std::stringstream buffer;
        buffer << stream.rdbuf();
        std::string content = buffer.str();

        content.erase(std::remove(content.begin(), content.end(), '\r'), content.end());

        return std::string(content.c_str());
    }
};

#include <Geode/modify/AchievementManager.hpp>
class $modify(AchievementManager) {
    void addManualAchievements() {
        AchievementManager::addManualAchievements();
        auto color88_name = fmt::format("color_{}_001.png", 88);
        auto player486_name = fmt::format("player_{}_001.png", 486);
        auto color55_name = fmt::format("color_{}_001.png", 55);
        auto player487_name = fmt::format("player_{}_001.png", 487);

        #ifndef GEODE_IS_IOS
        this->addAchievement(
            "geometry.ach.ultimate.struction",
            "Ultimate Struction",
            "Complete 'Ultimate Destruction' in Practice mode",
            "Complete 'Ultimate Destruction' in Practice mode",
            color88_name,
            0
        );

        this->addAchievement(
            "geometry.ach.ultimate.destruction",
            "Ultimate Destruction",
            "Complete 'Ultimate Destruction' in Normal mode",
            "Complete 'Ultimate Destruction' in Normal mode",
            player486_name,
            0
        );

        this->addAchievement(
            "geometry.ach.active.inactive",
            "Inactive",
            "Complete 'Active' in Practice mode",
            "Complete 'Active' in Practice mode",
            color55_name,
            0
        );

        this->addAchievement(
            "geometry.ach.active",
            "Active",
            "Complete 'Active' in Normal mode",
            "Complete 'Active' in Normal mode",
            player487_name,
            0
        );
#endif
    }
};

#include <Geode/binding/GameManager.hpp>
#include <Geode/modify/PlayLayer.hpp>
class $modify(PlayLayer) {
    void levelComplete() {
        PlayLayer::levelComplete();

        if (!m_level) return;

        if (m_level->m_levelID == 23) {
            if (m_isPracticeMode) {
                if (!AchievementManager::sharedState()->isAchievementEarned("geometry.ach.ultimate.struction")) {
                    AchievementManager::sharedState()->reportAchievementWithID("geometry.ach.ultimate.struction", 100, false);
                    #if defined(GEODE_IS_MACOS) || defined(GEODE_IS_IOS)
                        GameManager::sharedState()->m_valueKeeper->setObject(CCString::create("1"), "c0_88");
                    #else
                        GameManager::sharedState()->unlockColor(88, UnlockType::Col1);
                    #endif
                }
            } else {
                if (!AchievementManager::sharedState()->isAchievementEarned("geometry.ach.ultimate.destruction")) {
                    AchievementManager::sharedState()->reportAchievementWithID("geometry.ach.ultimate.destruction", 100, false);
                    #if defined(GEODE_IS_MACOS) || defined(GEODE_IS_IOS)
                        GameManager::sharedState()->m_valueKeeper->setObject(CCString::create("1"), "i_486");
                    #else
                        GameManager::sharedState()->unlockIcon(486, IconType::Cube);
                    #endif
                }
            }
        }
        else if (m_level->m_levelID == 24) {
            if (m_isPracticeMode) {
                if (!AchievementManager::sharedState()->isAchievementEarned("geometry.ach.active.inactive")) {
                    AchievementManager::sharedState()->reportAchievementWithID("geometry.ach.active.inactive", 100, false);
                    #if defined(GEODE_IS_MACOS) || defined(GEODE_IS_IOS)
                        GameManager::sharedState()->m_valueKeeper->setObject(CCString::create("1"), "c0_55");
                    #else
                        GameManager::sharedState()->unlockColor(55, UnlockType::Col1);
                    #endif
                }
            } else {
                if (!AchievementManager::sharedState()->isAchievementEarned("geometry.ach.active")) {
                    AchievementManager::sharedState()->reportAchievementWithID("geometry.ach.active", 100, false);
                    #if defined(GEODE_IS_MACOS) || defined(GEODE_IS_IOS)
                        GameManager::sharedState()->m_valueKeeper->setObject(CCString::create("1"), "i_487");
                    #else
                        GameManager::sharedState()->unlockIcon(487, IconType::Cube);
                    #endif
                }
            }
        }
    }
};