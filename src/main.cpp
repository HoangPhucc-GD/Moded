// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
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

    // --- click tracking for the CPS label ---
    using Clock = std::chrono::steady_clock;

    inline std::deque<Clock::time_point>& clicks() {
        static std::deque<Clock::time_point> data;
        return data;
    }

    inline void recordClick() {
        clicks().push_back(Clock::now());
    }

    inline int cps() {
        auto now = Clock::now();
        auto& data = clicks();
        while (!data.empty() && now - data.front() > std::chrono::seconds(1)) {
            data.pop_front();
        }
        return static_cast<int>(data.size());
    }
}

$on_mod(Loaded) {
    log::info("Moded {} by HoangPhuccGD loaded", Mod::get()->getVersion().toVString());
    log::info("Join the community: {}", moded::DISCORD);
}

// ---------------------------------------------------------------------
// Moded panel: tabs on the left, content on the right
//   Hacks (red) | Decorate | Safe | SpeedHack (red) | Labels | Info
// ---------------------------------------------------------------------
class ModedPopup : public Popup {
protected:
    struct TabInfo {
        char const* name;
        bool red;
    };

    static constexpr TabInfo TABS[6] = {
        {"Hacks", true},
        {"Decorate", false},
        {"Safe", false},
        {"SpeedHack", true},
        {"Labels", false},
        {"Info", false},
    };

    int m_tab = 0;
    std::vector<CCNode*> m_nodes;
    CCLabelBMFont* m_speedLabel = nullptr;

    bool init() {
        if (!Popup::init(440.f, 270.f)) return false;
        this->setID("moded-panel"_spr);
        m_buttonMenu->setZOrder(10);

        auto title = CCLabelBMFont::create("Moded", "goldFont.fnt");
        title->setScale(0.8f);
        m_mainLayer->addChildAtPosition(title, Anchor::Center, ccp(0.f, 118.f));

        // dark panel behind the page content
        auto panel = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        panel->setContentSize({300.f, 205.f});
        panel->setColor(ccc3(0, 0, 0));
        panel->setOpacity(90);
        m_mainLayer->addChildAtPosition(panel, Anchor::Center, ccp(55.f, -8.f));

        this->build();
        return true;
    }

    // --- helpers ------------------------------------------------------
    void place(CCNode* node, CCNode* parent, CCPoint offset) {
        parent->addChildAtPosition(node, Anchor::Center, offset);
        m_nodes.push_back(node);
    }

    CCLabelBMFont* addLabel(char const* text, CCPoint offset, float scale, bool left, ccColor3B color = ccc3(255, 255, 255), char const* font = "bigFont.fnt") {
        auto label = CCLabelBMFont::create(text, font);
        label->setScale(scale);
        label->setColor(color);
        if (left) label->setAnchorPoint({0.f, 0.5f});
        this->place(label, m_mainLayer, offset);
        return label;
    }

    // Rounded colored button with centered text
    CCMenuItemSpriteExtra* addPill(char const* text, CCSize size, ccColor3B bg, GLubyte opacity, ccColor3B txt, int tag, SEL_MenuHandler cb, CCPoint offset) {
        auto node = CCNode::create();
        node->setContentSize(size);

        auto back = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
        back->setContentSize(size);
        back->setColor(bg);
        back->setOpacity(opacity);
        back->setPosition({size.width / 2, size.height / 2});
        node->addChild(back);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setColor(txt);
        label->setScale(0.5f);
        label->limitLabelWidth(size.width - 12.f, 0.5f, 0.1f);
        label->setPosition({size.width / 2, size.height / 2});
        node->addChild(label);

        auto button = CCMenuItemSpriteExtra::create(node, this, cb);
        button->setTag(tag);
        this->place(button, m_buttonMenu, offset);
        return button;
    }

