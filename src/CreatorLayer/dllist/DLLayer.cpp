using namespace geode::prelude;

#include "DLLayer.hpp"
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/utils/web.hpp>
struct DemonListEntry {
    int rank = 0;
    std::string previewUrl;
    std::string videoUrl;
    std::string creator;
    std::string verifier;
    std::string name;
    std::string points;
};

static std::unordered_map<int, DemonListEntry> g_demonListMap;
static std::unordered_map<std::string, Ref<CCTexture2D>> g_previewCache;
static std::unordered_set<std::string> g_loadingPreviews;
static async::TaskHolder<web::WebResponse> g_demonListTask;
static std::vector<std::string> g_orderedIds;
static constexpr int kDemonListPageSize = 10;

static std::string demonListIdsForPage(int page) {
    std::string joined;
    int start = page * kDemonListPageSize;
    if (start < 0 || start >= static_cast<int>(g_orderedIds.size())) {
        return joined;
    }
    int end = std::min(start + kDemonListPageSize, static_cast<int>(g_orderedIds.size()));
    for (int i = start; i < end; ++i) {
        if (!joined.empty()) joined += ",";
        joined += g_orderedIds[i];
    }
    return joined;
}

static void styleDemonList(GJListLayer* list) {
    if (!list) return;

    if (auto headerLabel = list->getChildByType<CCLabelBMFont*>(0)) {
        headerLabel->setString("Демон-лист");
    }

    auto grayShader = CCShaderCache::sharedShaderCache()->programForKey("ShaderPositionTextureGrayscale");
    for (auto child : CCArrayExt<CCNode*>(list->getChildren())) {
        if (auto spr = typeinfo_cast<CCSprite*>(child)) {
            if (grayShader) {
                spr->setShaderProgram(grayShader);
            }
            spr->setColor({220, 60, 70});
        }
    }
}

static void applyPreviewToCell(LevelCell* cell, CCTexture2D* tex, std::string const& videoUrl = "") {
    if (!cell || !cell->m_mainLayer || !tex) return;

    if (auto oldPreview = cell->m_mainLayer->getChildByID("demonlist-preview-clip"_spr)) {
        oldPreview->removeFromParent();
    }
    if (auto oldMenu = cell->m_mainLayer->getChildByID("demonlist-watch-menu"_spr)) {
        oldMenu->removeFromParent();
    }

    CCSize cellSize = cell->m_mainLayer->getContentSize();
    float previewWidth = std::max(160.f, cellSize.width * 0.42f);
    float left = cellSize.width - previewWidth;

    auto stencil = CCDrawNode::create();
    CCPoint rect[4] = {
        {left, 1.f},
        {cellSize.width - 1.f, 1.f},
        {cellSize.width - 1.f, cellSize.height - 1.f},
        {left, cellSize.height - 1.f}
    };
    ccColor4F white = {1.f, 1.f, 1.f, 1.f};
    stencil->drawPolygon(rect, 4, white, 0, white);

    auto clip = CCClippingNode::create(stencil);
    clip->setID("demonlist-preview-clip"_spr);
    clip->setZOrder(-1);

    auto spr = CCSprite::createWithTexture(tex);
    if (spr) {
        float scaleX = previewWidth / spr->getContentWidth();
        float scaleY = cellSize.height / spr->getContentHeight();
        spr->setScale(std::max(scaleX, scaleY));
        spr->setPosition({left + previewWidth * 0.5f, cellSize.height * 0.5f});
        spr->setOpacity(255);
        clip->addChild(spr);
    }

    auto fade = CCLayerGradient::create(
        {0, 0, 0, 200},
        {0, 0, 0, 0},
        {1.f, 0.f}
    );
    fade->setContentSize({previewWidth * 0.35f, cellSize.height});
    fade->setPosition({left, 0.f});
    clip->addChild(fade);

    cell->m_mainLayer->addChild(clip);

    if (!videoUrl.empty()) {
        auto btnSpr = ButtonSprite::create("СМОТРЕТЬ", "goldFont.fnt", "GJ_button_01.png", 0.55f);
        if (btnSpr) {
            auto btn = CCMenuItemExt::createSpriteExtra(btnSpr, [videoUrl](CCObject*) {
                web::openLinkInBrowser(videoUrl);
            });
            btn->setID("demonlist-watch-btn"_spr);
            btn->setScale(0.7f);

            auto menu = CCMenu::createWithItem(btn);
            menu->setID("demonlist-watch-menu"_spr);
            menu->setPosition({0.f, 0.f});
            menu->setZOrder(20);
            btn->setPosition({
                left + previewWidth * 0.5f,
                18.f
            });
            cell->m_mainLayer->addChild(menu);
        }
    }
}

