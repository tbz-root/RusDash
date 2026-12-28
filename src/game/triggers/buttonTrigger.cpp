using namespace geode::prelude;

#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <main.hpp>
#include <impl.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/binding/SetupCollisionStateTriggerPopup.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/EditorUI.hpp>
class $modify(EffectGameObject) {
	class ButtonMenuItem : public CCMenuItemSpriteExtra {
	public:
		CREATE_FUNC(ButtonMenuItem);

		virtual bool init() override {
			CCMenuItemSpriteExtra::init(CCNode::create(), CCNode::create(), nullptr, nullptr);
			this->setAnchorPoint({0.5f, 0.5f});
			this->setEnabled(true);
			m_animationEnabled = false;
			m_colorEnabled = false;
			m_activateSound = "no sound";
			m_selectSound = "no sound";
			this->setContentSize({30.f, 30.f});
			
			return true;
		}

		std::function<void()> m_onActivate = []() {};
		std::function<void()> m_onSelected = []() {};
		std::function<void()> m_onUnselected = []() {};

		virtual void activate() override {
			log::debug("activate() called");
			if (m_onActivate) m_onActivate();
		}
		virtual void selected() override {
			log::debug("selected() called");
			if (m_onSelected) m_onSelected();
		}
		virtual void unselected() override {
			log::debug("unselected() called");
			if (m_onUnselected) m_onUnselected();
		}

		ButtonMenuItem* onActivate(std::function<void()> cb) {
			m_onActivate = std::move(cb);
			return this;
		}
		ButtonMenuItem* onSelected(std::function<void()> cb) {
			m_onSelected = std::move(cb);
			return this;
		}
		ButtonMenuItem* onUnselected(std::function<void()> cb) {
			m_onUnselected = std::move(cb);
			return this;
		}
	};

	class ButtonDataStore : public CCObject {
	public:
		matjson::Value json = matjson::Value::object();

		static ButtonDataStore* create() {
			auto* ret = new ButtonDataStore();
			ret->autorelease();
			return ret;
		}

		int getInt(std::string_view key, int def = 0) const {
			return json[key].asInt().unwrapOr(def);
		}

		void setInt(std::string_view key, int value) {
			json[key] = value;
		}

		std::string dump() const {
			return json.dump(matjson::NO_INDENTATION);
		}

		void load(std::string_view str) {
			json = matjson::parse(str).unwrapOr(matjson::Value::object());
		}
	};

	static ButtonDataStore* getStore(GameObject* obj) {
		auto* store = typeinfo_cast<ButtonDataStore*>(obj->getUserObject("button-data"_spr));
		if (!store) {
			store = ButtonDataStore::create();
			obj->setUserObject("button-data"_spr, store);
		}
		return store;
	}

	inline static GameObjectsFactory::GameObjectConfig* conf = nullptr;

