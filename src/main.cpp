// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

namespace moded {
    inline constexpr auto DISCORD = "https://discord.gg/xppM27hKrt";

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
}

$on_mod(Loaded) {
    log::info("Moded {} by HoangPhuccGD loaded", Mod::get()->getVersion().toVString());
    log::info("Join the community: {}", moded::DISCORD);
}

// ---------------------------------------------------------------------
// Moded panel (tabs on the left, toggles on the right)
// ---------------------------------------------------------------------
class ModedPopup : public Popup {
protected:
    int m_tab = 0;
    std::vector<CCNode*> m_nodes;
    CCLabelBMFont* m_speedLabel = nullptr;

    bool init() {
        if (!Popup::init(440.f, 270.f)) return false;
        this->setID("moded-panel"_spr);

        auto title = CCLabelBMFont::create("Moded", "goldFont.fnt");
        title->setScale(0.8f);
        m_mainLayer->addChildAtPosition(title, Anchor::Center, ccp(0.f, 118.f));

        this->build();
        return true;
    }

    // --- helpers ------------------------------------------------------
    void place(CCNode* node, CCNode* parent, CCPoint offset) {
        parent->addChildAtPosition(node, Anchor::Center, offset);
        m_nodes.push_back(node);
    }

    CCLabelBMFont* addLabel(char const* text, CCPoint offset, float scale, bool left, char const* font = "bigFont.fnt") {
        auto label = CCLabelBMFont::create(text, font);
        label->setScale(scale);
        if (left) label->setAnchorPoint({0.f, 0.5f});
        this->place(label, m_mainLayer, offset);
        return label;
    }

    CCMenuItemSpriteExtra* addButton(char const* text, int width, float scale, int tag, SEL_MenuHandler cb, CCPoint offset, bool selected = false) {
        auto sprite = ButtonSprite::create(
            text, width, true, "bigFont.fnt",
            selected ? "GJ_button_02.png" : "GJ_button_01.png", 30.f, scale
        );
        auto button = CCMenuItemSpriteExtra::create(sprite, this, cb);
        button->setTag(tag);
        this->place(button, m_buttonMenu, offset);
        return button;
    }