static void loadPreviewForCell(LevelCell* cell, std::string const& url, std::string const& videoUrl = "") {
    if (!cell || url.empty()) return;

    if (auto it = g_previewCache.find(url); it != g_previewCache.end() && it->second) {
        applyPreviewToCell(cell, it->second, videoUrl);
        return;
    }

    if (g_loadingPreviews.contains(url)) return;
    g_loadingPreviews.insert(url);

    auto req = web::WebRequest();
    req.userAgent("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36");
    req.header("Accept", "image/avif,image/webp,image/apng,image/*,*/*;q=0.8");
    req.header("Accept-Encoding", "identity");
    req.timeout(asp::Duration(12, 0));

    async::spawn(
        req.get(url),
        [cellRef = Ref(cell), url, videoUrl](web::WebResponse res) {
            Loader::get()->queueInMainThread([cellRef, url, videoUrl, res = std::move(res)]() mutable {
                g_loadingPreviews.erase(url);

                if (!res.ok()) {
                    log::warn("[Demonlist] preview fail {}: HTTP {}", url, res.code());
                    return;
                }
                auto const& data = res.data();
                if (data.empty()) return;

                auto img = new CCImage();
                if (img->initWithImageData(const_cast<uint8_t*>(data.data()), data.size())) {
                    auto tex = new CCTexture2D();
                    if (tex->initWithImage(img)) {
                        g_previewCache[url] = tex;
                        tex->release();
                        if (cellRef && cellRef->getParent()) {
                            applyPreviewToCell(cellRef, g_previewCache[url], videoUrl);
                        }
                    } else {
                        tex->release();
                    }
                }
                img->release();
            });
        }
    );
}

class $modify(LevelBrowserLayer) {
    void loadPage(GJSearchObject* search) {
        if (typeinfo_cast<DLLayer*>(this) && search && !g_orderedIds.empty()) {
            int page = search->m_page;
            auto joined = demonListIdsForPage(page);
            if (!joined.empty()) {
                auto pageSearch = GJSearchObject::create(SearchType::Type19, joined);
                pageSearch->m_page = 0;
                LevelBrowserLayer::loadPage(pageSearch);
                return;
            }
        }
        LevelBrowserLayer::loadPage(search);
    }

    void setupLevelBrowser(CCArray* items) {
        if (typeinfo_cast<DLLayer*>(this) && items && items->count() > 1) {
            std::vector<Ref<GJGameLevel>> sorted;
            sorted.reserve(items->count());
            for (auto level : CCArrayExt<GJGameLevel*>(items)) {
                if (level) sorted.push_back(level);
            }
            std::sort(sorted.begin(), sorted.end(), [](Ref<GJGameLevel> const& a, Ref<GJGameLevel> const& b) {
                int ra = 999999;
                int rb = 999999;
                if (auto it = g_demonListMap.find(a->m_levelID); it != g_demonListMap.end()) {
                    ra = it->second.rank;
                }
                if (auto it = g_demonListMap.find(b->m_levelID); it != g_demonListMap.end()) {
                    rb = it->second.rank;
                }
                if (ra != rb) return ra < rb;
                return a->m_levelID < b->m_levelID;
            });
            items->removeAllObjects();
            for (auto const& level : sorted) {
                items->addObject(level);
            }
        }

        LevelBrowserLayer::setupLevelBrowser(items);

        if (typeinfo_cast<DLLayer*>(this)) {
            styleDemonList(this->getChildByType<GJListLayer*>(0));
        }
    }
};

