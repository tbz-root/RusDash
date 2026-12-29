#pragma once
#include <Geode/Geode.hpp>
#include <ixwebsocket/IXWebSocket.h>
#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

struct PlayerIconData {
    int icon = 1;
    int color1 = 0;
    int color2 = 3;
    int color3 = 0;
    int iconType = 0; // IconType::Cube
    int special = 0;
};

struct ChatBubbleEvent {
    std::string messageId;
    std::string chatId;
    std::string chatTitle;
    bool isDm = false;
    bool isAlert = false;
    std::string threadIcon;
    PlayerIconData authorIcon;
    int authorId = 0;
    std::string text;
};

class ChatBubbleBanner : public CCLayerRGBA {
public:
    static constexpr int CHAT_BUBBLE_TAG = 0x52444242;

    using OpenChatFn = std::function<void(std::string const& chatId)>;
    using DoneFn = std::function<void(ChatBubbleBanner* self)>;
    using DetachFn = std::function<void(ChatBubbleBanner* self)>;

    static ChatBubbleBanner* create(
        ChatBubbleEvent const& ev,
        OpenChatFn onOpen,
        DoneFn onDone,
        DetachFn onDetach
    ) {
        auto ret = new ChatBubbleBanner();
        if (ret && ret->init(ev, std::move(onOpen), std::move(onDone), std::move(onDetach))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    std::string const& getChatId() const {
        return m_event.chatId;
    }

    bool isAlert() const {
        return m_event.isAlert;
    }

    void setInputEnabled(bool enabled) {
        if (m_menu) {
            m_menu->setEnabled(enabled);
        }
        if (m_btn) {
            m_btn->setEnabled(enabled);
        }
    }

    void dismiss(bool openChat) {
        if (m_closing || m_detaching) return;
        m_closing = true;
        m_openAfterDismiss = openChat && !m_event.isAlert;
        this->setInputEnabled(false);
        this->stopAllActions();

        auto win = CCDirector::sharedDirector()->getWinSize();
        float outY = win.height + this->getContentSize().height * 0.85f;

        auto moveUp = CCEaseBackIn::create(CCMoveTo::create(0.22f, { this->getPositionX(), outY }));
        auto fadeOut = CCFadeOut::create(0.20f);
        auto finish = CCCallFunc::create(this, callfunc_selector(ChatBubbleBanner::onDismissDone));

        this->runAction(CCSequence::create(
            CCSpawn::create(moveUp, fadeOut, nullptr),
            finish,
            nullptr
        ));
    }

    void forceRemove() {
        if (m_detaching) return;
        m_detaching = true;
        m_closing = true;
        m_doneNotified = true;
        m_onDone = nullptr;
        m_onOpen = nullptr;
        m_onDetach = nullptr;
        this->setInputEnabled(false);
        this->stopAllActions();
        this->setVisible(false);
        if (this->getParent()) {
            this->removeFromParentAndCleanup(true);
        }
    }

    void onExit() override {
        m_detaching = true;
        m_closing = true;
        m_onDone = nullptr;
        m_onOpen = nullptr;
        this->setInputEnabled(false);
        this->stopAllActions();
        this->setVisible(false);

        auto onDetach = m_onDetach;
        m_onDetach = nullptr;

        CCLayerRGBA::onExit();

        if (onDetach) {
            onDetach(this);
        }
    }

private:
    ChatBubbleEvent m_event;
    OpenChatFn m_onOpen;
    DoneFn m_onDone;
    DetachFn m_onDetach;
    CCMenu* m_menu = nullptr;
    CCMenuItemSprite* m_btn = nullptr;
    bool m_closing = false;
    bool m_detaching = false;
    bool m_openAfterDismiss = false;
    bool m_doneNotified = false;

    static CCSprite* createAlertSprite() {
        for (const char* frame : {
            "GJ_infoIcon_001.png",
            "GJ_exclamationBtn_001.png",
            "GJ_starBtn_001.png"
        }) {
            if (auto spr = CCSprite::createWithSpriteFrameName(frame)) {
                return spr;
            }
        }
        return CCSprite::create("GJ_infoIcon_001.png");
    }

    bool init(
        ChatBubbleEvent const& ev,
        OpenChatFn onOpen,
        DoneFn onDone,
        DetachFn onDetach
    ) {
        if (!CCLayerRGBA::init()) return false;
        m_event = ev;
        m_onOpen = std::move(onOpen);
        m_onDone = std::move(onDone);
        m_onDetach = std::move(onDetach);
        this->setTag(CHAT_BUBBLE_TAG);

        auto win = CCDirector::sharedDirector()->getWinSize();
        float width = std::min(win.width - 36.f, 360.f);
        float height = 54.f;

        this->ignoreAnchorPointForPosition(false);
        this->setContentSize({ width, height });
        this->setAnchorPoint({ 0.5f, 0.5f });
        this->setCascadeOpacityEnabled(true);

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        if (bg) {
            bg->setContentSize({ width, height });
            bg->setPosition({ width * 0.5f, height * 0.5f });
            if (m_event.isAlert) {
                bg->setColor({ 48, 34, 16 });
                bg->setOpacity(245);
            } else {
                bg->setColor({ 26, 29, 38 });
                bg->setOpacity(235);
            }
            this->addChild(bg);
        }

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        menu->setContentSize({ width, height });
        menu->setTouchPriority(-500);
        m_menu = menu;

        auto normalHit = CCNode::create();
        normalHit->setContentSize({ width, height });
        auto selectedHit = CCNode::create();
        selectedHit->setContentSize({ width, height });

        auto btn = CCMenuItemSprite::create(
            normalHit, selectedHit, this, menu_selector(ChatBubbleBanner::onClick)
        );
        btn->setPosition({ width * 0.5f, height * 0.5f });
        menu->addChild(btn);
        m_btn = btn;
        this->addChild(menu, 1);

        float leadSize = 36.f;
        float padX = 12.f;
        float textX = padX + leadSize + 10.f;
        float textW = width - textX - padX;

        auto leadNode = CCNode::create();
        leadNode->setContentSize({ leadSize, leadSize });
        leadNode->setAnchorPoint({ 0.5f, 0.5f });
        leadNode->setPosition({ padX + leadSize * 0.5f, height * 0.5f });
        this->addChild(leadNode, 2);

        if (m_event.isAlert) {
            auto icon = createAlertSprite();
            if (icon) {
                icon->setColor({ 255, 200, 40 });
                float scale = std::min(
                    leadSize / std::max(icon->getContentWidth(), 1.f),
                    leadSize / std::max(icon->getContentHeight(), 1.f)
                ) * 0.9f;
                icon->setScale(scale);
                icon->setPosition({ leadSize * 0.5f, leadSize * 0.5f });
                leadNode->addChild(icon);
            } else {
                auto warnLbl = CCLabelBMFont::create("!", "bigFont.fnt");
                if (warnLbl) {
                    warnLbl->setColor({ 255, 200, 40 });
                    warnLbl->setScale(0.95f);
                    warnLbl->setPosition({ leadSize * 0.5f, leadSize * 0.5f });
                    leadNode->addChild(warnLbl);
                }
            }
        } else if (m_event.isDm) {
            auto gm = GameManager::sharedState();
            auto player = SimplePlayer::create(m_event.authorIcon.icon);
            if (player) {
                auto type = static_cast<IconType>(std::clamp(m_event.authorIcon.iconType, 0, 6));
                player->updatePlayerFrame(m_event.authorIcon.icon, type);
                player->setColor(gm->colorForIdx(m_event.authorIcon.color1));
                player->setSecondColor(gm->colorForIdx(m_event.authorIcon.color2));
                if (m_event.authorIcon.special > 0) {
                    player->setGlowOutline(gm->colorForIdx(m_event.authorIcon.color3));
                }
                float scale = std::min(
                    leadSize / std::max(player->getContentWidth(), 1.f),
                    leadSize / std::max(player->getContentHeight(), 1.f)
                ) * 0.92f;
                player->setScale(scale);
                player->setPosition({ leadSize * 0.5f, leadSize * 0.5f });
                leadNode->addChild(player);
            }
        } else {
            std::string emoji = m_event.threadIcon.empty() ? "💬" : m_event.threadIcon;
            auto emojiLbl = CCLabelTTF::create(emoji.c_str(), "Segoe UI Emoji", 26.f);
            if (!emojiLbl) {
                emojiLbl = CCLabelTTF::create(emoji.c_str(), "Arial", 24.f);
            }
            if (emojiLbl) {
                emojiLbl->setPosition({ leadSize * 0.5f, leadSize * 0.5f });
                leadNode->addChild(emojiLbl);
            }
        }

        std::string header;
        if (m_event.isAlert) {
            header = "Admin";
        } else if (!m_event.chatTitle.empty()) {
            header = m_event.chatTitle;
        } else {
            header = fmt::format("ID {}", m_event.authorId);
        }

        auto titleLbl = CCLabelBMFont::create(header.c_str(), "goldFont.fnt");
        titleLbl->setScale(0.38f);
        titleLbl->setAnchorPoint({ 0.f, 0.5f });
        titleLbl->setPosition({ textX, height * 0.68f });
        if (m_event.isAlert) {
            titleLbl->setColor({ 255, 215, 70 });
        }
        titleLbl->limitLabelWidth(textW, 0.38f, 0.2f);
        this->addChild(titleLbl, 2);

        auto bodyLbl = CCLabelBMFont::create(m_event.text.c_str(), "bigFont.fnt");
        bodyLbl->setScale(0.34f);
        bodyLbl->setAnchorPoint({ 0.f, 0.5f });
        bodyLbl->setPosition({ textX, height * 0.31f });
        bodyLbl->limitLabelWidth(textW, 0.34f, 0.18f);
        this->addChild(bodyLbl, 2);

        float cx = win.width * 0.5f;
        float targetY = win.height - height * 0.5f - 14.f;
        this->setPosition({ cx, win.height + height * 0.85f });

        float holdTime = m_event.isAlert ? 6.0f : 4.0f;
        auto enterAnim = CCEaseBackOut::create(CCMoveTo::create(0.34f, { cx, targetY }));
        auto hold = CCDelayTime::create(holdTime);
        auto autoClose = CCCallFunc::create(this, callfunc_selector(ChatBubbleBanner::onTimeout));

        this->runAction(CCSequence::create(enterAnim, hold, autoClose, nullptr));
        return true;
    }

    void onClick(CCObject*) {
        this->dismiss(!m_event.isAlert);
    }

    void onTimeout() {
        this->dismiss(false);
    }

    void onDismissDone() {
        if (m_doneNotified || m_detaching) return;
        m_doneNotified = true;
        m_detaching = true;

        auto onOpen = m_onOpen;
        auto onDone = m_onDone;
        auto chatId = m_event.chatId;
        bool shouldOpen = m_openAfterDismiss && !m_event.isAlert;

        m_onDone = nullptr;
        m_onOpen = nullptr;
        m_onDetach = nullptr;

        if (this->getParent()) {
            this->removeFromParentAndCleanup(true);
        }
        if (onDone) onDone(this);
        if (shouldOpen && onOpen) onOpen(chatId);
    }
};

class ChatBubbleManager {
public:
    static constexpr size_t MAX_QUEUE_SIZE = 32;

    using OpenChatHandler = std::function<void(std::string const& chatId)>;
    using LayerFilterFn = std::function<bool(CCScene* scene)>;

    static ChatBubbleManager& get() {
        static ChatBubbleManager instance;
        return instance;
    }

    void setOpenChatHandler(OpenChatHandler fn) { m_openChat = std::move(fn); }
    void setAccountId(int id) { m_accountId = id; }
    void setInChatList(bool v) { m_inChatList = v; }

    void setSupportedScenePredicate(LayerFilterFn fn) {
        m_isSupportedScene = std::move(fn);
        this->syncWithCurrentScene();
    }

    void setActiveChatId(std::string id) {
        m_activeChatId = std::move(id);
        if (!m_activeChatId.empty()) {
            this->dismissChat(m_activeChatId);
        }
    }

    void setMutedChats(std::unordered_set<std::string> muted) {
        m_mutedChats = std::move(muted);
    }

    void dismissChat(std::string const& chatId) {
        if (chatId.empty()) return;

        m_queue.erase(
            std::remove_if(m_queue.begin(), m_queue.end(),
                [&](ChatBubbleEvent const& ev) { return !ev.isAlert && ev.chatId == chatId; }),
            m_queue.end()
        );

        if (m_current && !m_current->isAlert() && m_current->getChatId() == chatId) {
            Ref<ChatBubbleBanner> cur = m_current;
            m_current = nullptr;
            cur->forceRemove();
            this->pumpQueue();
        }
    }

    void clearAll(bool bumpEpoch = true, bool clearQueue = true) {
        if (bumpEpoch) {
            ++m_epoch;
        }
        if (clearQueue) {
            m_queue.clear();
        }
        if (m_current) {
            Ref<ChatBubbleBanner> cur = m_current;
            m_current = nullptr;
            cur->forceRemove();
        }
        purgeActiveScenes();
    }

    void onWillChangeScene(CCScene* incomingScene = nullptr) {
        ++m_epoch;
        if (m_current) {
            Ref<ChatBubbleBanner> cur = m_current;
            m_current = nullptr;
            cur->forceRemove();
        }
        purgeActiveScenes();
        purgeNodeBanners(incomingScene);
        schedulePostTransitionPurge();
    }

    void onSceneChanged(CCScene* scene) {
        if (auto* transition = dynamic_cast<CCTransitionScene*>(scene)) {
            ++m_epoch;
            if (m_current) {
                Ref<ChatBubbleBanner> cur = m_current;
                m_current = nullptr;
                cur->forceRemove();
            }
            purgeNodeBanners(transition);
            schedulePostTransitionPurge();
            return;
        }

        if (!isSceneSupported(scene)) {
            log::info("[RD] left supported layers, clearing all bubbles");
            this->clearAll(true, true);
            return;
        }

        ++m_epoch;
        if (m_current && m_current->getParent() != scene) {
            Ref<ChatBubbleBanner> cur = m_current;
            m_current = nullptr;
            cur->forceRemove();
        }
        purgeActiveScenes();
        this->pumpQueue();
    }

    void syncWithCurrentScene() {
        auto* director = CCDirector::sharedDirector();
        if (!director) return;
        this->onSceneChanged(director->getRunningScene());
    }

    void enqueueBubble(ChatBubbleEvent ev, uint64_t expectedEpoch = 0) {
        if (expectedEpoch != 0 && expectedEpoch != m_epoch) {
            return;
        }
        if (!ev.isAlert) {
            if (m_inChatList || (!m_activeChatId.empty() && m_activeChatId == ev.chatId)) {
                log::warn("[RD] drop bubble inChatList={} activeChatId={}", m_inChatList, m_activeChatId);
                return;
            }
            if (m_accountId > 0 && ev.authorId == m_accountId) return;
            if (m_mutedChats.contains(ev.chatId)) return;
        }

        auto* director = CCDirector::sharedDirector();
        auto* scene = director ? director->getRunningScene() : nullptr;
        if (!scene || !scene->isRunning() || dynamic_cast<CCTransitionScene*>(scene)) {
            return;
        }
        if (!isSceneSupported(scene)) {
            log::warn("[RD] drop bubble: unsupported scene");
            return;
        }

        if (m_queue.size() >= MAX_QUEUE_SIZE) {
            m_queue.pop_front();
        }
        if (ev.isAlert) {
            m_queue.push_front(std::move(ev));
        } else {
            m_queue.push_back(std::move(ev));
        }
        this->pumpQueue();
    }

    void enqueueFromMainThread(ChatBubbleEvent ev) {
        uint64_t epochSnapshot = m_epoch;
        Loader::get()->queueInMainThread([ev = std::move(ev), epochSnapshot]() mutable {
            ChatBubbleManager::get().enqueueBubble(std::move(ev), epochSnapshot);
        });
    }

    void debugSpawnSamples() {
        ChatBubbleEvent alert;
        alert.messageId = "test-alert-0";
        alert.chatId = "admin_alert";
        alert.chatTitle = "Admin";
        alert.isAlert = true;
        alert.text = "Тестовый админ-алерт";
        this->enqueueBubble(alert);

        ChatBubbleEvent dm;
        dm.messageId = "test-dm-1";
        dm.chatId = "101";
        dm.chatTitle = "Тест ЛС";
        dm.isDm = true;
        dm.authorId = 999999;
        dm.authorIcon = { 12, 0, 3, 1, 0, 1 };
        dm.text = "Привет! Это проверка лички";
        this->enqueueBubble(dm);

        ChatBubbleEvent grp;
        grp.messageId = "test-grp-2";
        grp.chatId = "202";
        grp.chatTitle = "Тест группа";
        grp.isDm = false;
        grp.threadIcon = ":key:";
        grp.authorId = 888888;
        grp.text = "Сообщение в группе с эмодзи";
        this->enqueueBubble(grp);
    }

private:
    OpenChatHandler m_openChat;
    LayerFilterFn m_isSupportedScene;
    int m_accountId = 0;
    bool m_inChatList = false;
    bool m_purgeScheduled = false;
    uint64_t m_epoch = 1;
    std::string m_activeChatId;
    std::unordered_set<std::string> m_mutedChats;
    Ref<ChatBubbleBanner> m_current;
    std::deque<ChatBubbleEvent> m_queue;

    static void collectBannerNodes(CCNode* root, std::vector<Ref<CCNode>>& out) {
        if (!root) return;

        if (auto* transition = dynamic_cast<CCTransitionScene*>(root)) {
            collectBannerNodes(transition->m_pInScene, out);
            collectBannerNodes(transition->m_pOutScene, out);
        }

        auto* children = root->getChildren();
        if (!children || children->count() == 0) return;

        for (unsigned int i = 0; i < children->count(); ++i) {
            auto* child = static_cast<CCNode*>(children->objectAtIndex(i));
            if (!child) continue;
            if (child->getTag() == ChatBubbleBanner::CHAT_BUBBLE_TAG) {
                out.push_back(child);
            } else {
                collectBannerNodes(child, out);
            }
        }
    }

    static void purgeNodeBanners(CCNode* root) {
        if (!root) return;

        std::vector<Ref<CCNode>> toRemove;
        collectBannerNodes(root, toRemove);

        for (auto& node : toRemove) {
            if (!node) continue;
            if (auto* banner = dynamic_cast<ChatBubbleBanner*>(node.data())) {
                banner->forceRemove();
            } else {
                node->stopAllActions();
                node->setVisible(false);
                if (node->getParent()) {
                    node->removeFromParentAndCleanup(true);
                }
            }
        }
    }

    static void purgeActiveScenes() {
        auto* director = CCDirector::sharedDirector();
        if (!director) return;

        auto* running = director->getRunningScene();
        purgeNodeBanners(running);
    }

    void schedulePostTransitionPurge() {
        if (m_purgeScheduled) return;
        m_purgeScheduled = true;
        uint64_t epochSnapshot = m_epoch;

        Loader::get()->queueInMainThread([this, epochSnapshot]() {
            m_purgeScheduled = false;
            purgeActiveScenes();
            if (epochSnapshot == m_epoch) {
                this->syncWithCurrentScene();
            }
        });
    }

    static bool isNodeSupported(CCNode* node) {
        if (!node) return false;
        if (dynamic_cast<LoadingLayer*>(node)) return false;
        if (dynamic_cast<CCTransitionScene*>(node)) return true;

        if (dynamic_cast<CCLayer*>(node) || dynamic_cast<CCMenu*>(node)) {
            return true;
        }

        auto* children = node->getChildren();
        if (!children) return false;
        for (unsigned int i = 0; i < children->count(); ++i) {
            if (isNodeSupported(static_cast<CCNode*>(children->objectAtIndex(i)))) {
                return true;
            }
        }
        return false;
    }

    bool isSceneSupported(CCScene* scene) const {
        if (!scene) return false;
        if (m_isSupportedScene) {
            return m_isSupportedScene(scene);
        }
        if (dynamic_cast<CCTransitionScene*>(scene)) {
            return true;
        }
        auto* children = scene->getChildren();
        if (!children || children->count() == 0) return false;
        return isNodeSupported(scene);
    }

    void pumpQueue() {
        auto* director = CCDirector::sharedDirector();
        auto* scene = director ? director->getRunningScene() : nullptr;
        if (!scene || !scene->isRunning() || dynamic_cast<CCTransitionScene*>(scene)) {
            return;
        }

        if (m_current) {
            if (m_current->getParent() != scene) {
                Ref<ChatBubbleBanner> cur = m_current;
                m_current = nullptr;
                cur->forceRemove();
            } else {
                return;
            }
        }
        if (m_queue.empty()) return;

        if (!isSceneSupported(scene)) {
            this->clearAll(true, true);
            return;
        }

        auto ev = std::move(m_queue.front());
        m_queue.pop_front();
        log::info("[RD] pumpQueue chatId={} alert={} queue={}", ev.chatId, ev.isAlert, m_queue.size());

        uint64_t activeEpoch = m_epoch;
        Ref<CCScene> targetScene = scene;

        auto banner = ChatBubbleBanner::create(
            ev,
            [this, activeEpoch](std::string const& chatId) {
                if (activeEpoch != m_epoch) return;
                this->dismissChat(chatId);
                if (m_openChat) m_openChat(chatId);
            },
            [this, activeEpoch](ChatBubbleBanner* finishedBanner) {
                if (m_current == finishedBanner) {
                    m_current = nullptr;
                }
                if (activeEpoch != m_epoch) return;
                this->pumpQueue();
            },
            [this](ChatBubbleBanner* detachedBanner) {
                if (m_current == detachedBanner) {
                    m_current = nullptr;
                }
            }
        );
        if (!banner) {
            this->pumpQueue();
            return;
        }

        auto* activeScene = director->getRunningScene();
        if (!activeScene || activeScene != targetScene.data() || !activeScene->isRunning() || dynamic_cast<CCTransitionScene*>(activeScene)) {
            return;
        }

        log::info("[RD] adding banner to scene z=9999");
        m_current = banner;
        activeScene->addChild(banner, 9999);
    }
};

class ChatBubbleSocket {
public:
    static ChatBubbleSocket& get() {
        static ChatBubbleSocket instance;
        return instance;
    }

    void start(std::string url, int accountId) {
        bool urlChanged = false;
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            urlChanged = (!m_url.empty() && m_url != url);
            m_url = std::move(url);
            m_accountId = accountId;
            m_running = true;
        }

        log::info("[chat-ws] start url={} accId={}", m_url, accountId);

        if (m_ws) {
            if (urlChanged) {
                m_ws->stop();
            }
            m_ws->setUrl(m_url);
            applyTlsForUrl(m_ws.get(), m_url);
            if (m_ws->getReadyState() == ix::ReadyState::Open) {
                sendAuth(accountId);
                return;
            }
            m_ws->start();
            return;
        }

        auto ws = std::make_unique<ix::WebSocket>();
        ws->setUrl(m_url);
        ws->setPingInterval(20);
        ws->enableAutomaticReconnection();
        ws->setMinWaitBetweenReconnectionRetries(1000);
        ws->setMaxWaitBetweenReconnectionRetries(15000);
        applyTlsForUrl(ws.get(), m_url);

        ws->setOnMessageCallback([this](ix::WebSocketMessagePtr const& msg) {
            bool running = false;
            int accId = 0;
            {
                std::lock_guard<std::mutex> lock(m_mtx);
                running = m_running;
                accId = m_accountId;
            }
            if (!running) return;

            if (msg->type == ix::WebSocketMessageType::Open) {
                log::info("[chat-ws] connected, sending auth accId={}", accId);
                sendAuth(accId);
                return;
            }

            if (msg->type == ix::WebSocketMessageType::Error) {
                log::warn(
                    "[chat-ws] error: {} (retries={}, httpStatus={})",
                    msg->errorInfo.reason,
                    msg->errorInfo.retries,
                    msg->errorInfo.http_status
                );
                return;
            }

            if (msg->type == ix::WebSocketMessageType::Close) {
                log::warn(
                    "[chat-ws] closed: code={} reason={}",
                    msg->closeInfo.code,
                    msg->closeInfo.reason
                );
                return;
            }

            if (msg->type != ix::WebSocketMessageType::Message) return;
            log::info("[chat-ws] raw msg: {}", msg->str);

            auto parsed = matjson::parse(msg->str);
            if (!parsed) {
                log::warn("[chat-ws] failed to parse JSON");
                return;
            }
            auto& json = *parsed;

            if (json["type"].asString().unwrapOr("") != "chat_bubble") return;

            ChatBubbleEvent ev;
            ev.messageId = json["message_id"].asString().unwrapOr("");
            ev.chatId = json["chat_id"].asString().unwrapOr("");
            ev.chatTitle = json["chat_title"].asString().unwrapOr("Чат");
            ev.isDm = json["is_dm"].asBool().unwrapOr(false);
            ev.isAlert = json["is_alert"].asBool().unwrapOr(false)
                || json["bypass_mute"].asBool().unwrapOr(false)
                || ev.chatId == "admin_alert";
            ev.threadIcon = json["thread_icon"].asString().unwrapOr("");

            if (ev.isAlert) {
                ev.chatTitle = "Admin";
                if (ev.chatId.empty()) {
                    ev.chatId = "admin_alert";
                }
            }

            if (json.contains("author_icon")) {
                auto iconVal = json["author_icon"];
                if (iconVal.isObject()) {
                    ev.authorIcon.icon = static_cast<int>(iconVal["icon"].asInt().unwrapOr(1));
                    ev.authorIcon.color1 = static_cast<int>(iconVal["color1"].asInt().unwrapOr(0));
                    ev.authorIcon.color2 = static_cast<int>(iconVal["color2"].asInt().unwrapOr(3));
                    ev.authorIcon.color3 = static_cast<int>(iconVal["color3"].asInt().unwrapOr(0));
                    ev.authorIcon.iconType = static_cast<int>(iconVal["icon_type"].asInt().unwrapOr(0));
                    ev.authorIcon.special = static_cast<int>(iconVal["special"].asInt().unwrapOr(0));
                } else if (auto arrRes = iconVal.asArray()) {
                    auto const& arr = arrRes.unwrap();
                    if (arr.size() >= 1) ev.authorIcon.icon = static_cast<int>(arr[0].asInt().unwrapOr(1));
                    if (arr.size() >= 2) ev.authorIcon.color1 = static_cast<int>(arr[1].asInt().unwrapOr(0));
                    if (arr.size() >= 3) ev.authorIcon.color2 = static_cast<int>(arr[2].asInt().unwrapOr(3));
                    if (arr.size() >= 4) ev.authorIcon.iconType = static_cast<int>(arr[3].asInt().unwrapOr(0));
                    if (arr.size() >= 5) ev.authorIcon.special = static_cast<int>(arr[4].asInt().unwrapOr(0));
                    if (arr.size() >= 6) ev.authorIcon.color3 = static_cast<int>(arr[5].asInt().unwrapOr(0));
                }
            }

            ev.authorId = static_cast<int>(json["author_id"].asInt().unwrapOr(0));
            ev.text = json["text"].asString().unwrapOr("");

            if (ev.text.empty() || (ev.chatId.empty() && !ev.isAlert)) return;
            ChatBubbleManager::get().enqueueFromMainThread(std::move(ev));
        });

        m_ws = std::move(ws);
        m_ws->start();
    }

    void stop() {
        std::unique_ptr<ix::WebSocket> wsToStop;
        {
            std::lock_guard<std::mutex> lock(m_mtx);
            m_running = false;
            wsToStop = std::move(m_ws);
        }
        if (wsToStop) {
            wsToStop->stop();
        }
    }

private:
    std::mutex m_mtx;
    std::string m_url;
    int m_accountId = 0;
    bool m_running = false;
    std::unique_ptr<ix::WebSocket> m_ws;

    static void applyTlsForUrl(ix::WebSocket* ws, std::string const& url) {
        if (!ws) return;
        ix::SocketTLSOptions tlsOpts;
        tlsOpts.tls = url.starts_with("wss://");
        ws->setTLSOptions(tlsOpts);
    }

    void sendAuth(int accountId) {
        std::lock_guard<std::mutex> lock(m_mtx);
        if (!m_ws || m_ws->getReadyState() != ix::ReadyState::Open) return;
        matjson::Value payload = matjson::Value::object();
        payload["type"] = "auth";
        payload["account_id"] = accountId;
        payload["rooms"] = matjson::Value::array();
        m_ws->send(payload.dump());
    }
};