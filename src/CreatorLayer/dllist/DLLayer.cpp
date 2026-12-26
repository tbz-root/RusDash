using namespace geode::prelude;

#include "DLLayer.hpp"
#include "../../hpp/rd_net.hpp"
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/LevelCell.hpp>
#include <Geode/utils/web.hpp>

struct DemonListEntry {
    int rank = 0;
    std::string previewUrl;
};

static std::unordered_map<int, DemonListEntry> g_demonListMap;
static std::unordered_map<std::string, Ref<CCTexture2D>> g_previewCache;
static std::unordered_set<std::string> g_loadingPreviews;
static async::TaskHolder<web::WebResponse> g_demonListTask;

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

static void applyPreviewToCell(LevelCell* cell, CCTexture2D* tex) {
    if (!cell || !cell->m_mainLayer || !tex) return;

    if (auto oldPreview = cell->m_mainLayer->getChildByID("demonlist-preview-clip"_spr)) {
        oldPreview->removeFromParent();
    }

    CCSize cellSize = cell->m_mainLayer->getContentSize();
    float previewWidth = 140.f;

    auto stencil = CCDrawNode::create();
    CCPoint rect[4] = {
        {cellSize.width - previewWidth, 1.f},
        {cellSize.width - 1.f, 1.f},
        {cellSize.width - 1.f, cellSize.height - 1.f},
        {cellSize.width - previewWidth, cellSize.height - 1.f}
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
        spr->setPosition({cellSize.width - previewWidth * 0.5f, cellSize.height * 0.5f});
        spr->setOpacity(170);
        clip->addChild(spr);
    }

    auto fade = CCLayerGradient::create({0, 0, 0, 220}, {0, 0, 0, 40}, {1.f, 0.f});
    fade->setContentSize({previewWidth, cellSize.height});
    fade->setPosition({cellSize.width - previewWidth, 0.f});
    clip->addChild(fade);

    cell->m_mainLayer->addChild(clip);
}

static void loadPreviewForCell(LevelCell* cell, std::string const& url) {
    if (!cell || url.empty()) return;

    if (auto it = g_previewCache.find(url); it != g_previewCache.end() && it->second) {
        applyPreviewToCell(cell, it->second);
        return;
    }

    if (g_loadingPreviews.contains(url)) return;
    g_loadingPreviews.insert(url);

    auto req = web::WebRequest();
    req.timeout(asp::Duration(10, 0));

    async::spawn(
        req.get(url),
        [cellRef = Ref(cell), url](web::WebResponse res) {
            Loader::get()->queueInMainThread([cellRef, url, res = std::move(res)]() mutable {
                g_loadingPreviews.erase(url);

                if (!res.ok()) return;
                auto const& data = res.data();
                if (data.empty()) return;

                auto img = new CCImage();
                if (img->initWithImageData(const_cast<uint8_t*>(data.data()), data.size())) {
                    auto tex = new CCTexture2D();
                    if (tex->initWithImage(img)) {
                        g_previewCache[url] = tex;
                        tex->release();
                        if (cellRef && cellRef->getParent()) {
                            applyPreviewToCell(cellRef, g_previewCache[url]);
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
    void setupLevelBrowser(CCArray* items) {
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

        int rank = it->second.rank;

        if (auto oldRank = m_mainLayer->getChildByID("demonlist-rank"_spr)) {
            oldRank->removeFromParent();
        }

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

        if (!it->second.previewUrl.empty()) {
            loadPreviewForCell(this, it->second.previewUrl);
        }
    }
};

static void fetchDemonListFromServer(DLLayer* layer) {
    if (!layer) return;

    std::string url = "https://rustps.online";
    std::string body = "modVersion=" + Mod::get()->getVersion().toVString();

    auto req = web::WebRequest();
    req.bodyString(body);
    req.timeout(asp::Duration(15, 0));
    rd_net::signRequest(req, url, body);

    g_demonListTask.spawn(
        req.post(url),
        [layerRef = Ref(layer)](web::WebResponse res) {
            Loader::get()->queueInMainThread([layerRef, res = std::move(res)]() mutable {
                if (!layerRef || !layerRef->getParent()) return;
                if (!res.ok()) return;

                auto jsonRes = res.json();
                if (!jsonRes) return;

                auto json = jsonRes.unwrap();
                auto arrRes = json.asArray();
                if (!arrRes) return;

                g_demonListMap.clear();
                std::vector<std::string> orderedIds;

                auto const& arr = arrRes.unwrap();
                for (size_t i = 0; i < arr.size(); ++i) {
                    int levelId = arr[i]["id"].asInt().unwrapOr(0);
                    int rank = arr[i]["rank"].asInt().unwrapOr(static_cast<int>(i + 1));
                    std::string thumb = arr[i]["thumb"].asString().unwrapOr("");

                    if (levelId > 0) {
                        g_demonListMap[levelId] = DemonListEntry{rank, thumb};
                        orderedIds.push_back(std::to_string(levelId));
                    }
                }

                if (!orderedIds.empty()) {
                    std::string joinedIds;
                    for (size_t i = 0; i < orderedIds.size(); ++i) {
                        if (i > 0) joinedIds += ",";
                        joinedIds += orderedIds[i];
                    }

                    auto newSearch = GJSearchObject::create(SearchType::Type19, joinedIds);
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
    auto search = GJSearchObject::create(SearchType::Search);
    search->m_difficulty = "-2";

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