class $modify(LevelCell) {
    void loadFromLevel(GJGameLevel* level) {
        LevelCell::loadFromLevel(level);

        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || !scene->getChildByType<DLLayer*>(0)) return;
        if (!level || !m_mainLayer) return;

        auto it = g_demonListMap.find(level->m_levelID);
        if (it == g_demonListMap.end()) return;

        auto const& entry = it->second;
        int rank = entry.rank;

        level->m_stars = 10;
        level->m_demon = true;
        level->m_demonDifficulty = 6;
        level->m_difficulty = GJDifficulty::Demon;
        level->m_autoLevel = false;

        if (auto oldRank = m_mainLayer->getChildByID("demonlist-rank"_spr)) oldRank->removeFromParent();

        if (auto title = typeinfo_cast<CCLabelBMFont*>(m_mainLayer->getChildByID("level-name"))) {
            auto rankLabel = CCLabelBMFont::create(fmt::format("#{}", rank).c_str(), "goldFont.fnt");
            rankLabel->setScale(0.65f);
            rankLabel->setAnchorPoint({0.f, 0.5f});
            rankLabel->setPosition({title->getPositionX(), title->getPositionY()});
            rankLabel->setID("demonlist-rank"_spr);

            if (rank == 1) rankLabel->setColor({255, 215, 0});
            else if (rank == 2) rankLabel->setColor({210, 220, 230});
            else if (rank == 3) rankLabel->setColor({205, 127, 50});
            else rankLabel->setColor({255, 255, 255});

            m_mainLayer->addChild(rankLabel);
            title->setPositionX(title->getPositionX() + rankLabel->getScaledContentWidth() + 6.f);
        }

        if (!entry.creator.empty()) {
            if (auto creatorLabel = typeinfo_cast<CCLabelBMFont*>(m_mainLayer->getChildByID("creator-name"))) {
                creatorLabel->setString(fmt::format("by {}", entry.creator).c_str());
            }
        }

        if (auto oldVerifier = m_mainLayer->getChildByID("demonlist-verifier"_spr)) {
            oldVerifier->removeFromParent();
        }
        if (!entry.verifier.empty()) {
            auto verifierLabel = CCLabelBMFont::create(
                fmt::format("Verifier: {}", entry.verifier).c_str(),
                "bigFont.fnt"
            );
            verifierLabel->setScale(0.28f);
            verifierLabel->setAnchorPoint({0.f, 0.5f});
            verifierLabel->setColor({180, 220, 255});
            verifierLabel->setID("demonlist-verifier"_spr);

            float vx = 10.f;
            float vy = 12.f;
            if (auto creatorLabel = m_mainLayer->getChildByID("creator-name")) {
                vx = creatorLabel->getPositionX();
                vy = creatorLabel->getPositionY() - 14.f;
            }
            verifierLabel->setPosition({vx, vy});
            m_mainLayer->addChild(verifierLabel);
        }

        if (!entry.previewUrl.empty()) {
            loadPreviewForCell(this, entry.previewUrl, entry.videoUrl);
        }
    }
};

