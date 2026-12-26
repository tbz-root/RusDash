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

        std::string expectedHash = "2b89afe6faaf350df56ba9998de7021f9c75bd3c51fc95e793b8405e3f230a30";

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
    {1, "baac8024b41f90e5d08e519f4b51b423e2038853aecb3ce59c6e428d1b49af12"},
    {2, "f63f13d67eaee6a48d5091bc9eb3452012da0ffcd5935c0091a8b09eace76c36"},
    {3, "9a62980b5bdab51be598a167194e1590aa98d579c95726815a880b8456e72514"},
    {4, "3e7b86657afea48402a95e92db874d57e3fd5d117fc4e351a4efcfbb66d79578"},
    {5, "587a6f5b7343280ddb0f6a9d499b227e9515019a78fdd309d3fc1b4714ca81e0"},
    {6, "454024d034a256da8053a680d31b3eb276c4c0ade7d41d7dcc859ca68ba5f353"},
    {7, "2d563e48bea58c119677170869e0c3e1993869119860286d4affe5f361881e3e"},
    {8, "40692f43b3ca70f762486e25feecc4acd9a77798b9ff69f958d40bf1b81e6860"},
    {9, "18f9aeacfa4ff2cd93bc476ac66b5eeff8a9e837bd2f3d7f50f8dcce66de5bd0"},
    {10, "b3ecd3453fd29fbed349c9fc24569ce8d121be5fd04496effb0ad67167738f75"},
    {11, "29823eb793dba21d04438a3b86dae8e48a87175567300eb4aff5781ff3ec6dba"},
    {12, "967aabd790174a69e08d2d20b36238d7d8e7a28e843b4fa7196dfe393dcc2bfa"},
    {13, "911c5f96e2932594e9731b08e35d8be281fb8a64e222b25741d3caccf49a28f4"},
    {14, "07e7533705f2301dcbfed988fac597f3891cc1c2cb1cb9e6af3a8ac534d5f4e2"},
    {15, "ba0ef34b0a16d48c624b96a4c4e15858ee9b42ee700e8c541813dbd6e6e9463b"},
    {16, "c36bb3a029be1cce8524df3800e6846d9f275c5a92953f48483587a6df10b9f6"},
    {17, "f4afaeb1cbdbe70f0d1d1a66e705a5f15784bb51835bc3ef59a476f06a953565"},
    {18, "28ce1f70966d5cca3044f5c711d3a30404f0e97d040ed9d22353492198b645b3"},
    {19, "3b1554aa43245f82505e3ec06024bfe8a58859b01266a5fb7f432c78e6d89c56"},
    {20, "3084f80e992a7420b2292e0e7b8e1bb294d60993d98d3ef7d39088ed87f43679"},
    {21, "6277e571240d628ef87624104f2b3664c0dfa98cbf8865dd4ebc1abee65b9707"},
    {22, "b2942b6d99e3be6011e8d3855fa7bcec8c045e816ea4ca28da95510752aa265a"},
    {23, "500130f48b757305e1b167a08d8323818246c9a27631c126286b212cfe75a242"},
    {24, "efb4b01535effc45a34c85be060df02f645bf3fec4799da06bda15dd82bd73e9"},
    {3001, "cb33607dbba041be4d840aa90b5041e7ccad457d78fedb0edef516cf6653a8fd"},
    {5001, "af3db73ed622a3859b8e39fa11c5c32c92779ba58754584abcd75af9306f3357"},
    {5002, "df976ae3b163efdce3405a62568627401a2cfd3e688ef5f377881f07fb7d34a7"},
    {5003, "364a566600b03a91f07c01f3e5719b9eda09d11b5258c914e18e9fd8387d20ed"},
    {5004, "4f7be8d5e3aaa41ed010872d847e37a04acb423587c5d054a4b5a6eb97b67c6f"},
    {17500, "95f8d3c47b209b65cd51e54164324c0c24115421e23a644eb960e6aa07944236"},
    {17501, "dda772ec51cebd8e5cd289ab408441e02a94a4a81d03693e73984c60c196466b"},
};

static bool verifyCustomLevel(int levelID) {
    auto it = g_levelHashes.find(levelID);

    if (it == g_levelHashes.end()) {
        log::error("No hash registered for level {}", levelID);
        return false;
    }

    auto file = Mod::get()->getResourcesDir() / fmt::format("{}.txt", levelID);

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

    #if !defined(GEODE_IS_IOS)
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
    #endif
};

#include <Geode/modify/LocalLevelManager.hpp>
class $modify(LocalLevelManager) {
    std::string getMainLevelString(int id) {
        asp::fs::Path file = Mod::get()->getResourcesDir() / fmt::format("{}.txt", id);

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