// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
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
#include <string>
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

    // Anything that Safe Mode treats as a hack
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

    // --- corner labels (FPS / CPS / Attempt) and how they look ---
    inline constexpr char const* LABEL_IDS[3] = {"fps", "cps", "attempt"};
    inline constexpr char const* LABEL_NAMES[3] = {"FPS counter", "CPS counter", "Attempt counter"};
    inline constexpr char const* LABEL_SETTINGS[3] = {"show-fps", "show-cps", "show-attempt"};
    inline constexpr char const* CORNER_NAMES[4] = {"Top Left", "Top Right", "Bottom Left", "Bottom Right"};
    inline constexpr char const* COLOR_NAMES[8] = {"White", "Cyan", "Pink", "Green", "Yellow", "Orange", "Purple", "Red"};

    inline ccColor3B paletteColor(int i) {
        static ccColor3B const palette[8] = {
            ccc3(255, 255, 255), ccc3(110, 235, 255), ccc3(255, 85, 165), ccc3(110, 255, 140),
            ccc3(255, 225, 90), ccc3(255, 160, 60), ccc3(190, 120, 255), ccc3(255, 70, 70),
        };
        return palette[((i % 8) + 8) % 8];
    }

    struct LabelStyle {
        int corner = 0;      // 0 TL, 1 TR, 2 BL, 3 BR
        float scale = 0.4f;
        int opacity = 70;    // percent
        int color = 0;       // palette index
    };

    inline LabelStyle& style(int i) {
        static LabelStyle styles[3];
        return styles[i];
    }

    inline std::string styleKey(int i, char const* what) {
        return fmt::format("label-{}-{}", LABEL_IDS[i], what);
    }

    inline void loadStyles() {
        auto mod = Mod::get();
        for (int i = 0; i < 3; ++i) {
            auto& s = style(i);
            s.corner = std::clamp(mod->getSavedValue<int>(styleKey(i, "corner"), 0), 0, 3);
            s.scale = std::clamp(static_cast<float>(mod->getSavedValue<double>(styleKey(i, "scale"), 0.4)), 0.2f, 1.0f);
            s.opacity = std::clamp(mod->getSavedValue<int>(styleKey(i, "opacity"), 70), 10, 100);
            s.color = std::clamp(mod->getSavedValue<int>(styleKey(i, "color"), 0), 0, 7);
        }
    }

    inline void saveStyle(int i) {
        auto mod = Mod::get();
        auto& s = style(i);
        mod->setSavedValue<int>(styleKey(i, "corner"), s.corner);
        mod->setSavedValue<double>(styleKey(i, "scale"), static_cast<double>(s.scale));
        mod->setSavedValue<int>(styleKey(i, "opacity"), s.opacity);
        mod->setSavedValue<int>(styleKey(i, "color"), s.color);
    }
}