static void fetchDemonListFromServer(DLLayer* layer) {
    if (!layer) return;

    std::string url = "https://www.rusdash.com/dllist/api.php?action=levels&list=demon";

    auto req = web::WebRequest();
    req.userAgent("");
    req.header("Accept-Encoding", "identity");
    req.timeout(asp::Duration(15, 0));

    g_demonListTask.spawn(
        req.get(url),
        [layerRef = Ref(layer)](web::WebResponse res) {
            Loader::get()->queueInMainThread([layerRef, res = std::move(res)]() mutable {
                if (!layerRef || !layerRef->getParent()) return;
                if (!res.ok()) {
                    log::warn("fetch failed: HTTP {}", res.code());
                    return;
                }

                auto jsonRes = res.json();
                if (!jsonRes) {
                    log::warn("JSON parse failed (body size {})", res.data().size());
                    return;
                }

                auto json = jsonRes.unwrap();
                auto levelsRes = json["levels"].asArray();
                if (!levelsRes) {
                    log::warn("no levels array in response");
                    return;
                }

                g_demonListMap.clear();
                g_orderedIds.clear();

                auto const& arr = levelsRes.unwrap();
                for (size_t i = 0; i < arr.size(); ++i) {
                    auto const& obj = arr[i];
                    int levelId = obj["id"].asInt().unwrapOr(0);
                    if (levelId <= 0) {
                        auto idStr = obj["id"].asString().unwrapOr("");
                        try { levelId = std::stoi(idStr); } catch (...) { levelId = 0; }
                    }
                    if (levelId <= 0) continue;

                    int rank = obj["rank"].asInt().unwrapOr(static_cast<int>(i + 1));
                    std::string thumb = obj["image"].asString().unwrapOr("");
                    std::string video = obj["video"].asString().unwrapOr("");
                    std::string creator = obj["creator"].asString().unwrapOr("");
                    std::string verifier = obj["verifier"].asString().unwrapOr("");
                    std::string name = obj["name"].asString().unwrapOr("");
                    std::string points = obj["points"].asString().unwrapOr("");

                    g_demonListMap[levelId] = DemonListEntry{
                        rank, thumb, video, creator, verifier, name, points
                    };
                    g_orderedIds.push_back(std::to_string(levelId));
                }

                log::info("loaded {} levels from API ({} pages)", g_orderedIds.size(),
                    (g_orderedIds.empty() ? 0 : (static_cast<int>(g_orderedIds.size()) + kDemonListPageSize - 1) / kDemonListPageSize));

                if (!g_orderedIds.empty()) {
                    // Page 0 first; further pages go through loadPage hook
                    auto newSearch = GJSearchObject::create(SearchType::Type19, demonListIdsForPage(0));
                    newSearch->m_page = 0;
                    layerRef->loadPage(newSearch);
                }
            });
        }
    );
}

bool DLLayer::init(GJSearchObject* search) {
    if (!LevelBrowserLayer::init(search)) return false;

    this->setKeypadEnabled(true);

    if (auto oldBg = this->getChildByType<CCSprite*>(0)) {
        oldBg->setColor({80, 80, 80});
    }

    styleDemonList(this->getChildByType<GJListLayer*>(0));

    std::time_t now = std::time(nullptr);
    std::tm local{};

    if (Mod::get()->getSettingValue<bool>("winter-snow") &&
    #if defined(_WIN32)
        localtime_s(&local, &now) == 0 &&
    #else
        localtime_r(&now, &local) != nullptr &&
    #endif
    (local.tm_mon == 11 || local.tm_mon == 0 || local.tm_mon == 1)) {
        auto* snow = CCParticleSnow::createWithTotalParticles(700);
        snow->setID("snow");

        this->addChild(snow, 999);
    }

    fetchDemonListFromServer(this);

    return true;
}

DLLayer* DLLayer::create() {
    auto search = GJSearchObject::create(SearchType::Type19, "0");
    search->m_page = 0;

    auto ret = new DLLayer();

    if (ret && ret->init(search)) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

CCScene* DLLayer::scene() {
    auto scene = CCScene::create();
    scene->addChild(DLLayer::create());

    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));

    return scene;
}

void DLLayer::onClose(CCObject* sender) {
    this->setKeypadEnabled(false);
    CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, CreatorLayer::scene()));
}

void DLLayer::keyBackClicked() {
    this->onClose(nullptr);
}