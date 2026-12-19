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

        std::string expectedHash = "21418410bf455544f829c8c5ef1ae8232e650ce8f26c5b3dde680834212c5668";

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
    {2, "40a9b11d0ad1d2de9fb256f89b6f0f241ea4391662e61465805e3da63d3a8f77"},
    {3, "c85ade754fae33d3acf4b22853382bf42bef1c97be63076a804bf00cabdcc9f9"},
    {4, "e7ac23a306ebf10b7c334988f6b3e14d6ab57312e21339f79c966309e134735a"},
    {5, "a4d6c6faf925054ad3466805293efa369b1072df26b50417af6338fc09ea2e64"},
    {6, "aedd11106fda2b56294b2d802cd203ae6b82b71da40a54824d84ad2187a384a4"},
    {7, "e3dea95ce616f049353d4048f38feb743a7e4602091dc12b632c31937fb7784f"},
    {8, "97809861fcd56a600ee753e7a7dab58d7e2365b2eeb233b333fae0c6c6f67c83"},
    {9, "ccaa09c05af5808d5235ac666af1e00b58e4299121fe2ccb5dd8e5bece0e79ff"},
    {10, "34e8e96925225550701c8056c160b0be438d0a190f7ca2391b502bb2f0931e07"},
    {11, "9e466faffc11380d236e333ef57ccf66671deccf63a5cbd734f0d9ced45bc327"},
    {12, "f333780a16ed7739ac0394ad961867cddaa3b46a871124ce25f7d7d05e218655"},
    {13, "7f5264ca2d336be80636adcab81f2df22f2e495cae7ba97255d5b749a10ea720"},
    {14, "702bc957d852df84561e49c21fd5d74dcc4775afdaec486911d799bc2928be7b"},
    {15, "e9bc02770421ca7e41c787f282e3a0a8b349a0c78ae3d847975794a2d8711312"},
    {16, "a55b5a664ed56e8085f7588bc467c8562f295d950f9c0a9f387faff2502a7f52"},
    {17, "68a9694981e851682a2dee451b53e3365486c1e1c59cd1cb17788238ddbe1144"},
    {18, "2cf53443d7a30d2423c3b69238b6c292fabb0cc56b3da1be60a5737650087b57"},
    {19, "6c4b38efba0ef3dbd7610130fc001896dfbce87050978ed868422d89500dba81"},
    {20, "c0c9e7554a1c7fde35a26ed01ff4484eef5cbf8d0f6b8d3166f696650adc0e43"},
    {21, "0f95f73c72e885353b9709b9e298512491faecfceb4d7f8756aebef05b97795f"},
    {22, "b2942b6d99e3be6011e8d3855fa7bcec8c045e816ea4ca28da95510752aa265a"},
    {23, "500130f48b757305e1b167a08d8323818246c9a27631c126286b212cfe75a242"},
    {24, "efb4b01535effc45a34c85be060df02f645bf3fec4799da06bda15dd82bd73e9"},
    {3001, "0229c5a3792a9e28032e60f9971d8808244e61320d3a44aa65d1fb58b22c5d7e"},
    {5001, "b25a37281e632bf3a369f05298d8e2bc49c3d5b445a53f16c01795e59fa3d4b6"},
    {5002, "c9db9e016de3e95bfa37b7272ed9efbbdee6f00e1657ed3992ef810aea8501a2"},
    {5003, "2025625a20170e025cd0fc34c63cc054bd92da5cb0a6c09b711ea706bd69b77f"},
    {5004, "4f7be8d5e3aaa41ed010872d847e37a04acb423587c5d054a4b5a6eb97b67c6f"},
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
