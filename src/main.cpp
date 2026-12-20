// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <deque>
#include <initializer_list>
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
        if (on("speed-level-only") && !PlayLayer::get()) return 1.f;
        return static_cast<float>(Mod::get()->getSettingValue<double>("speed"));
    }

    // Anything that Safe Mode treats as a hack
    inline bool cheating() {
        return on("noclip") || on("hitboxes") || speed() != 1.f;
    }

    // Settings that "Disable All Hacks" switches off
    inline constexpr char const* HACK_IDS[] = {
        "noclip", "noclip-autokill", "hitboxes", "hitbox-trail", "fps-bypass", "speedhack",
    };

    // --- click tracking for the CPS and Clicks labels ---
    using Clock = std::chrono::steady_clock;

    inline std::deque<Clock::time_point>& clicks() {
        static std::deque<Clock::time_point> data;
        return data;
    }

    inline int& totalClicks() {
        static int total = 0;
        return total;
    }

    inline int& attemptClicks() {
        static int total = 0;
        return total;
    }

    inline int& maxCps() {
        static int best = 0;
        return best;
    }

    inline int cps() {
        auto now = Clock::now();
        auto& data = clicks();
        while (!data.empty() && now - data.front() > std::chrono::seconds(1)) {
            data.pop_front();
        }
        return static_cast<int>(data.size());
    }

    inline void recordClick() {
        clicks().push_back(Clock::now());
        ++totalClicks();
        ++attemptClicks();
        maxCps() = std::max(maxCps(), cps());
    }

    inline Clock::time_point startTime() {
        static auto start = Clock::now();
        return start;
    }

    // --- colors ---
    inline ccColor3B hsv(float h, float s = 1.f, float v = 1.f) {
        h = std::fmod(h, 360.f);
        if (h < 0.f) h += 360.f;
        float c = v * s;
        float x = c * (1.f - std::abs(std::fmod(h / 60.f, 2.f) - 1.f));
        float m = v - c;
        float r = 0.f, g = 0.f, b = 0.f;
        if (h < 60.f)       { r = c; g = x; }
        else if (h < 120.f) { r = x; g = c; }
        else if (h < 180.f) { g = c; b = x; }
        else if (h < 240.f) { g = x; b = c; }
        else if (h < 300.f) { r = x; b = c; }
        else                { r = c; b = x; }
        auto to8 = [](float value) { return static_cast<GLubyte>(std::clamp(value * 255.f, 0.f, 255.f)); };
        return ccc3(to8(r + m), to8(g + m), to8(b + m));
    }

    // --- FPS Bypass: set the frame interval, restore the original one when it is turned off ---
    inline void applyFps() {
        static bool applied = false;
        static double original = 1.0 / 60.0;
        static double current = 0.0;

        auto director = CCDirector::get();
        auto app = CCApplication::sharedApplication();
        if (!director || !app) return;

        if (on("fps-bypass")) {
            if (!applied) {
                original = director->getAnimationInterval();
                applied = true;
                log::info("Moded: FPS Bypass active");
            }
            double fps = std::clamp(static_cast<double>(Mod::get()->getSettingValue<int64_t>("fps-value")), 30.0, 1000.0);
            double want = 1.0 / fps;
            if (current != want) {
                current = want;
                app->setAnimationInterval(want);
            }
        } else if (applied) {
            applied = false;
            current = 0.0;
            app->setAnimationInterval(original);
        }
    }

    // --- SpeedHack Audio: the music follows the speed multiplier ---
    inline void updateAudioPitch(float speedValue) {
        static bool changed = false;
        bool want = speedValue != 1.f && on("speed-audio");
        if (!want && !changed) return;

        auto engine = FMODAudioEngine::sharedEngine();
        if (!engine || !engine->m_backgroundMusicChannel) return;
        engine->m_backgroundMusicChannel->setPitch(want ? speedValue : 1.f);
        changed = want;
    }

    // --- corner labels and how they look ---
    inline constexpr int LABEL_COUNT = 17;
    inline constexpr char const* LABEL_IDS[LABEL_COUNT] = {
        "fps", "cps", "attempt", "percent", "clock", "accuracy", "deaths", "clicks", "session", "best", "level",
        "runtime", "totaldeaths", "maxcps", "jumps", "date", "frames",
    };
    inline constexpr char const* LABEL_NAMES[LABEL_COUNT] = {
        "FPS counter", "CPS counter", "Attempt counter", "Percentage", "Clock",
        "Noclip accuracy", "Noclip deaths", "Total clicks", "Session time", "Best run", "Level name",
        "Attempt time", "Total deaths", "Max CPS", "Attempt clicks", "Date", "Frame counter",
    };
    inline constexpr char const* LABEL_SETTINGS[LABEL_COUNT] = {
        "show-fps", "show-cps", "show-attempt", "show-percent", "show-clock",
        "show-accuracy", "show-deaths", "show-clicks", "show-session", "show-best", "show-level",
        "show-runtime", "show-totaldeaths", "show-maxcps", "show-jumps", "show-date", "show-frames",
    };
    inline constexpr char const* LABEL_SAMPLES[LABEL_COUNT] = {
        "FPS: 60", "CPS: 8", "Attempt: 12", "98.45%", "12:34",
        "Accuracy: 99.20%", "Deaths: 3", "Clicks: 142", "Time: 05:32", "Best: 87.5%", "Level Name",
        "Run: 12.34s", "Total Deaths: 27", "Max CPS: 14", "Jumps: 31", "2026-12-20", "Frame: 1234",
    };
    inline constexpr int LABELS_PER_PAGE = 6;
    inline constexpr char const* CORNER_NAMES[4] = {"Top Left", "Top Right", "Bottom Left", "Bottom Right"};
    inline constexpr char const* COLOR_NAMES[8] = {"White", "Cyan", "Pink", "Green", "Yellow", "Orange", "Purple", "Red"};
    inline constexpr char const* FONT_FILES[6] = {"bigFont.fnt", "goldFont.fnt", "chatFont.fnt", "gjFont01.fnt", "gjFont02.fnt", "gjFont03.fnt"};
    inline constexpr char const* FONT_NAMES[6] = {"Pusab", "Gold", "Chat", "Font 1", "Font 2", "Font 3"};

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
        int font = 0;        // FONT_FILES index
    };

    inline LabelStyle& style(int i) {
        static LabelStyle styles[LABEL_COUNT];
        return styles[i];
    }

    inline std::string styleKey(int i, char const* what) {
        return fmt::format("label-{}-{}", LABEL_IDS[i], what);
    }

    inline void loadStyles() {
        auto mod = Mod::get();
        for (int i = 0; i < LABEL_COUNT; ++i) {
            auto& s = style(i);
            s.corner = std::clamp(mod->getSavedValue<int>(styleKey(i, "corner"), 0), 0, 3);
            s.scale = std::clamp(static_cast<float>(mod->getSavedValue<double>(styleKey(i, "scale"), 0.4)), 0.2f, 1.0f);
            s.opacity = std::clamp(mod->getSavedValue<int>(styleKey(i, "opacity"), 70), 10, 100);
            s.color = std::clamp(mod->getSavedValue<int>(styleKey(i, "color"), 0), 0, 7);
            s.font = std::clamp(mod->getSavedValue<int>(styleKey(i, "font"), 0), 0, 5);
        }
    }

    inline void saveStyle(int i) {
        auto mod = Mod::get();
        auto& s = style(i);
        mod->setSavedValue<int>(styleKey(i, "corner"), s.corner);
        mod->setSavedValue<double>(styleKey(i, "scale"), static_cast<double>(s.scale));
        mod->setSavedValue<int>(styleKey(i, "opacity"), s.opacity);
        mod->setSavedValue<int>(styleKey(i, "color"), s.color);
        mod->setSavedValue<int>(styleKey(i, "font"), s.font);
    }

    inline void resetStyles() {
        for (int i = 0; i < LABEL_COUNT; ++i) {
            style(i) = LabelStyle{};
            saveStyle(i);
        }
    }

    // colors the hitbox drawing can use (Hacks tab, Hitbox options page)
    inline ccColor4F hitboxColor(int i) {
        static ccColor4F const colors[8] = {
            ccc4f(1.f, 0.9f, 0.15f, 1.f), ccc4f(1.f, 0.2f, 0.2f, 1.f), ccc4f(0.3f, 0.55f, 1.f, 1.f), ccc4f(0.2f, 0.9f, 1.f, 1.f),
            ccc4f(0.3f, 1.f, 0.45f, 1.f), ccc4f(1.f, 0.35f, 0.65f, 1.f), ccc4f(1.f, 0.65f, 0.2f, 1.f), ccc4f(1.f, 1.f, 1.f, 1.f),
        };
        return colors[((i % 8) + 8) % 8];
    }

    inline ccColor3B hitboxColor3(int i) {
        auto c = hitboxColor(i);
        return ccc3(static_cast<GLubyte>(c.r * 255.f), static_cast<GLubyte>(c.g * 255.f), static_cast<GLubyte>(c.b * 255.f));
    }

    inline CCLabelBMFont* makeLabel(char const* text, int font) {
        auto label = CCLabelBMFont::create(text, FONT_FILES[std::clamp(font, 0, 5)]);
        if (!label) label = CCLabelBMFont::create(text, "bigFont.fnt");
        return label;
    }

    // BEGIN-UI-DATA (plain C++ only, no Geode types)
    // --- panel pages: every tab is a list of pages, every page a header + a list of rows ---
    enum class RowKind { Toggle, Stepper, Presets, Cycle, Action };
    enum Act { ActNone = 0, ActDisableHacks = 1 };

    inline constexpr char const* HB_COLOR_NAMES[8] = {
        "Yellow", "Red", "Blue", "Cyan", "Green", "Pink", "Orange", "White",
    };

    struct Row {
        RowKind kind = RowKind::Toggle;
        char const* id = "";       // setting id
        char const* text = "";     // label shown in the panel
        bool red = false;
        bool isInt = false;
        bool colored = false;      // Cycle: draw the name in the hitbox color it selects
        int decimals = 2;
        double step = 0.0;
        double lo = 0.0;
        double hi = 0.0;
        char const* suffix = "";
        int count = 0;
        double presets[6] = {};
        char const* const* names = nullptr;  // Cycle: one name per value (0 .. count-1)
        int action = ActNone;
    };

    inline Row mkToggle(char const* id, char const* text, bool red = false) {
        Row r;
        r.kind = RowKind::Toggle;
        r.id = id;
        r.text = text;
        r.red = red;
        return r;
    }

    inline Row mkStepper(char const* id, char const* text, double step, double lo, double hi,
                         int decimals, char const* suffix, bool isInt = false, bool red = false) {
        Row r;
        r.kind = RowKind::Stepper;
        r.id = id;
        r.text = text;
        r.step = step;
        r.lo = lo;
        r.hi = hi;
        r.decimals = decimals;
        r.suffix = suffix;
        r.isInt = isInt;
        r.red = red;
        return r;
    }

    inline Row mkPresets(char const* id, std::initializer_list<double> values, double lo, double hi,
                         char const* suffix, bool isInt = false) {
        Row r;
        r.kind = RowKind::Presets;
        r.id = id;
        r.lo = lo;
        r.hi = hi;
        r.suffix = suffix;
        r.isInt = isInt;
        for (double v : values) {
            if (r.count < 6) r.presets[r.count++] = v;
        }
        return r;
    }

    // A button that cycles through a list of names; the setting is an int index (0 .. count-1)
    inline Row mkCycle(char const* id, char const* text, char const* const* names, int count, bool colored = false) {
        Row r;
        r.kind = RowKind::Cycle;
        r.id = id;
        r.text = text;
        r.names = names;
        r.count = count;
        r.lo = 0.0;
        r.hi = count - 1;
        r.isInt = true;
        r.colored = colored;
        return r;
    }

    inline Row mkAction(int action, char const* text, bool red = false) {
        Row r;
        r.kind = RowKind::Action;
        r.text = text;
        r.red = red;
        r.action = action;
        return r;
    }

    struct Page {
        char const* header;
        std::vector<Row> rows;  // at most 6
    };

    struct TabData {
        char const* footer;
        bool red;
        std::vector<Page> pages;
    };

    // Tabs 0-3 (Hacks, Decorate, Safe, SpeedHack). Labels (4) and Info (5) are built by hand.
    inline TabData const& tabData(int tab) {
        static TabData const data[4] = {
            // 0 - Hacks (red)
            {
                "Safe Mode: no progress is saved while hacks are on",
                true,
                {
                    {
                        "Hacks - may get you banned",
                        {
                            mkToggle("safe-mode", "Safe Mode"),
                            mkToggle("safe-warning", "Safe Mode Warning"),
                            mkToggle("noclip", "Noclip", true),
                            mkToggle("hitboxes", "Show Hitboxes", true),
                            mkToggle("hitbox-trail", "Hitbox Trail", true),
                        },
                    },
                    {
                        "Noclip options",
                        {
                            mkToggle("noclip-p1", "Noclip Player 1", true),
                            mkToggle("noclip-p2", "Noclip Player 2", true),
                            mkToggle("noclip-autokill", "Noclip Auto-Kill", true),
                            mkStepper("noclip-autokill-percent", "Kill below", 1.0, 50.0, 99.0, 0, "%", false, true),
                            mkToggle("noclip-flash", "Noclip Flash", true),
                        },
                    },
                    {
                        "Hitbox options",
                        {
                            mkToggle("hitbox-fill", "Hitbox Fill"),
                            mkStepper("hitbox-width", "Hitbox width", 0.25, 0.5, 3.0, 2, "x"),
                            mkStepper("hitbox-trail-length", "Trail length", 10.0, 10.0, 120.0, 0, "", true),
                            mkCycle("hitbox-player-color", "Player color", HB_COLOR_NAMES, 8, true),
                            mkCycle("hitbox-hazard-color", "Hazard color", HB_COLOR_NAMES, 8, true),
                            mkCycle("hitbox-solid-color", "Solid color", HB_COLOR_NAMES, 8, true),
                        },
                    },
                    {
                        "FPS Bypass - may get you banned",
                        {
                            mkToggle("fps-bypass", "FPS Bypass", true),
                            mkStepper("fps-value", "FPS limit", 10.0, 30.0, 1000.0, 0, "", true, true),
                            mkPresets("fps-value", {60.0, 120.0, 144.0, 240.0, 360.0, 480.0}, 30.0, 1000.0, "", true),
                            mkAction(ActDisableHacks, "Disable All Hacks", true),
                        },
                    },
                },
            },
            // 1 - Decorate
            {
                "Decorate mods only change how things look",
                false,
                {
                    {
                        "Decorate - visual changes only",
                        {
                            mkToggle("unlock-all", "Unlock All Icons & Colors"),
                            mkToggle("rainbow-icon", "Rainbow Icon"),
                            mkStepper("rainbow-speed", "Rainbow speed", 0.1, 0.1, 5.0, 1, "x"),
                            mkToggle("no-death-effect", "No Death Effect"),
                            mkStepper("button-opacity", "Button opacity", 10.0, 20.0, 100.0, 0, "%"),
                            mkStepper("button-size", "Button size", 0.1, 0.5, 1.5, 1, "x"),
                        },
                    },
                },
            },
            // 2 - Safe
            {
                "Safe mods never put your account at risk",
                false,
                {
                    {
                        "Safe - harmless helpers",
                        {
                            mkToggle("confirm-restart", "Confirm Restart"),
                            mkToggle("confirm-exit", "Confirm Exit"),
                            mkToggle("auto-practice", "Auto Practice Mode"),
                            mkToggle("hitboxes-on-death", "Hitboxes On Death"),
                            mkToggle("respawn-custom", "Custom Respawn Time"),
                            mkStepper("respawn-time", "Respawn delay", 0.05, 0.0, 2.0, 2, "s"),
                        },
                    },
                },
            },
            // 3 - SpeedHack (red)
            {
                "SpeedHack can get your account banned",
                true,
                {
                    {
                        "SpeedHack - may get you banned",
                        {
                            mkToggle("speedhack", "Enable SpeedHack", true),
                            mkStepper("speed", "Speed", 0.1, 0.1, 10.0, 2, "x", false, true),
                            mkPresets("speed", {0.25, 0.5, 1.0, 2.0, 3.0, 5.0}, 0.1, 10.0, "x"),
                            mkToggle("speed-audio", "SpeedHack Audio"),
                            mkToggle("speed-level-only", "Only Inside Levels"),
                        },
                    },
                },
            },
        };
        return data[tab];
    }
    // END-UI-DATA

    inline double getNum(Row const& row) {
        if (row.isInt) return static_cast<double>(Mod::get()->getSettingValue<int64_t>(row.id));
        return Mod::get()->getSettingValue<double>(row.id);
    }

    inline void setNum(Row const& row, double value) {
        value = std::clamp(value, row.lo, row.hi);
        if (row.isInt) {
            Mod::get()->setSettingValue<int64_t>(row.id, static_cast<int64_t>(std::llround(value)));
        } else {
            Mod::get()->setSettingValue<double>(row.id, std::round(value * 100.0) / 100.0);
        }
    }
}

