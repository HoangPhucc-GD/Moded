// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>

using namespace geode::prelude;

namespace moded {
    inline bool on(char const* id) {
        return Mod::get()->getSettingValue<bool>(id);
    }

    inline float speed() {
        if (!on("speedhack")) return 1.f;
        return static_cast<float>(Mod::get()->getSettingValue<double>("speed"));
    }

    inline bool cheating() {
        return on("noclip") || speed() != 1.f;
    }

    // Small "Moded" button placed in its own menu (top-right corner)
    inline CCMenu* makeButtonMenu(CCObject* target, SEL_MenuHandler handler) {
        auto win = CCDirector::get()->getWinSize();
        auto sprite = ButtonSprite::create("Moded");
        sprite->setScale(0.7f);
        auto button = CCMenuItemSpriteExtra::create(sprite, target, handler);
        auto menu = CCMenu::create();
        menu->addChild(button);
        menu->setPosition({win.width - 50.f, win.height - 25.f});
        return menu;
    }
}

$on_mod(Loaded) {
    log::info("Moded {} by HoangPhuccGD loaded", Mod::get()->getVersion().toVString());
    log::info("Join the community: https://discord.gg/xppM27hKrt");
}

// ---------------------------------------------------------------------
// Moded panel button: main menu
// ---------------------------------------------------------------------
class $modify(ModedMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        this->addChild(moded::makeButtonMenu(this, menu_selector(ModedMenuLayer::onModed)));
        return true;
    }

    void onModed(CCObject*) {
        openSettingsPopup(Mod::get(), false);
    }
};

// ---------------------------------------------------------------------
// Moded panel button: pause menu
// ---------------------------------------------------------------------
class $modify(ModedPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        this->addChild(moded::makeButtonMenu(this, menu_selector(ModedPauseLayer::onModed)));
    }

    void onModed(CCObject*) {
        openSettingsPopup(Mod::get(), false);
    }
};

// ---------------------------------------------------------------------
// Noclip + Show Hitboxes
// ---------------------------------------------------------------------
class $modify(ModedPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // Keep the anti-cheat spike deadly so the level's self-destruct still works.
        if (moded::on("noclip") && object != m_anticheatSpike) {
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (moded::on("hitboxes")) {
            m_isDebugDrawEnabled = true;
            this->updateDebugDraw();
        }
    }
};

// ---------------------------------------------------------------------
// Speedhack
// ---------------------------------------------------------------------
class $modify(ModedScheduler, CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt * moded::speed());
    }
};

// ---------------------------------------------------------------------
// Unlock All Icons & Colors
// ---------------------------------------------------------------------
class $modify(ModedGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        return moded::on("unlock-all") || GameManager::isIconUnlocked(id, type);
    }

    bool isColorUnlocked(int id, UnlockType type) {
        return moded::on("unlock-all") || GameManager::isColorUnlocked(id, type);
    }
};

// ---------------------------------------------------------------------
// Safe Mode: never save progress while cheating
// ---------------------------------------------------------------------
class $modify(ModedLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (moded::on("safe-mode") && moded::cheating()) {
            log::info("Moded Safe Mode: progress not saved ({}%)", percent);
            return;
        }
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};