    void addToggle(char const* id, char const* text, float y, bool red = false) {
        auto toggler = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModedPopup::onToggle), 0.7f);
        toggler->setID(id);
        toggler->toggle(moded::on(id));
        this->place(toggler, m_buttonMenu, ccp(-75.f, y));
        this->addLabel(text, ccp(-52.f, y), 0.45f, true, red ? ccc3(255, 90, 90) : ccc3(255, 255, 255));
    }

    void addHeader(char const* text, bool red) {
        this->addLabel(text, ccp(55.f, 82.f), 0.4f, false, red ? ccc3(255, 90, 90) : ccc3(120, 255, 140));
    }

    static std::string speedText() {
        return fmt::format("{:.2f}x", Mod::get()->getSettingValue<double>("speed"));
    }

    // --- building -----------------------------------------------------
    void build() {
        for (int i = 0; i < 6; ++i) {
            bool selected = (i == m_tab);
            bool red = TABS[i].red;
            ccColor3B bg = red
                ? (selected ? ccc3(210, 45, 45) : ccc3(110, 20, 20))
                : (selected ? ccc3(60, 190, 90) : ccc3(15, 15, 15));
            ccColor3B txt = (selected || !red) ? ccc3(255, 255, 255) : ccc3(255, 120, 120);
            this->addPill(
                TABS[i].name, CCSize(100.f, 28.f), bg, selected ? 255 : 170, txt,
                i, menu_selector(ModedPopup::onTab), ccp(-155.f, 85.f - i * 35.f)
            );
        }

        switch (m_tab) {
            case 0: // Hacks: can get you banned
                this->addHeader("Hacks - may get you banned", true);
                this->addToggle("safe-mode", "Safe Mode", 52.f);
                this->addToggle("noclip", "Noclip", 20.f, true);
                this->addLabel("Safe Mode: no progress is saved while hacks are on", ccp(-85.f, -80.f), 0.28f, true);
                break;

            case 1: // Decorate: visual only
                this->addHeader("Decorate - visual changes only", false);
                this->addToggle("unlock-all", "Unlock All Icons & Colors", 52.f);
                break;

            case 2: // Safe: harmless helpers
                this->addHeader("Safe - harmless helpers", false);
                this->addToggle("hitboxes", "Show Hitboxes", 52.f);
                break;

            case 3: // SpeedHack: can get you banned
                this->addHeader("SpeedHack - may get you banned", true);
                this->addToggle("speedhack", "Enable SpeedHack", 52.f, true);
                this->addLabel("Speed multiplier", ccp(55.f, 22.f), 0.4f, false);
                this->addPill("-", CCSize(44.f, 28.f), ccc3(60, 190, 90), 255, ccc3(255, 255, 255), -10, menu_selector(ModedPopup::onSpeedStep), ccp(-15.f, -8.f));
                m_speedLabel = this->addLabel(speedText().c_str(), ccp(55.f, -8.f), 0.8f, false, ccc3(255, 255, 255), "goldFont.fnt");
                this->addPill("+", CCSize(44.f, 28.f), ccc3(60, 190, 90), 255, ccc3(255, 255, 255), 10, menu_selector(ModedPopup::onSpeedStep), ccp(125.f, -8.f));
                this->addPill("0.5x", CCSize(52.f, 26.f), ccc3(50, 140, 230), 255, ccc3(255, 255, 255), 50, menu_selector(ModedPopup::onSpeedPreset), ccp(-38.f, -50.f));
                this->addPill("1x", CCSize(52.f, 26.f), ccc3(50, 140, 230), 255, ccc3(255, 255, 255), 100, menu_selector(ModedPopup::onSpeedPreset), ccp(24.f, -50.f));
                this->addPill("2x", CCSize(52.f, 26.f), ccc3(50, 140, 230), 255, ccc3(255, 255, 255), 200, menu_selector(ModedPopup::onSpeedPreset), ccp(86.f, -50.f));
                this->addPill("5x", CCSize(52.f, 26.f), ccc3(50, 140, 230), 255, ccc3(255, 255, 255), 500, menu_selector(ModedPopup::onSpeedPreset), ccp(148.f, -50.f));
                break;

            case 4: // Labels: shown in the corner while playing
                this->addHeader("Labels - shown in the corner", false);
                this->addToggle("show-fps", "FPS counter", 52.f);
                this->addToggle("show-cps", "CPS counter", 20.f);
                this->addToggle("show-attempt", "Attempt counter", -12.f);
                break;

            default: { // Info
                auto name = fmt::format("Moded {}", Mod::get()->getVersion().toVString());
                this->addLabel(name.c_str(), ccp(55.f, 58.f), 0.8f, false, ccc3(255, 255, 255), "goldFont.fnt");
                this->addLabel("by HoangPhuccGD", ccp(55.f, 28.f), 0.5f, false);
                this->addPill("Discord", CCSize(130.f, 28.f), ccc3(88, 101, 242), 255, ccc3(255, 255, 255), 0, menu_selector(ModedPopup::onDiscord), ccp(55.f, -8.f));
                this->addLabel("discord.gg/xppM27hKrt", ccp(55.f, -36.f), 0.4f, false);
                this->addLabel("Hacks and SpeedHack may get you banned.", ccp(55.f, -72.f), 0.3f, false, ccc3(255, 90, 90));
                this->addLabel("Use them at your own risk.", ccp(55.f, -84.f), 0.3f, false, ccc3(255, 90, 90));
                break;
            }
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
// Floating round button showing your in-game icon
// ---------------------------------------------------------------------
class ModedButton : public CCNode {
protected:
    CCMenu* m_menu = nullptr;

    bool init() {
        if (!CCNode::init()) return false;
        this->buildMenu();
        return true;
    }

    // Uses the player's cube icon when its texture is loaded, otherwise a ">_" label.
    CCNode* makeIcon() {
        auto gm = GameManager::get();
        int frame = gm->getPlayerFrame();
        auto name = fmt::format("player_{:02}_001.png", frame);

        if (CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name.c_str())) {
            if (auto icon = SimplePlayer::create(frame)) {
                icon->setColor(gm->colorForIdx(gm->getPlayerColor()));
                icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                if (gm->getPlayerGlow()) {
                    icon->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
                }
                icon->setScale(0.8f);
                return icon;
            }
        }

        auto label = CCLabelBMFont::create(">_", "bigFont.fnt");
        label->setScale(0.6f);
        return label;
    }

    void buildMenu() {
        if (m_menu) {
            m_menu->removeFromParent();
            m_menu = nullptr;
        }

        auto win = CCDirector::get()->getWinSize();
        auto circle = CircleButtonSprite::create(this->makeIcon(), CircleBaseColor::Green, CircleBaseSize::Small);
        auto item = CCMenuItemSpriteExtra::create(circle, this, menu_selector(ModedButton::onOpen));
        item->setPosition({30.f, win.height * 0.6f});

        m_menu = CCMenu::create();
        m_menu->setPosition({0.f, 0.f});
        m_menu->addChild(item);
        this->addChild(m_menu);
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

    // Called once the main menu is ready (icon textures are loaded by then)
    void refreshIcon() {
        this->buildMenu();
        log::info("Moded: floating button icon refreshed");
    }
};

static ModedButton* g_button = nullptr;

// The main menu only tells the button to show your icon; it never touches the scene
class $modify(ModedMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        if (g_button) g_button->refreshIcon();
        return true;
    }
};

// Create the button on the first scene switch and move it into every new scene
class $modify(ModedDirector, CCDirector) {
    void willSwitchToScene(CCScene* scene) {
        CCDirector::willSwitchToScene(scene);
        if (!scene) return;

        if (!g_button) {
            g_button = ModedButton::create();
            if (!g_button) return;
            g_button->retain();
            log::info("Moded: floating button created");
        }

        g_button->removeFromParentAndCleanup(false);
        scene->addChild(g_button, 10000);
    }
};

// ---------------------------------------------------------------------
// Click tracking (CPS label)
// ---------------------------------------------------------------------
class $modify(ModedPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton button) {
        if (button == PlayerButton::Jump) {
            auto pl = PlayLayer::get();
            if (pl && this == pl->m_player1) {
                moded::recordClick();
            }
        }
        return PlayerObject::pushButton(button);
    }
};