$on_mod(Loaded) {
    moded::loadStyles();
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
    int m_sub = -1;  // Labels tab: -1 = list, 0..2 = editing that label
    std::vector<CCNode*> m_nodes;
    CCLabelBMFont* m_speedLabel = nullptr;

    static ccColor3B pink() { return ccc3(255, 85, 165); }
    static ccColor3B cyan() { return ccc3(110, 235, 255); }
    static ccColor3B white() { return ccc3(255, 255, 255); }
    static ccColor3B edgeColor() { return ccc3(0, 215, 255); }
    static ccColor3B navyColor() { return ccc3(8, 20, 62); }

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
    CCMenuItemSpriteExtra* addPill(char const* text, CCSize size, ccColor3B edge, ccColor3B fill, int tag, SEL_MenuHandler cb, CCPoint offset, ccColor3B textColor = ccc3(255, 255, 255)) {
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
        label->setColor(textColor);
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
            ccColor3B edge = red ? ccc3(255, 70, 190) : edgeColor();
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

    // --- Labels tab ---------------------------------------------------
    void buildLabelList() {
        this->addHeader("Labels - shown in the corner", false);
        for (int i = 0; i < 3; ++i) {
            float y = 52.f - i * 32.f;
            this->addToggle(moded::LABEL_SETTINGS[i], moded::LABEL_NAMES[i], y);
            this->addPill("Edit", CCSize(56.f, 24.f), edgeColor(), navyColor(), i, menu_selector(ModedPopup::onLabelEdit), ccp(150.f, y));
        }
        this->addFooter("Tap Edit to change position, size, opacity and color");
    }

    void buildLabelEditor(int i) {
        auto& s = moded::style(i);
        auto adjust = menu_selector(ModedPopup::onLabelAdjust);

        this->addPill("< Back", CCSize(60.f, 22.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onLabelBack), ccp(-52.f, 82.f));
        auto title = fmt::format("{} - customize", moded::LABEL_NAMES[i]);
        this->addLabel(title.c_str(), ccp(85.f, 82.f), 0.38f, false, cyan());

        float rows[4] = {54.f, 26.f, -2.f, -30.f};

        this->addLabel("Position", ccp(-85.f, rows[0]), 0.45f, true);
        this->addPill(moded::CORNER_NAMES[s.corner], CCSize(110.f, 24.f), edgeColor(), navyColor(), i * 10 + 4, adjust, ccp(110.f, rows[0]));

        this->addLabel("Size", ccp(-85.f, rows[1]), 0.45f, true);
        this->addPill("-", CCSize(34.f, 24.f), edgeColor(), navyColor(), i * 10 + 0, adjust, ccp(70.f, rows[1]));
        this->addLabel(fmt::format("{:.2f}", s.scale).c_str(), ccp(110.f, rows[1]), 0.55f, false, white(), "goldFont.fnt");
        this->addPill("+", CCSize(34.f, 24.f), edgeColor(), navyColor(), i * 10 + 1, adjust, ccp(150.f, rows[1]));

        this->addLabel("Opacity", ccp(-85.f, rows[2]), 0.45f, true);
        this->addPill("-", CCSize(34.f, 24.f), edgeColor(), navyColor(), i * 10 + 2, adjust, ccp(70.f, rows[2]));
        this->addLabel(fmt::format("{}%", s.opacity).c_str(), ccp(110.f, rows[2]), 0.55f, false, white(), "goldFont.fnt");
        this->addPill("+", CCSize(34.f, 24.f), edgeColor(), navyColor(), i * 10 + 3, adjust, ccp(150.f, rows[2]));

        this->addLabel("Color", ccp(-85.f, rows[3]), 0.45f, true);
        this->addPill(moded::COLOR_NAMES[s.color], CCSize(110.f, 24.f), edgeColor(), navyColor(), i * 10 + 5, adjust, ccp(110.f, rows[3]), moded::paletteColor(s.color));

        // live preview
        static char const* samples[3] = {"FPS: 60", "CPS: 8", "Attempt: 12"};
        auto preview = this->addLabel(samples[i], ccp(80.f, -52.f), s.scale, false, moded::paletteColor(s.color));
        preview->setOpacity(static_cast<GLubyte>(s.opacity * 255 / 100));
        preview->limitLabelWidth(240.f, s.scale, 0.1f);

        this->addFooter("Changes apply to the next level you play");
    }

    // --- building -----------------------------------------------------
    void build() {
        for (int i = 0; i < 6; ++i) this->addTab(i);

        ccColor3B edge = edgeColor();
        ccColor3B navy = navyColor();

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

            case 4: // Labels
                if (m_sub < 0) this->buildLabelList();
                else this->buildLabelEditor(m_sub);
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

    void rebuildNextFrame() {
        // never delete the button that is being pressed: rebuild on the next frame
        this->scheduleOnce(schedule_selector(ModedPopup::onRebuild), 0.f);
    }

    // --- callbacks ----------------------------------------------------
    void onTab(CCObject* sender) {
        m_tab = static_cast<CCNode*>(sender)->getTag();
        m_sub = -1;
        this->rebuildNextFrame();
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

    void onLabelEdit(CCObject* sender) {
        m_sub = static_cast<CCNode*>(sender)->getTag();
        this->rebuildNextFrame();
    }

    void onLabelBack(CCObject*) {
        m_sub = -1;
        this->rebuildNextFrame();
    }

    // tag = label * 10 + action: 0 size-, 1 size+, 2 opacity-, 3 opacity+, 4 corner, 5 color
    void onLabelAdjust(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        int i = std::clamp(tag / 10, 0, 2);
        auto& s = moded::style(i);

        switch (tag % 10) {
            case 0: s.scale = std::clamp(std::round((s.scale - 0.05f) * 20.f) / 20.f, 0.2f, 1.0f); break;
            case 1: s.scale = std::clamp(std::round((s.scale + 0.05f) * 20.f) / 20.f, 0.2f, 1.0f); break;
            case 2: s.opacity = std::clamp(s.opacity - 10, 10, 100); break;
            case 3: s.opacity = std::clamp(s.opacity + 10, 10, 100); break;
            case 4: s.corner = (s.corner + 1) % 4; break;
            case 5: s.color = (s.color + 1) % 8; break;
            default: break;
        }
        moded::saveStyle(i);
        this->rebuildNextFrame();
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
// Floating round button
//   - visible in menus
//   - hidden (and not clickable) while you are playing a level
//   - visible again while the game is paused
// ---------------------------------------------------------------------
class ModedButton : public CCNode {
protected:
    CCMenu* m_menu = nullptr;

    bool init() {
        if (!CCNode::init()) return false;

        auto win = CCDirector::get()->getWinSize();
        auto label = CCLabelBMFont::create(">_", "bigFont.fnt");
        label->setScale(0.6f);
        auto circle = CircleButtonSprite::create(label, CircleBaseColor::Green, CircleBaseSize::Small);
        auto item = CCMenuItemSpriteExtra::create(circle, this, menu_selector(ModedButton::onOpen));
        item->setPosition({30.f, win.height * 0.6f});

        m_menu = CCMenu::create();
        m_menu->setPosition({0.f, 0.f});
        m_menu->addChild(item);
        this->addChild(m_menu);
        return true;
    }

    // the director removes the button from old scenes (which stops its scheduled update),
    // so the update is scheduled again every time it enters a scene
    void onEnter() override {
        CCNode::onEnter();
        this->scheduleUpdate();
        this->refreshVisibility();
    }

    void update(float) override {
        this->refreshVisibility();
    }

    void refreshVisibility() {
        if (!m_menu) return;

        bool show = true;
        if (PlayLayer::get() || LevelEditorLayer::get()) {
            // in a level: only while the pause menu is open
            auto scene = CCDirector::get()->getRunningScene();
            show = scene && (scene->getChildByType<PauseLayer>(0) != nullptr ||
                             scene->getChildByType<EditorPauseLayer>(0) != nullptr);
        }

        if (m_menu->isVisible() != show) {
            m_menu->setVisible(show);
            m_menu->setEnabled(show);
        }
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
// Show Hitboxes (draw call): make sure the game draws them while the hack is on
// ---------------------------------------------------------------------
class $modify(ModedBaseLayer, GJBaseGameLayer) {
    void updateDebugDraw() {
        if (!moded::on("hitboxes")) {
            GJBaseGameLayer::updateDebugDraw();
            return;
        }

        m_isDebugDrawEnabled = true;
        auto gm = GameManager::get();
        bool old = gm->getGameVariable("0166");
        gm->setGameVariable("0166", true);
        GJBaseGameLayer::updateDebugDraw();
        gm->setGameVariable("0166", old);
    }
};

// ---------------------------------------------------------------------
// Noclip + Show Hitboxes + corner labels (FPS / CPS / Attempt)
// ---------------------------------------------------------------------
class $modify(ModedPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* labels[3] = {nullptr, nullptr, nullptr};
        std::string text[3];
        std::string fpsText = "FPS: --";
        int frames = 0;
        int attemptCount = 0;
        bool hitboxesOn = false;
        moded::Clock::time_point last = moded::Clock::now();
    };

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->attemptCount++;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // Keep the anti-cheat spike deadly so the level's self-destruct still works.
        if (moded::on("noclip") && object != m_anticheatSpike) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                log::info("Moded: Noclip blocked a death");
            }
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        // Show Hitboxes: the game only draws them when its debug draw flag is on
        if (moded::on("hitboxes")) {
            if (!m_fields->hitboxesOn) {
                m_fields->hitboxesOn = true;
                log::info("Moded: Show Hitboxes active");
            }
            m_isDebugDrawEnabled = true;
            this->updateDebugDraw();
        } else if (m_fields->hitboxesOn) {
            m_fields->hitboxesOn = false;
            m_isDebugDrawEnabled = false;
            this->updateDebugDraw();
        }

        this->updateModedLabels();
    }

    // the labels are created the first time they are needed
    void ensureLabels() {
        if (m_fields->labels[0] || !m_uiLayer) return;
        for (int i = 0; i < 3; ++i) {
            auto label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setVisible(false);
            m_uiLayer->addChild(label, 100);
            m_fields->labels[i] = label;
        }
        log::info("Moded: corner labels created");
    }

    void updateModedLabels() {
        this->ensureLabels();
        auto f = m_fields.self();
        if (!f->labels[0]) return;

        // FPS is measured in real time, so it stays correct with SpeedHack
        f->frames++;
        auto now = moded::Clock::now();
        double elapsed = std::chrono::duration<double>(now - f->last).count();
        if (elapsed >= 0.5) {
            f->fpsText = fmt::format("FPS: {}", static_cast<int>(std::round(f->frames / elapsed)));
            f->frames = 0;
            f->last = now;
        }

        std::string texts[3] = {
            f->fpsText,
            fmt::format("CPS: {}", moded::cps()),
            fmt::format("Attempt: {}", std::max(1, f->attemptCount)),
        };

        auto win = CCDirector::get()->getWinSize();
        float stacked[4] = {0.f, 0.f, 0.f, 0.f};  // height already used in each corner

        for (int i = 0; i < 3; ++i) {
            auto label = f->labels[i];
            bool show = moded::on(moded::LABEL_SETTINGS[i]);
            label->setVisible(show);
            if (!show) continue;

            if (f->text[i] != texts[i]) {
                f->text[i] = texts[i];
                label->setString(texts[i].c_str());
            }

            auto const& s = moded::style(i);
            bool right = (s.corner == 1 || s.corner == 3);
            bool top = (s.corner == 0 || s.corner == 1);
            float lineHeight = 36.f * s.scale;

            label->setScale(s.scale);
            label->setOpacity(static_cast<GLubyte>(s.opacity * 255 / 100));
            label->setColor(moded::paletteColor(s.color));
            label->setAnchorPoint({right ? 1.f : 0.f, 0.5f});

            float x = right ? win.width - 8.f : 8.f;
            float y = top ? win.height - 8.f - stacked[s.corner] - lineHeight / 2
                          : 8.f + stacked[s.corner] + lineHeight / 2;
            label->setPosition({x, y});
            stacked[s.corner] += lineHeight + 2.f;
        }
    }
};

// ---------------------------------------------------------------------
// SpeedHack
// ---------------------------------------------------------------------
class $modify(ModedScheduler, CCScheduler) {
    void update(float dt) {
        float speed = moded::speed();
        if (speed != 1.f) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                log::info("Moded: SpeedHack active ({}x)", speed);
            }
        }
        CCScheduler::update(dt * speed);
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