	static void setupButtonPopup(EditorUI*, EffectGameObject* obj, SetupCollisionStateTriggerPopup* popup) {
		if (popup->getUserObject("got-custom-setup-for-button"_spr)) return;
		popup->setUserObject("got-custom-setup-for-button"_spr, obj);

		auto* main = popup->m_mainLayer;
		auto* menu = popup->m_buttonMenu;

		if (auto* title = main->getChildByType<CCLabelBMFont>(0)) {
			title->setString("Button");
			title->setScale(0.75f);
		}

		if (auto* n = main->getChildByType<CCLabelBMFont>(1)) n->setVisible(false);
		if (auto* n = main->getChildByType<CCLabelBMFont>(2)) n->setVisible(false);
		if (auto* n = main->getChildByType<CCScale9Sprite>(1)) n->setVisible(false);
		if (auto* n = main->getChildByType<CCScale9Sprite>(2)) n->setVisible(false);
		if (auto* n = main->getChildByType<CCTextInputNode>(0)) n->setVisible(false);
		if (auto* n = main->getChildByType<CCTextInputNode>(1)) n->setVisible(false);

		while (auto* n = menu->getChildByTag(51)) n->removeFromParentAndCleanup(false);
		while (auto* n = menu->getChildByTag(71)) n->removeFromParentAndCleanup(false);

		auto* data = getStore(obj);

		auto applyLabelScale = [](TextInput* input, float scale) {
			if (!input) return;
			input->setScale(0.92f);
			for (auto* child : CCArrayExt<CCNode*>(input->getChildren())) {
				if (auto* lbl = typeinfo_cast<CCLabelBMFont*>(child)) {
					lbl->setScale(scale);
				}
			}
		};

		auto* activate = TextInput::create(56.f, "ID");
		activate->setCommonFilter(CommonFilter::Uint);
		activate->setLabel("Activate");
		activate->setString(utils::numToString(data->getInt("activate")));
		activate->setPosition({ 0.f, 110.f });
		activate->setCallback([obj](std::string const& str) { getStore(obj)->setInt("activate", utils::numFromString<int>(str).unwrapOr(0)); });
		applyLabelScale(activate, 0.52f);
		menu->addChild(activate);

		auto* selected = TextInput::create(56.f, "ID");
		selected->setCommonFilter(CommonFilter::Uint);
		selected->setLabel("Selected");
		selected->setString(utils::numToString(data->getInt("selected")));
		selected->setPosition({ -95.f, 65.f });
		selected->setCallback([obj](std::string const& str) { getStore(obj)->setInt("selected", utils::numFromString<int>(str).unwrapOr(0)); });
		applyLabelScale(selected, 0.52f);
		menu->addChild(selected);

		auto* unselected = TextInput::create(56.f, "ID");
		unselected->setCommonFilter(CommonFilter::Uint);
		unselected->setLabel("Unselected");
		unselected->setString(utils::numToString(data->getInt("unselected")));
		unselected->setPosition({ 95.f, 65.f });
		unselected->setCallback([obj](std::string const& str) { getStore(obj)->setInt("unselected", utils::numFromString<int>(str).unwrapOr(0)); });
		applyLabelScale(unselected, 0.52f);
		menu->addChild(unselected);
	}

	static CCNode* findBestMenuParent(GJBaseGameLayer* game) {
		if (auto* lel = typeinfo_cast<LevelEditorLayer*>(game)) {
			if (lel->m_editorUI) {
				return lel->m_editorUI;
			}
			return lel;
		}

		if (game->m_uiLayer) {
			return game->m_uiLayer;
		}
		if (game->m_uiTriggerUI) {
			return game->m_uiTriggerUI;
		}

		return game;
	}