    void addToggle(char const* id, char const* text, float y) {
        auto toggler = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModedPopup::onToggle), 0.7f);
        toggler->setID(id);
        toggler->toggle(moded::on(id));
        this->place(toggler, m_buttonMenu, ccp(-70.f, y));
        this->addLabel(text, ccp(-45.f, y), 0.5f, true);
    }

    static std::string speedText() {
        return fmt::format("{:.2f}x", Mod::get()->getSettingValue<double>("speed"));
    }

    // --- building -----------------------------------------------------
    void build() {
        static char const* names[4] = {"Level", "Speed", "Icons", "Info"};
        for (int i = 0; i < 4; ++i) {
            this->addButton(names[i], 130, 0.7f, i, menu_selector(ModedPopup::onTab), ccp(-160.f, 70.f - i * 42.f), i == m_tab);
        }

        if (m_tab == 0) {
            this->addToggle("noclip", "Noclip", 70.f);
            this->addToggle("hitboxes", "Show Hitboxes", 25.f);
            this->addToggle("safe-mode", "Safe Mode", -20.f);
            this->addLabel("Safe Mode: no progress is saved while cheating", ccp(-90.f, -62.f), 0.3f, true);
        }
        else if (m_tab == 1) {
            this->addToggle("speedhack", "Enable Speedhack", 70.f);
            this->addLabel("Speed multiplier", ccp(55.f, 28.f), 0.45f, false);
            this->addButton("-", 40, 0.8f, -10, menu_selector(ModedPopup::onSpeedStep), ccp(-30.f, -5.f));
            m_speedLabel = this->addLabel(speedText().c_str(), ccp(55.f, -5.f), 0.8f, false, "goldFont.fnt");
            this->addButton("+", 40, 0.8f, 10, menu_selector(ModedPopup::onSpeedStep), ccp(140.f, -5.f));
            this->addButton("0.5x", 70, 0.6f, 50, menu_selector(ModedPopup::onSpeedPreset), ccp(-30.f, -50.f));
            this->addButton("1x", 70, 0.6f, 100, menu_selector(ModedPopup::onSpeedPreset), ccp(25.f, -50.f));
            this->addButton("2x", 70, 0.6f, 200, menu_selector(ModedPopup::onSpeedPreset), ccp(80.f, -50.f));
            this->addButton("5x", 70, 0.6f, 500, menu_selector(ModedPopup::onSpeedPreset), ccp(135.f, -50.f));
        }
        else if (m_tab == 2) {
            this->addToggle("unlock-all", "Unlock All Icons & Colors", 70.f);
        }
        else {
            auto name = fmt::format("Moded {}", Mod::get()->getVersion().toVString());
            this->addLabel(name.c_str(), ccp(55.f, 60.f), 0.8f, false, "goldFont.fnt");
            this->addLabel("by HoangPhuccGD", ccp(55.f, 25.f), 0.5f, false);
            this->addButton("Discord", 140, 0.8f, 0, menu_selector(ModedPopup::onDiscord), ccp(55.f, -20.f));
            this->addLabel("discord.gg/xppM27hKrt", ccp(55.f, -55.f), 0.4f, false);
        }
    }

    // --- callbacks ----------------------------------------------------
    void onTab(CCObject* sender) {
        m_tab = static_cast<CCNode*>(sender)->getTag();
        // rebuild on the next frame so we never delete the button that is being pressed
        this->scheduleOnce(schedule_selector(ModedPopup::onRebuild), 0.f);
    }

    void onRebuild(float) {
        for (auto node : m_nodes) node->removeFromParent();
        m_nodes.clear();
        m_speedLabel = nullptr;
        this->build();
    }

    void onToggle(CCObject* sender) {
        auto toggler = static_cast<CCMenuItemToggler*>(sender);
        // GD flips the toggler after the callback, so the new value is the opposite of the current state
        Mod::get()->setSettingValue<bool>(toggler->getID(), !toggler->isToggled());
    }

    void setSpeed(double value) {
        value = std::clamp(std::round(value * 100.0) / 100.0, 0.1, 10.0);
        Mod::get()->setSettingValue<double>("speed", value);
        if (m_speedLabel) m_speedLabel->setString(speedText().c_str());
    }

    void onSpeedStep(CCObject* sender) {
        double step = static_cast<CCNode*>(sender)->getTag() / 100.0;
        this->setSpeed(Mod::get()->getSettingValue<double>("speed") + step);
    }

    void onSpeedPreset(CCObject* sender) {
        this->setSpeed(static_cast<CCNode*>(sender)->getTag() / 100.0);
    }

    void onDiscord(CCObject*) {
        CCApplication::sharedApplication()->openURL(moded::DISCORD);
    }

public:
    static ModedPopup* create() {
        auto ret = new ModedPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---------------------------------------------------------------------
// Floating round button (stays on screen in menus and in levels)
// ---------------------------------------------------------------------
class ModedButton : public CCNode {
protected:
    bool init() {
        if (!CCNode::init()) return false;

        auto win = CCDirector::get()->getWinSize();
        auto label = CCLabelBMFont::create(">_", "bigFont.fnt");
        label->setScale(0.6f);
        auto circle = CircleButtonSprite::create(label, CircleBaseColor::Green, CircleBaseSize::Small);
        auto item = CCMenuItemSpriteExtra::create(circle, this, menu_selector(ModedButton::onOpen));
        item->setPosition({30.f, win.height * 0.6f});

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->addChild(item);
        this->addChild(menu);
        return true;
    }

    void onOpen(CCObject*) {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || scene->getChildByID("moded-panel"_spr)) return;
        if (auto popup = ModedPopup::create()) popup->show();
    }

public:
    static ModedButton* create() {
        auto ret = new ModedButton();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// Keep one ModedButton alive and move it into every scene the game switches to
class $modify(ModedDirector, CCDirector) {
    void willSwitchToScene(CCScene* scene) {
        CCDirector::willSwitchToScene(scene);
        if (!scene) return;

        static ModedButton* button = nullptr;
        if (!button) {
            button = ModedButton::create();
            if (!button) return;
            button->retain();
        }

        button->removeFromParent();
        scene->addChild(button, 10000);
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
