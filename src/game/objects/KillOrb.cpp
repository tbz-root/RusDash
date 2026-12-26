using namespace geode::prelude;

#include <main.hpp>
#include <impl.hpp>
$on_mod(Loaded) {
    GameObjectsFactory::registerGameObject(
        GameObjectsFactory::createRingConfig(
            UNIQ_ID("kill-orb"),
            "killRing_01_001.png",
            [](EnhancedGameObject* obj, PlayerObject* player) {
                if (PlayLayer::get()) PlayLayer::get()->destroyPlayer(player, obj);
                if (LevelEditorLayer::get()) LevelEditorLayer::get()->playerTookDamage(player);
            }
        )
    );
}