	static void setup() {
		conf = GameObjectsFactory::createRingConfig(
			UNIQ_ID("button"),
			"buttonTrigger.png"
		)
		->refID(3640)
		->tab(12)
		->insertIndex((12 * 6) + 3)
		->onEditObject(
			[](EditorUI* a, GameObject* aa) -> bool {
				queueInMainThread([a = Ref(a), aa = Ref(aa)] {
					if (!CCScene::get()) {
						return log::error("CCScene::get() == null");
					}
					auto* popup = CCScene::get()->getChildByType<SetupCollisionStateTriggerPopup>(0);
					if (!popup) {
						return log::error("SetupCollisionStateTriggerPopup not found");
					}
					auto* object = typeinfo_cast<EffectGameObject*>(aa.data());
					if (!object) {
						return log::error("object cast failed");
					}
					setupButtonPopup(a, object, popup);
				});
				return false;
			}
		)->saveString(
			[](std::string str, GameObject* object, GJBaseGameLayer*) {
				auto* data = getStore(object);
				str += ",228,";
				str += ZipUtils::base64URLEncode(data->dump()).c_str();
				return str;
			}
		)->objectFromVector(
			[](GameObject* object, std::vector<std::string>& p0, std::vector<void*>&, GJBaseGameLayer*, bool) {
				if (p0.size() > 228 && !p0[228].empty()) {
					auto decoded = ZipUtils::base64URLDecode(p0[228].c_str());
					getStore(object)->load(decoded);
				}
				return object;
			}
		)->customSetup(
			[](GameObject* object) {
				object->m_addToNodeContainer = true;
				object->m_outerSectionIndex = -1;
				object->m_isInvisible = false;
				object->setDisplayFrame(object->m_editorEnabled ? object->displayFrame() : CCSprite::create()->displayFrame());
				getStore(object);
			}
		)->resetObject(
			[](GameObject* pObj) {
				log::debug("=== Button resetObject called ===");

				auto* gameLayer = GameManager::get()->m_gameLayer;
				if (!gameLayer) {
					log::warn("m_gameLayer is null");
					return;
				}

				Ref game(gameLayer);
				Ref object(pObj);

				int uid = hash(object->getSaveString(game).c_str());
				object->setTag(uid);

				Ref menu = typeinfo_cast<CCMenu*>(game->getUserObject("objects-menu"_spr));
				auto* desiredParent = findBestMenuParent(game);

				if (!menu || menu->getParent() != desiredParent) {
					if (menu) {
						menu->removeFromParentAndCleanup(false);
					} else {
						menu = CCMenu::create();
						menu->setID("objects-menu");
						menu->setPosition(CCPointZero);
						menu->setContentSize(CCSizeZero);
						menu->setAnchorPoint(CCPointZero);
					}
					
					menu->setTouchEnabled(true);
					menu->setEnabled(true);
					menu->setTouchPriority(-999);

					if (!desiredParent) {
						log::error("No place to put objects-menu");
						return;
					}

					desiredParent->addChild(menu, 99999);
					log::debug("Created/reparented objects-menu under {}", desiredParent->getID().empty() ? typeid(*desiredParent).name() : desiredParent->getID().c_str());
					game->setUserObject("objects-menu"_spr, menu);
				}

				while (menu->getChildByTag(uid)) {
					menu->removeChildByTag(uid);
				}

				Ref item = ButtonMenuItem::create();
				if (!item) {
					log::error("Failed to create ButtonMenuItem");
					return;
				}

				log::debug("Created Button item tag={}", uid);

				item->onActivate([game, object] {
					int group = getStore(object)->getInt("activate");
					log::debug("ACTIVATE group={}", group);
					if (game && group > 0) {
						game->spawnGroup(group, false, 0.f, std::vector<int>(), 0, 0);
					}
				});

				item->onSelected([game, object] {
					int group = getStore(object)->getInt("selected");
					log::debug("SELECTED group={}", group);
					if (game && group > 0) {
						game->spawnGroup(group, false, 0.f, std::vector<int>(), 0, 0);
					}
				});

				item->onUnselected([game, object] {
					int group = getStore(object)->getInt("unselected");
					log::debug("UNSELECTED group={}", group);
					if (game && group > 0) {
						game->spawnGroup(group, false, 0.f, std::vector<int>(), 0, 0);
					}
				});

				item->setUserObject("button-object"_spr, object);
				item->setTag(uid);
				item->setEnabled(true);
				item->setVisible(true);
				menu->addChild(item);
				menu->setTouchEnabled(true);
				menu->setEnabled(true);

				if (!menu->getActionByTag(uid)) {
					auto* action = CCRepeatForever::create(CCSequence::create(
						CallFuncExt::create([object, item, menu, game] {
							if (!game || !object || !item || !menu) return;

							if (item->getParent() != menu) {
								item->removeFromParentAndCleanup(false);
								menu->addChild(item);
								menu->setTouchEnabled(true);
								menu->setEnabled(true);
							}

							bool visible = true;
							if (game->m_uiLayer) {
								visible = game->m_uiLayer->isVisible();
							}
							menu->setVisible(visible);
							item->setVisible(visible && object->isVisible());

							float w = object->m_width  > 0.f ? object->m_width  : 30.f;
							float h = object->m_height > 0.f ? object->m_height : 30.f;
							item->setContentSize({w, h});
							item->setAnchorPoint(object->m_editorEnabled ? CCPointZero : ccp(0.5f, 0.5f));

							auto world = object->nodeToWorldTransform();
							auto inv   = CCAffineTransformInvert(menu->nodeToWorldTransform());
							item->setAdditionalTransform(CCAffineTransformConcat(world, inv));
							item->updateTransform();
						}),
						nullptr
					));
					action->setTag(uid);
					menu->runAction(action);
				}
			}
		);

		conf->registerMe();
	}

	static void onModify(auto&) {
		setup();
	}

	virtual void resetObject() override {
		EffectGameObject::resetObject();
	}
};