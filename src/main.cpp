// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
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
        return on("noclip") || on("hitboxes") || speed() != 1.f;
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
// The neon artwork lives in resources/moded-*.png. If a sprite is missing, plain colored
// shapes are used instead, so the panel always works.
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

    static ccColor3B pink() { return ccc3(255, 85, 165); }
    static ccColor3B cyan() { return ccc3(110, 235, 255); }
    static ccColor3B white() { return ccc3(255, 255, 255); }

    static CCSprite* sprite(char const* name) {
        return CCSprite::create(fmt::format("{}/{}", Mod::get()->getID(), name).c_str());
    }

    bool init() {
        if (!Popup::init(440.f, 270.f)) return false;
        this->setID("moded-panel"_spr);
        m_buttonMenu->setZOrder(10);

        // neon frame replaces the brown GD frame
        if (auto frame = sprite("moded-frame.png")) {
            if (auto bg = m_mainLayer->getChildByType<CCScale9Sprite>(0)) bg->setVisible(false);
            m_mainLayer->addChildAtPosition(frame, Anchor::Center);
        }

        // dark content panel behind the page
        if (auto content = sprite("moded-content.png")) {
            m_mainLayer->addChildAtPosition(content, Anchor::Center, ccp(55.f, -8.f));
        } else {
            auto panel = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
            panel->setContentSize({300.f, 205.f});
            panel->setColor(ccc3(0, 0, 0));
            panel->setOpacity(90);
            m_mainLayer->addChildAtPosition(panel, Anchor::Center, ccp(55.f, -8.f));
        }

        // title plate + title
        auto plate = sprite("moded-title.png");
        if (plate) m_mainLayer->addChildAtPosition(plate, Anchor::Center, ccp(0.f, 124.f));

        auto title = CCLabelBMFont::create("Moded", "goldFont.fnt");
        title->setScale(0.8f);
        m_mainLayer->addChildAtPosition(title, Anchor::Center, ccp(0.f, plate ? 122.f : 118.f));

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

    // Small neon-outlined button with centered text
    CCMenuItemSpriteExtra* addPill(char const* text, CCSize size, ccColor3B edge, ccColor3B fill, int tag, SEL_MenuHandler cb, CCPoint offset) {
        auto node = CCNode::create();
        node->setContentSize(size);
        CCPoint center = {size.width / 2, size.height / 2};

        auto layer = [&](CCSize s, ccColor3B color, GLubyte opacity) {
            auto spr = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
            spr->setContentSize(s);
            spr->setColor(color);
            spr->setOpacity(opacity);
            spr->setPosition(center);
            node->addChild(spr);
        };
        layer(CCSize(size.width + 8.f, size.height + 8.f), edge, 45);   // glow
        layer(size, edge, 255);                                         // outline
        layer(CCSize(size.width - 3.f, size.height - 3.f), fill, 255);  // fill

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.5f);
        label->limitLabelWidth(size.width - 12.f, 0.5f, 0.1f);
        label->setPosition(center);
        node->addChild(label);

        auto button = CCMenuItemSpriteExtra::create(node, this, cb);
        button->setTag(tag);
        this->place(button, m_buttonMenu, offset);
        return button;
    }

    void addTab(int i) {
        bool selected = (i == m_tab);
        bool red = TABS[i].red;
        CCPoint offset = ccp(-155.f, 85.f - i * 35.f);

        char const* file = red
            ? (selected ? "moded-tab-pink-on.png" : "moded-tab-pink.png")
            : (selected ? "moded-tab-cyan-on.png" : "moded-tab-cyan.png");

        auto back = sprite(file);
        if (!back) {
            // plain fallback
            ccColor3B edge = red ? ccc3(255, 70, 190) : ccc3(0, 215, 255);
            ccColor3B fill = selected ? (red ? ccc3(150, 45, 210) : ccc3(20, 100, 200)) : ccc3(10, 18, 55);
            this->addPill(TABS[i].name, CCSize(100.f, 28.f), edge, fill, i, menu_selector(ModedPopup::onTab), offset);
            return;
        }

        auto size = back->getContentSize();
        auto label = CCLabelBMFont::create(TABS[i].name, "bigFont.fnt");
        label->setColor((red && !selected) ? ccc3(255, 150, 230) : white());
        label->setScale(0.5f);
        label->limitLabelWidth(size.width - 28.f, 0.5f, 0.1f);
        label->setPosition({size.width / 2, size.height / 2});
        back->addChild(label);

        auto button = CCMenuItemSpriteExtra::create(back, this, menu_selector(ModedPopup::onTab));
        button->setTag(i);
        this->place(button, m_buttonMenu, offset);
    }

    void addToggle(char const* id, char const* text, float y, bool red = false) {
        auto toggler = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModedPopup::onToggle), 0.7f);
        toggler->setID(id);
        toggler->toggle(moded::on(id));
        this->place(toggler, m_buttonMenu, ccp(-75.f, y));
        this->addLabel(text, ccp(-52.f, y), 0.45f, true, red ? pink() : white());
    }

    void addHeader(char const* text, bool red) {
        this->addLabel(text, ccp(55.f, 82.f), 0.4f, false, red ? pink() : cyan());
    }

    void addFooter(char const* text, bool red = false) {
        auto label = this->addLabel(text, ccp(55.f, -82.f), 0.3f, false, red ? pink() : white());
        label->limitLabelWidth(260.f, 0.3f, 0.1f);
    }

    static std::string speedText() {
        return fmt::format("{:.2f}x", Mod::get()->getSettingValue<double>("speed"));
    }

    // --- building -----------------------------------------------------
    void build() {
        for (int i = 0; i < 6; ++i) this->addTab(i);

        ccColor3B edge = ccc3(0, 215, 255);
        ccColor3B navy = ccc3(8, 20, 62);

        switch (m_tab) {
            case 0: // Hacks: can get you banned
                this->addHeader("Hacks - may get you banned", true);
                this->addToggle("safe-mode", "Safe Mode", 52.f);
                this->addToggle("noclip", "Noclip", 20.f, true);
                this->addToggle("hitboxes", "Show Hitboxes", -12.f, true);
                this->addFooter("Safe Mode: no progress is saved while hacks are on");
                break;

            case 1: // Decorate: visual only
                this->addHeader("Decorate - visual changes only", false);
                this->addToggle("unlock-all", "Unlock All Icons & Colors", 52.f);
                this->addFooter("Decorate mods only change how things look");
                break;

            case 2: // Safe: harmless helpers
                this->addHeader("Safe - harmless helpers", false);
                this->addLabel("More safe mods are coming soon", ccp(55.f, 20.f), 0.4f, false, white());
                this->addFooter("Safe mods never put your account at risk");
                break;

            case 3: // SpeedHack: can get you banned
                this->addHeader("SpeedHack - may get you banned", true);
                this->addToggle("speedhack", "Enable SpeedHack", 52.f, true);
                this->addLabel("Speed multiplier", ccp(55.f, 24.f), 0.4f, false, cyan());
                this->addPill("-", CCSize(44.f, 28.f), edge, navy, -10, menu_selector(ModedPopup::onSpeedStep), ccp(-15.f, -2.f));
                m_speedLabel = this->addLabel(speedText().c_str(), ccp(55.f, -2.f), 0.8f, false, white(), "goldFont.fnt");
                this->addPill("+", CCSize(44.f, 28.f), edge, navy, 10, menu_selector(ModedPopup::onSpeedStep), ccp(125.f, -2.f));
                this->addPill("0.5x", CCSize(52.f, 26.f), edge, navy, 50, menu_selector(ModedPopup::onSpeedPreset), ccp(-38.f, -40.f));
                this->addPill("1x", CCSize(52.f, 26.f), edge, navy, 100, menu_selector(ModedPopup::onSpeedPreset), ccp(24.f, -40.f));
                this->addPill("2x", CCSize(52.f, 26.f), edge, navy, 200, menu_selector(ModedPopup::onSpeedPreset), ccp(86.f, -40.f));
                this->addPill("5x", CCSize(52.f, 26.f), edge, navy, 500, menu_selector(ModedPopup::onSpeedPreset), ccp(148.f, -40.f));
                this->addFooter("SpeedHack can get your account banned", true);
                break;

            case 4: // Labels: shown in the corner while playing
                this->addHeader("Labels - shown in the corner", false);
                this->addToggle("show-fps", "FPS counter", 52.f);
                this->addToggle("show-cps", "CPS counter", 20.f);
                this->addToggle("show-attempt", "Attempt counter", -12.f);
                this->addFooter("Labels only show info while you play");
                break;

            default: { // Info
                auto name = fmt::format("Moded {}", Mod::get()->getVersion().toVString());
                this->addLabel(name.c_str(), ccp(55.f, 56.f), 0.8f, false, white(), "goldFont.fnt");
                this->addLabel("by HoangPhuccGD", ccp(55.f, 26.f), 0.5f, false);
                this->addPill("Discord", CCSize(130.f, 28.f), ccc3(130, 140, 255), ccc3(60, 70, 200), 0, menu_selector(ModedPopup::onDiscord), ccp(55.f, -8.f));
                this->addLabel("discord.gg/xppM27hKrt", ccp(55.f, -34.f), 0.4f, false, cyan());
                this->addFooter("Hacks may get you banned - use them at your own risk", true);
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
// Floating round button (same startup logic as v1.2.1)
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
            log::info("Moded: floating button created");
        }

        button->removeFromParent();
        scene->addChild(button, 10000);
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