// ---------------------------------------------------------------------
// Noclip + Show Hitboxes + corner labels (FPS / CPS / Attempt)
// ---------------------------------------------------------------------
class $modify(ModedPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* fps = nullptr;
        CCLabelBMFont* cps = nullptr;
        CCLabelBMFont* attempt = nullptr;
        int frames = 0;
        int attemptCount = 0;
        moded::Clock::time_point last = moded::Clock::now();
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto make = [this]() {
            auto label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setScale(0.4f);
            label->setAnchorPoint({0.f, 0.5f});
            label->setOpacity(170);
            label->setVisible(false);
            m_uiLayer->addChild(label, 100);
            return label;
        };
        m_fields->fps = make();
        m_fields->cps = make();
        m_fields->attempt = make();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->attemptCount++;
    }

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
        this->updateModedLabels();
    }

    void updateModedLabels() {
        auto f = m_fields.self();

        // FPS is measured in real time, so it stays correct with SpeedHack
        f->frames++;
        auto now = moded::Clock::now();
        double elapsed = std::chrono::duration<double>(now - f->last).count();
        if (elapsed >= 0.5) {
            int fps = static_cast<int>(std::round(f->frames / elapsed));
            if (f->fps) f->fps->setString(fmt::format("FPS: {}", fps).c_str());
            f->frames = 0;
            f->last = now;
        }
        if (f->cps) f->cps->setString(fmt::format("CPS: {}", moded::cps()).c_str());
        if (f->attempt) f->attempt->setString(fmt::format("Attempt: {}", f->attemptCount).c_str());

        // stack the enabled labels in the top-left corner
        float y = CCDirector::get()->getWinSize().height - 12.f;
        auto put = [&](CCLabelBMFont* label, bool show) {
            if (!label) return;
            label->setVisible(show);
            if (show) {
                label->setPosition({8.f, y});
                y -= 14.f;
            }
        };
        put(f->fps, moded::on("show-fps"));
        put(f->cps, moded::on("show-cps"));
        put(f->attempt, moded::on("show-attempt"));
    }
};

// ---------------------------------------------------------------------
// SpeedHack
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
// Safe Mode: never save progress while hacking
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