$on_mod(Loaded) {
    moded::startTime();
    moded::loadStyles();
    log::info("Moded {} by HoangPhuccGD loaded", Mod::get()->getVersion().toVString());
    log::info("Join the community: {}", moded::DISCORD);
}

// ---------------------------------------------------------------------
// Moded panel: tabs on the left, content on the right
//   Hacks (red) | Decorate | Safe | SpeedHack (red) | Labels | Info
// Tabs with a lot of options have several pages (< and > at the bottom corners).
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
    int m_page = 0;  // current page of the current tab
    int m_sub = -1;  // Labels tab: -1 = list, otherwise the label being edited
    std::vector<CCNode*> m_nodes;

    static ccColor3B pink() { return ccc3(255, 85, 165); }
    static ccColor3B cyan() { return ccc3(110, 235, 255); }
    static ccColor3B white() { return ccc3(255, 255, 255); }
    static ccColor3B edgeColor() { return ccc3(0, 215, 255); }
    static ccColor3B navyColor() { return ccc3(8, 20, 62); }
    static ccColor3B activeColor() { return ccc3(20, 100, 200); }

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

    CCLabelBMFont* addLabel(char const* text, CCPoint offset, float scale, bool left, ccColor3B color = ccc3(255, 255, 255), int font = 0) {
        auto label = moded::makeLabel(text, font);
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

    // rows are 24 px apart, six per page
    static float rowY(int row) {
        return 58.f - row * 24.f;
    }

    void addToggle(char const* id, char const* text, float y, bool red = false) {
        auto toggler = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModedPopup::onToggle), 0.62f);
        toggler->setID(id);
        toggler->toggle(moded::on(id));
        this->place(toggler, m_buttonMenu, ccp(-75.f, y));
        this->addLabel(text, ccp(-52.f, y), 0.45f, true, red ? pink() : white());
    }

    void addHeader(char const* text, bool red) {
        auto label = this->addLabel(text, ccp(55.f, 82.f), 0.4f, false, red ? pink() : cyan());
        label->limitLabelWidth(215.f, 0.4f, 0.1f);
    }

    void addFooter(char const* text, bool red = false) {
        auto label = this->addLabel(text, ccp(55.f, -82.f), 0.3f, false, red ? pink() : white());
        label->limitLabelWidth(240.f, 0.3f, 0.1f);
    }

    // < and > in the bottom corners, page number in the header corner
    void addPager(int pages) {
        if (pages <= 1) return;
        this->addPill("<", CCSize(26.f, 18.f), edgeColor(), navyColor(), -1, menu_selector(ModedPopup::onPage), ccp(-82.f, -82.f));
        this->addPill(">", CCSize(26.f, 18.f), edgeColor(), navyColor(), 1, menu_selector(ModedPopup::onPage), ccp(192.f, -82.f));
        auto text = fmt::format("{}/{}", m_page + 1, pages);
        this->addLabel(text.c_str(), ccp(185.f, 82.f), 0.4f, false, cyan());
    }

    int pageCount() const {
        if (m_tab <= 3) return static_cast<int>(moded::tabData(m_tab).pages.size());
        if (m_tab == 4 && m_sub < 0) return (moded::LABEL_COUNT + moded::LABELS_PER_PAGE - 1) / moded::LABELS_PER_PAGE;
        return 1;
    }

    static std::string valueText(moded::Row const& row) {
        double value = moded::getNum(row);
        if (row.isInt) return fmt::format("{}{}", static_cast<long long>(std::llround(value)), row.suffix);
        return fmt::format("{:.{}f}{}", value, row.decimals, row.suffix);
    }

    // --- generic rows (Hacks, Decorate, Safe, SpeedHack) --------------
    void addRow(moded::Row const& row, int index) {
        float y = rowY(index);
        ccColor3B edge = edgeColor();
        ccColor3B navy = navyColor();

        switch (row.kind) {
            case moded::RowKind::Toggle:
                this->addToggle(row.id, row.text, y, row.red);
                break;

            case moded::RowKind::Stepper: {
                auto step = menu_selector(ModedPopup::onStep);
                CCSize smallSize(34.f, 22.f);
                this->addLabel(row.text, ccp(-85.f, y), 0.45f, true, row.red ? pink() : white());
                this->addPill("-", smallSize, edge, navy, index * 10 + 0, step, ccp(70.f, y));
                auto value = valueText(row);
                this->addLabel(value.c_str(), ccp(110.f, y), 0.55f, false, white(), 1);
                this->addPill("+", smallSize, edge, navy, index * 10 + 1, step, ccp(150.f, y));
                break;
            }

            case moded::RowKind::Presets: {
                double current = moded::getNum(row);
                for (int i = 0; i < row.count; ++i) {
                    float x = 55.f + (static_cast<float>(i) - (row.count - 1) / 2.f) * 48.f;
                    auto text = fmt::format("{:g}{}", row.presets[i], row.suffix);
                    bool active = std::abs(current - row.presets[i]) < 0.0001;
                    this->addPill(text.c_str(), CCSize(46.f, 24.f), edge, active ? activeColor() : navy,
                                  index * 10 + i, menu_selector(ModedPopup::onPreset), ccp(x, y));
                }
                break;
            }

            case moded::RowKind::Cycle: {
                int value = std::clamp(static_cast<int>(std::llround(moded::getNum(row))), 0, std::max(0, row.count - 1));
                ccColor3B textColor = row.colored ? moded::hitboxColor3(value) : white();
                this->addLabel(row.text, ccp(-85.f, y), 0.45f, true, row.red ? pink() : white());
                this->addPill(row.names[value], CCSize(110.f, 22.f), edge, navy, index * 10,
                              menu_selector(ModedPopup::onCycle), ccp(110.f, y), textColor);
                break;
            }

            case moded::RowKind::Action:
                this->addPill(row.text, CCSize(190.f, 24.f), row.red ? ccc3(255, 70, 190) : edge, navy,
                              row.action, menu_selector(ModedPopup::onAction), ccp(55.f, y),
                              row.red ? pink() : white());
                break;
        }
    }

    void buildTab(int tab) {
        auto const& data = moded::tabData(tab);
        int pages = static_cast<int>(data.pages.size());
        m_page = std::clamp(m_page, 0, pages - 1);

        auto const& page = data.pages[m_page];
        this->addHeader(page.header, data.red);
        auto const& rows = page.rows;
        for (size_t r = 0; r < rows.size() && r < 6; ++r) {
            this->addRow(rows[r], static_cast<int>(r));
        }
        this->addFooter(data.footer, data.red);
        this->addPager(pages);
    }

    // --- Labels tab ---------------------------------------------------
    void buildLabelList() {
        int pages = this->pageCount();
        m_page = std::clamp(m_page, 0, pages - 1);

        this->addHeader("Labels - shown while playing", false);
        for (int r = 0; r < moded::LABELS_PER_PAGE; ++r) {
            int i = m_page * moded::LABELS_PER_PAGE + r;
            if (i >= moded::LABEL_COUNT) break;
            float y = rowY(r);
            this->addToggle(moded::LABEL_SETTINGS[i], moded::LABEL_NAMES[i], y);
            this->addPill("Edit", CCSize(56.f, 22.f), edgeColor(), navyColor(), i, menu_selector(ModedPopup::onLabelEdit), ccp(150.f, y));
        }
        this->addFooter("Tap Edit to change position, size, opacity, color and font");
        this->addPager(pages);
    }

    void buildLabelEditor(int i) {
        auto& s = moded::style(i);
        auto adjust = menu_selector(ModedPopup::onLabelAdjust);
        CCSize pillSize(110.f, 22.f), smallSize(34.f, 22.f);

        this->addPill("< Back", CCSize(60.f, 22.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onLabelBack), ccp(-52.f, 82.f));
        auto title = fmt::format("{} - customize", moded::LABEL_NAMES[i]);
        auto titleLabel = this->addLabel(title.c_str(), ccp(85.f, 82.f), 0.38f, false, cyan());
        titleLabel->limitLabelWidth(170.f, 0.38f, 0.1f);

        float rows[5] = {56.f, 30.f, 4.f, -22.f, -48.f};

        this->addLabel("Position", ccp(-85.f, rows[0]), 0.45f, true);
        this->addPill(moded::CORNER_NAMES[s.corner], pillSize, edgeColor(), navyColor(), i * 10 + 4, adjust, ccp(110.f, rows[0]));

        this->addLabel("Size", ccp(-85.f, rows[1]), 0.45f, true);
        this->addPill("-", smallSize, edgeColor(), navyColor(), i * 10 + 0, adjust, ccp(70.f, rows[1]));
        this->addLabel(fmt::format("{:.2f}", s.scale).c_str(), ccp(110.f, rows[1]), 0.55f, false, white(), 1);
        this->addPill("+", smallSize, edgeColor(), navyColor(), i * 10 + 1, adjust, ccp(150.f, rows[1]));

        this->addLabel("Opacity", ccp(-85.f, rows[2]), 0.45f, true);
        this->addPill("-", smallSize, edgeColor(), navyColor(), i * 10 + 2, adjust, ccp(70.f, rows[2]));
        this->addLabel(fmt::format("{}%", s.opacity).c_str(), ccp(110.f, rows[2]), 0.55f, false, white(), 1);
        this->addPill("+", smallSize, edgeColor(), navyColor(), i * 10 + 3, adjust, ccp(150.f, rows[2]));

        this->addLabel("Color", ccp(-85.f, rows[3]), 0.45f, true);
        this->addPill(moded::COLOR_NAMES[s.color], pillSize, edgeColor(), navyColor(), i * 10 + 5, adjust, ccp(110.f, rows[3]), moded::paletteColor(s.color));

        this->addLabel("Font", ccp(-85.f, rows[4]), 0.45f, true);
        this->addPill(moded::FONT_NAMES[s.font], pillSize, edgeColor(), navyColor(), i * 10 + 6, adjust, ccp(110.f, rows[4]));

        // live preview in the footer strip
        float previewScale = std::min(s.scale, 0.8f);
        auto preview = this->addLabel(moded::LABEL_SAMPLES[i], ccp(55.f, -82.f), previewScale, false, moded::paletteColor(s.color), s.font);
        preview->setOpacity(static_cast<GLubyte>(s.opacity * 255 / 100));
        preview->limitLabelWidth(250.f, previewScale, 0.1f);
    }

    // --- building -----------------------------------------------------
    void build() {
        for (int i = 0; i < 6; ++i) this->addTab(i);

        if (m_tab <= 3) {
            this->buildTab(m_tab);
        } else if (m_tab == 4) {
            if (m_sub < 0) this->buildLabelList();
            else this->buildLabelEditor(m_sub);
        } else {
            // Info
            auto name = fmt::format("Moded {}", Mod::get()->getVersion().toVString());
            this->addLabel(name.c_str(), ccp(55.f, 56.f), 0.8f, false, white(), 1);
            this->addLabel("by HoangPhuccGD", ccp(55.f, 26.f), 0.5f, false);
            this->addPill("Discord", CCSize(130.f, 28.f), ccc3(130, 140, 255), ccc3(60, 70, 200), 0, menu_selector(ModedPopup::onDiscord), ccp(55.f, -8.f));
            this->addLabel("discord.gg/xppM27hKrt", ccp(55.f, -34.f), 0.4f, false, cyan());
            this->addPill("Reset Label Styles", CCSize(190.f, 24.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onResetStyles), ccp(55.f, -62.f));
            this->addFooter("Hacks may get you banned - use them at your own risk", true);
        }
    }

    void rebuildNextFrame() {
        // never delete the button that is being pressed: rebuild on the next frame
        this->scheduleOnce(schedule_selector(ModedPopup::onRebuild), 0.f);
    }

    // --- callbacks ----------------------------------------------------
    void onTab(CCObject* sender) {
        m_tab = static_cast<CCNode*>(sender)->getTag();
        m_page = 0;
        m_sub = -1;
        this->rebuildNextFrame();
    }

    void onPage(CCObject* sender) {
        int dir = static_cast<CCNode*>(sender)->getTag();
        int pages = this->pageCount();
        if (pages > 1) m_page = (m_page + dir + pages) % pages;
        this->rebuildNextFrame();
    }

    void onRebuild(float) {
        for (auto node : m_nodes) node->removeFromParent();
        m_nodes.clear();
        this->build();
    }

    void onToggle(CCObject* sender) {
        auto toggler = static_cast<CCMenuItemToggler*>(sender);
        // GD flips the toggler after the callback, so the new value is the opposite of the current state
        Mod::get()->setSettingValue<bool>(toggler->getID(), !toggler->isToggled());
    }

    // the row of a stepper / presets button: tag = row * 10 + something
    moded::Row const* rowForTag(int tag) const {
        if (m_tab > 3) return nullptr;
        auto const& pages = moded::tabData(m_tab).pages;
        if (m_page < 0 || m_page >= static_cast<int>(pages.size())) return nullptr;
        auto const& rows = pages[m_page].rows;
        int index = tag / 10;
        if (index < 0 || index >= static_cast<int>(rows.size())) return nullptr;
        return &rows[index];
    }

    // tag = row * 10 + (0: minus, 1: plus)
    void onStep(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        if (!row) return;
        double direction = (tag % 10 == 1) ? 1.0 : -1.0;
        moded::setNum(*row, moded::getNum(*row) + direction * row->step);
        this->rebuildNextFrame();
    }

    // tag = row * 10 + preset index
    void onPreset(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        int i = tag % 10;
        if (!row || i < 0 || i >= row->count) return;
        moded::setNum(*row, row->presets[i]);
        this->rebuildNextFrame();
    }

    // tag = row * 10: next value in the list, back to the first one after the last
    void onCycle(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        if (!row || row->count <= 0) return;
        int value = static_cast<int>(std::llround(moded::getNum(*row))) + 1;
        if (value >= row->count) value = 0;
        moded::setNum(*row, value);
        this->rebuildNextFrame();
    }

    void onAction(CCObject* sender) {
        int action = static_cast<CCNode*>(sender)->getTag();
        if (action == moded::ActDisableHacks) {
            for (auto id : moded::HACK_IDS) Mod::get()->setSettingValue<bool>(id, false);
            log::info("Moded: all hacks disabled");
        }
        this->rebuildNextFrame();
    }

    void onLabelEdit(CCObject* sender) {
        m_sub = static_cast<CCNode*>(sender)->getTag();
        this->rebuildNextFrame();
    }

    void onLabelBack(CCObject*) {
        m_sub = -1;
        this->rebuildNextFrame();
    }

    // tag = label * 10 + action: 0 size-, 1 size+, 2 opacity-, 3 opacity+, 4 corner, 5 color, 6 font
    void onLabelAdjust(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        int i = std::clamp(tag / 10, 0, moded::LABEL_COUNT - 1);
        auto& s = moded::style(i);

        switch (tag % 10) {
            case 0: s.scale = std::clamp(std::round((s.scale - 0.05f) * 20.f) / 20.f, 0.2f, 1.0f); break;
            case 1: s.scale = std::clamp(std::round((s.scale + 0.05f) * 20.f) / 20.f, 0.2f, 1.0f); break;
            case 2: s.opacity = std::clamp(s.opacity - 10, 10, 100); break;
            case 3: s.opacity = std::clamp(s.opacity + 10, 10, 100); break;
            case 4: s.corner = (s.corner + 1) % 4; break;
            case 5: s.color = (s.color + 1) % 8; break;
            case 6: s.font = (s.font + 1) % 6; break;
            default: break;
        }
        moded::saveStyle(i);
        this->rebuildNextFrame();
    }

    void onResetStyles(CCObject*) {
        moded::resetStyles();
        Notification::create("Label styles reset", NotificationIcon::Success, 1.5f)->show();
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
// It also applies the FPS Bypass setting every frame (cheap: it only acts when the value changes).
// ---------------------------------------------------------------------
class ModedButton : public CCNode {
protected:
    CCMenu* m_menu = nullptr;
    CCSprite* m_look = nullptr;
    CCMenuItemSpriteExtra* m_item = nullptr;
    float m_appliedOpacity = -1.f;
    float m_appliedSize = -1.f;

    bool init() {
        if (!CCNode::init()) return false;

        auto win = CCDirector::get()->getWinSize();

        // the Moded logo; if the sprite is missing the old round ">_" button is used
        CCSprite* look = CCSprite::create(fmt::format("{}/moded-button.png", Mod::get()->getID()).c_str());
        if (!look) {
            auto label = CCLabelBMFont::create(">_", "bigFont.fnt");
            label->setScale(0.6f);
            look = CircleButtonSprite::create(label, CircleBaseColor::Green, CircleBaseSize::Small);
        }

        auto item = CCMenuItemSpriteExtra::create(look, this, menu_selector(ModedButton::onOpen));
        item->setPosition({32.f, win.height * 0.6f});
        m_look = look;
        m_item = item;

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
        moded::applyFps();
        this->applyLook();
        this->refreshVisibility();
    }

    // Decorate tab: button opacity (%) and size, applied only when the value changes
    void applyLook() {
        if (!m_look || !m_item) return;
        auto mod = Mod::get();
        float opacity = std::clamp(static_cast<float>(mod->getSettingValue<double>("button-opacity")), 20.f, 100.f);
        float size = std::clamp(static_cast<float>(mod->getSettingValue<double>("button-size")), 0.5f, 1.5f);

        if (opacity != m_appliedOpacity) {
            m_appliedOpacity = opacity;
            m_look->setOpacity(static_cast<GLubyte>(opacity * 255.f / 100.f));
        }
        if (size != m_appliedSize) {
            m_appliedSize = size;
            m_item->setScale(size);
        }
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
// Safe: Confirm Restart / Confirm Exit (pause menu)
// ---------------------------------------------------------------------
class $modify(ModedPauseLayer, PauseLayer) {
    void onRestart(CCObject* sender) {
        if (!moded::on("confirm-restart")) {
            PauseLayer::onRestart(sender);
            return;
        }
        createQuickPopup("Restart", "Restart the level?", "No", "Yes", [this, sender](FLAlertLayer*, bool yes) {
            if (yes) PauseLayer::onRestart(sender);
        });
    }

    void onQuit(CCObject* sender) {
        if (!moded::on("confirm-exit")) {
            PauseLayer::onQuit(sender);
            return;
        }
        createQuickPopup("Exit", "Exit the level?", "No", "Yes", [this, sender](FLAlertLayer*, bool yes) {
            if (yes) PauseLayer::onQuit(sender);
        });
    }
};

// ---------------------------------------------------------------------
// Click tracking (CPS / Clicks labels) and No Death Effect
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

    void playDeathEffect() {
        if (moded::on("no-death-effect")) {
            // no explosion: just hide the icon until the level restarts
            this->setVisible(false);
            return;
        }
        PlayerObject::playDeathEffect();
    }
};

// ---------------------------------------------------------------------
// Noclip (+ accuracy, deaths, auto-kill), Show Hitboxes, Hitbox Trail, Rainbow Icon,
// Auto Practice, Custom Respawn Time, Safe Mode for completions and the corner labels
// ---------------------------------------------------------------------
class $modify(ModedPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* labels[moded::LABEL_COUNT] = {};
        std::string text[moded::LABEL_COUNT];
        int fontApplied[moded::LABEL_COUNT];
        std::string fpsText = "FPS: --";
        int frames = 0;
        int attemptCount = 0;
        moded::Clock::time_point last = moded::Clock::now();
        moded::Clock::time_point sessionStart = moded::Clock::now();

        // attempt stats
        double attemptTime = 0.0;
        int frameCount = 0;
        int totalDeaths = 0;
        bool deathCounted = false;

        // noclip stats (per attempt)
        int totalFrames = 0;
        int deadFrames = 0;
        int deaths = 0;
        bool hitThisFrame = false;
        bool wasHit = false;
        float best = 0.f;

        // Noclip Flash: red tint that fades out
        CCLayerColor* flash = nullptr;
        float flashAlpha = 0.f;

        // respawn time / safe mode for completions
        bool respawnQueued = false;
        bool autoKilling = false;
        bool forcedTest = false;
        bool originalTest = false;

        CCDrawNode* hitboxNode = nullptr;
        std::deque<CCRect> trail;

        Fields() {
            for (auto& font : fontApplied) font = -1;
        }
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        moded::totalClicks() = 0;
        moded::attemptClicks() = 0;
        moded::maxCps() = 0;
        moded::clicks().clear();

        if (moded::on("auto-practice") && !m_isPracticeMode) {
            this->togglePracticeMode(true);
        }

        // Safe Mode Warning: tell the player at the start of a level if hacks are on
        if (moded::on("safe-warning") && moded::cheating()) {
            if (moded::on("safe-mode")) {
                Notification::create("Moded: hacks are on, progress will not be saved", NotificationIcon::Warning, 3.f)->show();
            } else {
                Notification::create("Moded: hacks are on and Safe Mode is OFF!", NotificationIcon::Warning, 3.f)->show();
            }
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto f = m_fields.self();
        f->attemptCount++;
        f->trail.clear();
        f->attemptTime = 0.0;
        f->frameCount = 0;
        f->deathCounted = false;
        f->totalFrames = 0;
        f->deadFrames = 0;
        f->deaths = 0;
        f->hitThisFrame = false;
        f->wasHit = false;
        f->flashAlpha = 0.f;
        f->respawnQueued = false;
        moded::attemptClicks() = 0;

        // Safe Mode switched this run to "test mode": give the real value back for the next run
        if (f->forcedTest) {
            m_isTestMode = f->originalTest;
            f->forcedTest = false;
        }
    }

    // Noclip can be limited to player 1 or player 2 (Hacks tab, Noclip options)
    bool modedNoclipFor(PlayerObject* player) {
        if (!moded::on("noclip")) return false;
        bool second = player && player == m_player2;
        return moded::on(second ? "noclip-p2" : "noclip-p1");
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto f = m_fields.self();

        // The anti-cheat spike always kills, so a level's self-destruct still works.
        if (object != m_anticheatSpike && this->modedNoclipFor(player)) {
            f->hitThisFrame = true;
            static bool logged = false;
            if (!logged) {
                logged = true;
                log::info("Moded: Noclip blocked a death");
            }
            return;
        }

        PlayLayer::destroyPlayer(player, object);

        // real death: count it once per attempt for the Total Deaths label
        if (player && player->m_isDead && !f->deathCounted) {
            f->deathCounted = true;
            f->totalDeaths++;
        }

        // Custom Respawn Time: replace the game's restart delay with our own
        if (moded::on("respawn-custom") && !f->respawnQueued && player && player->m_isDead && (object != m_anticheatSpike || f->autoKilling)) {
            float delay = std::clamp(static_cast<float>(Mod::get()->getSettingValue<double>("respawn-time")), 0.f, 2.f);
            f->respawnQueued = true;
            this->stopActionByTag(0x10);
            auto action = CCSequence::create(
                CCDelayTime::create(delay),
                CCCallFunc::create(this, callfunc_selector(PlayLayer::delayedResetLevel)),
                nullptr
            );
            action->setTag(0x10);
            this->runAction(action);
        }
    }

    // Safe Mode: a level completed with hacks on is not saved or submitted
    void levelComplete() {
        if (moded::on("safe-mode") && moded::cheating()) {
            auto f = m_fields.self();
            if (!f->forcedTest) {
                f->originalTest = m_isTestMode;
                f->forcedTest = true;
            }
            m_isTestMode = true;
            log::info("Moded Safe Mode: completion not saved");
            Notification::create("Moded Safe Mode: completion not saved", NotificationIcon::Warning, 3.f)->show();
        }
        PlayLayer::levelComplete();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        this->updateModedStats(dt);
        this->updateModedNoclip();
        this->updateModedFlash();
        this->updateModedHitboxes();
        this->updateModedRainbow();
        this->updateModedLabels();
    }

    // --- Attempt time / frame counter (only while alive) ---
    void updateModedStats(float dt) {
        auto f = m_fields.self();
        if (m_player1 && !m_player1->m_isDead) {
            f->attemptTime += dt;
            f->frameCount++;
        }
    }

    // --- Noclip accuracy / deaths / flash / auto-kill ---
    float modedAccuracy() {
        auto f = m_fields.self();
        if (f->totalFrames <= 0) return 100.f;
        return 100.f * (1.f - static_cast<float>(f->deadFrames) / static_cast<float>(f->totalFrames));
    }

    void updateModedNoclip() {
        auto f = m_fields.self();
        bool hit = f->hitThisFrame;
        f->hitThisFrame = false;

        if (!moded::on("noclip")) {
            f->wasHit = false;
            return;
        }
        if (!m_player1 || m_player1->m_isDead) return;

        f->totalFrames++;
        if (hit) {
            f->deadFrames++;
            if (!f->wasHit) {
                f->deaths++;
                if (moded::on("noclip-flash")) f->flashAlpha = 0.5f;
            }
        }
        f->wasHit = hit;

        // Auto-Kill: die when the accuracy of this attempt drops below the limit
        if (moded::on("noclip-autokill") && f->totalFrames >= 60) {
            float limit = static_cast<float>(Mod::get()->getSettingValue<double>("noclip-autokill-percent"));
            if (this->modedAccuracy() < limit) {
                f->autoKilling = true;
                this->destroyPlayer(m_player1, m_anticheatSpike);
                f->autoKilling = false;
            }
        }
    }

    // Noclip Flash: a red tint over the screen each time Noclip saves you
    void updateModedFlash() {
        auto f = m_fields.self();
        if (f->flashAlpha <= 0.f) {
            if (f->flash && f->flash->isVisible()) f->flash->setVisible(false);
            return;
        }

        if (!f->flash) {
            if (!m_uiLayer) return;
            auto win = CCDirector::get()->getWinSize();
            f->flash = CCLayerColor::create(ccc4(255, 30, 30, 0), win.width, win.height);
            m_uiLayer->addChild(f->flash, 50);
        }

        f->flash->setVisible(true);
        f->flash->setOpacity(static_cast<GLubyte>(std::clamp(f->flashAlpha, 0.f, 1.f) * 255.f));
        f->flashAlpha -= 0.04f;
    }

    // --- Show Hitboxes / Hitbox Trail: drawn by Moded itself (not by the game's debug draw) ---
    void updateModedHitboxes() {
        auto f = m_fields.self();
        bool dead = m_player1 && m_player1->m_isDead;
        bool boxes = moded::on("hitboxes") || (moded::on("hitboxes-on-death") && dead);
        bool trail = moded::on("hitbox-trail");

        if (!boxes && !trail) {
            if (f->hitboxNode) {
                f->hitboxNode->clear();
                f->hitboxNode->setVisible(false);
            }
            f->trail.clear();
            return;
        }

        if (!f->hitboxNode) {
            if (!m_objectLayer) return;
            f->hitboxNode = CCDrawNode::create();
            m_objectLayer->addChild(f->hitboxNode, 1000);
            log::info("Moded: hitbox layer created");
        }

        auto node = f->hitboxNode;
        node->setVisible(true);
        node->clear();

        // Hitbox options (Hacks tab, page 3)
        auto mod = Mod::get();
        float widthMul = std::clamp(static_cast<float>(mod->getSettingValue<double>("hitbox-width")), 0.5f, 3.f);
        bool fill = moded::on("hitbox-fill");
        size_t trailMax = static_cast<size_t>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("hitbox-trail-length"), 10, 120));
        ccColor4F playerColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-player-color")));
        ccColor4F hazardColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-hazard-color")));
        ccColor4F solidColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-solid-color")));

        auto drawRect = [node, widthMul, fill](CCRect const& r, ccColor4F border, float fillAlpha, float width) {
            CCPoint pts[4] = {
                ccp(r.getMinX(), r.getMinY()), ccp(r.getMaxX(), r.getMinY()),
                ccp(r.getMaxX(), r.getMaxY()), ccp(r.getMinX(), r.getMaxY()),
            };
            node->drawPolygon(pts, 4, ccc4f(border.r, border.g, border.b, fill ? fillAlpha : 0.f), width * widthMul, border);
        };

        ccColor4F shadow = ccc4f(0.f, 0.f, 0.f, 0.8f);  // dark outline so boxes show on any background

        // fading trail of the player's hitbox (newest = strongest)
        if (m_player1) {
            if (trail) {
                f->trail.push_back(m_player1->getObjectRect());
                while (f->trail.size() > trailMax) f->trail.pop_front();

                size_t count = f->trail.size();
                size_t index = 0;
                for (auto const& r : f->trail) {
                    float t = count > 1 ? static_cast<float>(index) / static_cast<float>(count - 1) : 1.f;
                    drawRect(r, ccc4f(0.2f, 0.9f, 1.f, 0.25f + 0.7f * t), 0.04f + 0.12f * t, 1.2f);
                    ++index;
                }
            } else {
                f->trail.clear();
            }
        }

        if (!boxes) return;

        // objects near the player: hazards and solid blocks
        float px = m_player1 ? m_player1->getPositionX() : 0.f;
        float range = CCDirector::get()->getWinSize().width * 1.2f;
        if (m_objects) {
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || std::abs(obj->getPositionX() - px) > range) continue;

                auto type = obj->m_objectType;
                if (type == GameObjectType::Hazard) {
                    auto r = obj->getObjectRect();
                    drawRect(r, shadow, 0.f, 2.6f);
                    drawRect(r, hazardColor, 0.18f, 1.2f);
                } else if (type == GameObjectType::Solid) {
                    auto r = obj->getObjectRect();
                    drawRect(r, shadow, 0.f, 2.4f);
                    drawRect(r, solidColor, 0.12f, 1.1f);
                }
            }
        }

        // the players on top: thick box with a dark outline and a filled body
        for (auto player : {m_player1, m_player2}) {
            if (!player || !player->isVisible()) continue;
            auto r = player->getObjectRect();
            drawRect(r, shadow, 0.f, 3.6f);
            drawRect(r, playerColor, 0.32f, 1.8f);
        }
    }

    // --- Rainbow Icon: cycles the icon colors through the whole spectrum ---
    void updateModedRainbow() {
        if (!moded::on("rainbow-icon")) return;

        double speedValue = Mod::get()->getSettingValue<double>("rainbow-speed");
        double t = std::chrono::duration<double>(moded::Clock::now() - moded::startTime()).count();
        float hue = static_cast<float>(std::fmod(t * 120.0 * speedValue, 360.0));
        auto first = moded::hsv(hue);
        auto second = moded::hsv(hue + 120.f);

        for (auto player : {m_player1, m_player2}) {
            if (!player) continue;
            player->setColor(first);
            player->setSecondColor(second);
        }
    }

    // --- corner labels (created the first time they are needed) ---
    void ensureLabels() {
        if (m_fields->labels[0] || !m_uiLayer) return;
        for (int i = 0; i < moded::LABEL_COUNT; ++i) {
            int font = moded::style(i).font;
            auto label = moded::makeLabel("", font);
            label->setVisible(false);
            m_uiLayer->addChild(label, 100);
            m_fields->labels[i] = label;
            m_fields->fontApplied[i] = font;
        }
        log::info("Moded: corner labels created");
    }

    std::string modedLabelText(int i, float percent) {
        auto f = m_fields.self();
        switch (i) {
            case 0: return f->fpsText;
            case 1: return fmt::format("CPS: {}", moded::cps());
            case 2: return fmt::format("Attempt: {}", std::max(1, f->attemptCount));
            case 3: return fmt::format("{:.2f}%", percent);
            case 4: {
                std::time_t t = std::time(nullptr);
                std::tm const* lt = std::localtime(&t);
                return lt ? fmt::format("{:02}:{:02}", lt->tm_hour, lt->tm_min) : std::string("--:--");
            }
            case 5: return fmt::format("Accuracy: {:.2f}%", this->modedAccuracy());
            case 6: return fmt::format("Deaths: {}", f->deaths);
            case 7: return fmt::format("Clicks: {}", moded::totalClicks());
            case 8: {
                int total = static_cast<int>(std::chrono::duration<double>(moded::Clock::now() - f->sessionStart).count());
                int h = total / 3600, m = (total / 60) % 60, s = total % 60;
                return h > 0 ? fmt::format("Time: {}:{:02}:{:02}", h, m, s) : fmt::format("Time: {:02}:{:02}", m, s);
            }
            case 9: return fmt::format("Best: {:.1f}%", f->best);
            case 10: return m_level ? std::string(m_level->m_levelName) : std::string();
            case 11: return fmt::format("Run: {:.2f}s", f->attemptTime);
            case 12: return fmt::format("Total Deaths: {}", f->totalDeaths);
            case 13: return fmt::format("Max CPS: {}", moded::maxCps());
            case 14: return fmt::format("Jumps: {}", moded::attemptClicks());
            case 15: {
                std::time_t t = std::time(nullptr);
                std::tm const* lt = std::localtime(&t);
                return lt ? fmt::format("{:04}-{:02}-{:02}", lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday) : std::string("----");
            }
            case 16: return fmt::format("Frame: {}", f->frameCount);
            default: return std::string();
        }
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

        float percent = this->getCurrentPercent();
        f->best = std::max(f->best, percent);

        auto win = CCDirector::get()->getWinSize();
        float stacked[4] = {0.f, 0.f, 0.f, 0.f};  // height already used in each corner

        for (int i = 0; i < moded::LABEL_COUNT; ++i) {
            auto label = f->labels[i];
            bool show = moded::on(moded::LABEL_SETTINGS[i]);
            label->setVisible(show);
            if (!show) continue;

            auto const& s = moded::style(i);

            // font changed in the panel
            if (f->fontApplied[i] != s.font) {
                label->setFntFile(moded::FONT_FILES[s.font]);
                f->fontApplied[i] = s.font;
                f->text[i].clear();
            }

            auto text = this->modedLabelText(i, percent);
            if (f->text[i] != text) {
                f->text[i] = text;
                label->setString(text.c_str());
            }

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
// SpeedHack (+ audio pitch)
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
        moded::updateAudioPitch(speed);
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
