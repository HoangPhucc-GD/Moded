// Moded - QoL + mega-hack toolkit for Geometry Dash (Geode)
// Developer: HoangPhuccGD | Discord: https://discord.gg/xppM27hKrt

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/CCParticleBatchNode.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <functional>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <initializer_list>
#include <sstream>
#include <string>
#include <utility>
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
        return on("noclip") || on("hitboxes") || on("trajectory") || on("bot-replay") || speed() != 1.f
            || on("jump-hack") || on("auto-click") || on("frame-step")
            || on("hitbox-border") || on("accurate-hitbox") || on("hit-border");
    }

    // set once a hack was active during the current attempt, so turning it off right before the end does not help
    inline bool& attemptTainted() {
        static bool value = false;
        return value;
    }

    inline bool blockSaving() { return on("safe-mode") && (cheating() || attemptTainted()); }

    // Frame Stepper: one tap on the Step button lets one physics tick run
    inline bool& stepQueued() {
        static bool value = false;
        return value;
    }

    // true once the Step button is on screen in the current level
    inline bool& stepArmed() {
        static bool value = false;
        return value;
    }

    // the floating button stays away while the intro cutscene is on screen
    inline bool& introActive() {
        static bool value = false;
        return value;
    }

    // Hit Border: 1 = jump pressed, 2 = released, waiting to be marked on the player's line
    inline int& pendingMark(bool second) {
        static int marks[2] = {0, 0};
        return marks[second ? 1 : 0];
    }

    // cached once per frame: particle draw calls are too frequent to read the setting each time
    inline bool& hideParticles() {
        static bool value = false;
        return value;
    }

    // Settings that "Disable All Hacks" switches off
    inline constexpr char const* HACK_IDS[] = {
        "noclip", "noclip-autokill", "hitboxes", "hitbox-trail", "trajectory", "layout-mode",
        "bot-record", "bot-replay", "fps-bypass", "speedhack", "jump-hack", "auto-click", "frame-step",
        "hitbox-border", "accurate-hitbox", "hit-border",
    };

    inline void disableHacks() {
        for (auto id : HACK_IDS) Mod::get()->setSettingValue<bool>(id, false);
    }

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

    // numbers for the Session Summary shown when you quit a level from the pause menu
    struct SessionStats {
        int attempts = 0;
        int deaths = 0;
        float best = 0.f;
        Clock::time_point start = Clock::now();
    };

    inline SessionStats& session() {
        static SessionStats stats;
        return stats;
    }

    inline void showSessionSummary() {
        if (!on("session-summary")) return;
        auto const& stats = session();
        if (stats.attempts <= 0) return;
        int total = static_cast<int>(std::chrono::duration<double>(Clock::now() - stats.start).count());
        std::string time = total >= 3600
            ? fmt::format("{}:{:02}:{:02}", total / 3600, (total / 60) % 60, total % 60)
            : fmt::format("{:02}:{:02}", total / 60, total % 60);
        auto text = fmt::format("Session: {} attempts, {} deaths, best {:.1f}%, {}", stats.attempts, stats.deaths, stats.best, time);
        Notification::create(text, NotificationIcon::Success, 4.f)->show();
    }

    // --- Showcase bot: records the clicks of one run and plays them back ---
    struct BotInput {
        int frame;  // frame of the attempt, counted by Moded
        int flags;  // bit 0: pressed, bit 1: player 2, bits 2-3: button (1 jump, 2 left, 3 right)
    };

    inline std::vector<BotInput>& botMacro() {
        static std::vector<BotInput> data;
        return data;
    }

    inline int& botFrame() {
        static int frame = 0;
        return frame;
    }

    inline size_t& botIndex() {
        static size_t index = 0;
        return index;
    }

    inline bool botReplaying() { return on("bot-replay"); }
    inline bool botRecording() { return on("bot-record") && !on("bot-replay"); }

    // called when an attempt starts: the frame counter starts again, a new recording replaces the old one
    inline void botRestart() {
        botFrame() = 0;
        botIndex() = 0;
        if (botRecording()) botMacro().clear();
    }

    inline void botRecord(bool pressed, bool player2, int button) {
        botMacro().push_back({botFrame(), (pressed ? 1 : 0) | (player2 ? 2 : 0) | ((button & 3) << 2)});
    }

    // before every game frame: press / release what was recorded for this frame
    inline void botInject(PlayLayer* layer) {
        auto& macro = botMacro();
        auto& index = botIndex();
        while (index < macro.size() && macro[index].frame <= botFrame()) {
            auto const input = macro[index++];
            PlayerObject* player = (input.flags & 2) ? layer->m_player2 : layer->m_player1;
            if (!player) continue;
            auto button = static_cast<PlayerButton>((input.flags >> 2) & 3);
            if (input.flags & 1) player->pushButton(button);
            else player->releaseButton(button);
        }
    }

    inline std::string botStatus() {
        auto const& macro = botMacro();
        if (botReplaying()) {
            int percent = macro.empty() ? 0 : static_cast<int>(100.0 * static_cast<double>(botIndex()) / static_cast<double>(macro.size()));
            return fmt::format("Bot: replay {}% ({} inputs)", percent, macro.size());
        }
        if (botRecording()) return fmt::format("Bot: recording ({} inputs)", macro.size());
        return fmt::format("Bot: idle ({} inputs)", macro.size());
    }

    // one macro per level name, kept in the mod's saved data (no file paths involved)
    inline std::string botKey() {
        std::string name;
        auto layer = PlayLayer::get();
        if (layer && layer->m_level) name = std::string(layer->m_level->m_levelName);
        std::string key;
        for (char c : name) key += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
        if (key.empty()) key = "level";
        return "bot-macro-" + key;
    }

    inline bool botSave(std::string& message) {
        if (!PlayLayer::get()) {
            message = "Open the panel from a level's pause menu";
            return false;
        }
        if (botMacro().empty()) {
            message = "Nothing recorded yet";
            return false;
        }
        // "frame:flags frame:flags ..."
        std::string text;
        text.reserve(botMacro().size() * 8);
        for (auto const& input : botMacro()) {
            text += std::to_string(input.frame);
            text += ':';
            text += std::to_string(input.flags);
            text += ' ';
        }
        Mod::get()->setSavedValue<std::string>(botKey(), text);
        message = fmt::format("Saved {} inputs", botMacro().size());
        return true;
    }

    inline bool botLoad(std::string& message) {
        if (!PlayLayer::get()) {
            message = "Open the panel from a level's pause menu";
            return false;
        }
        auto text = Mod::get()->getSavedValue<std::string>(botKey(), std::string());
        if (text.empty()) {
            message = "No saved macro for this level";
            return false;
        }
        std::vector<BotInput> data;
        std::istringstream in(text);
        std::string token;
        while (in >> token) {
            char* end = nullptr;
            long frame = std::strtol(token.c_str(), &end, 10);
            if (!end || *end != ':') continue;
            long flags = std::strtol(end + 1, nullptr, 10);
            data.push_back({static_cast<int>(frame), static_cast<int>(flags)});
        }
        if (data.empty()) {
            message = "The saved macro is empty";
            return false;
        }
        botMacro() = std::move(data);
        botIndex() = 0;
        message = fmt::format("Loaded {} inputs", botMacro().size());
        return true;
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

    // Hue (in degrees) of every rainbow effect (icon, labels, hitboxes, background, button): they share the Rainbow Speed setting
    inline float rainbowHue(float offset = 0.f) {
        double speedValue = Mod::get()->getSettingValue<double>("rainbow-speed");
        double t = std::chrono::duration<double>(Clock::now() - startTime()).count();
        return static_cast<float>(std::fmod(t * 120.0 * speedValue + static_cast<double>(offset), 360.0));
    }

    inline ccColor4F toColor4F(ccColor3B const& c) {
        return ccc4f(static_cast<float>(c.r) / 255.f, static_cast<float>(c.g) / 255.f, static_cast<float>(c.b) / 255.f, 1.f);
    }

    // --- Shadow Mode / Layout Mode helpers ---
    inline ccColor3B grayOf(ccColor3B const& c) {
        auto g = static_cast<GLubyte>(std::clamp(0.299f * c.r + 0.587f * c.g + 0.114f * c.b, 0.f, 255.f));
        return ccc3(g, g, g);
    }

    // Paints a sprite and its children: with a fixed color, or (fixed == nullptr) in grey
    inline void tintTree(CCNode* node, ccColor3B const* fixed, int depth) {
        if (!node || depth < 0) return;
        if (auto sprite = typeinfo_cast<CCSprite*>(node)) {
            sprite->setColor(fixed ? *fixed : grayOf(sprite->getColor()));
        }
        auto children = node->getChildren();
        if (!children || depth == 0) return;
        for (auto child : CCArrayExt<CCNode*>(children)) tintTree(child, fixed, depth - 1);
    }

    // true outside levels and while the pause menu is open
    inline bool inMenuOrPause() {
        if (!PlayLayer::get() && !LevelEditorLayer::get()) return true;
        auto scene = CCDirector::get()->getRunningScene();
        return scene && (scene->getChildByType<PauseLayer>(0) != nullptr ||
                         scene->getChildByType<EditorPauseLayer>(0) != nullptr);
    }

    // --- FPS Bypass and Menu FPS Saver: set the frame interval, restore the original one when both are off ---
    inline void applyFps() {
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
        // On phones the screen decides the frame rate, and changing the interval of the game loop is not safe: do nothing
        return;
#else
        static bool applied = false;
        static double original = 1.0 / 60.0;
        static double current = 0.0;

        auto director = CCDirector::get();
        auto app = CCApplication::sharedApplication();
        if (!director || !app) return;

        double want = 0.0;
        if (on("menu-fps-saver") && inMenuOrPause()) {
            double fps = std::clamp(static_cast<double>(Mod::get()->getSettingValue<int64_t>("menu-fps")), 15.0, 60.0);
            want = 1.0 / fps;
        } else if (on("fps-bypass")) {
            double fps = std::clamp(static_cast<double>(Mod::get()->getSettingValue<int64_t>("fps-value")), 30.0, 1000.0);
            want = 1.0 / fps;
        }

        if (want > 0.0) {
            if (!applied) {
                original = director->getAnimationInterval();
                applied = true;
                log::info("Moded: custom frame rate active");
            }
            if (current != want) {
                current = want;
                app->setAnimationInterval(want);
            }
        } else if (applied) {
            applied = false;
            current = 0.0;
            app->setAnimationInterval(original);
        }
#endif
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
    inline constexpr int LABEL_COUNT = 32;
    inline constexpr char const* LABEL_IDS[LABEL_COUNT] = {
        "fps", "cps", "attempt", "percent", "clock", "accuracy", "deaths", "clicks", "session", "best", "level",
        "runtime", "totaldeaths", "maxcps", "jumps", "date", "frames", "bot", "position", "speed", "mode",
        "from", "lastdeath", "cheat", "normalbest", "practicebest", "levelattempts", "levelid", "creator", "yvel", "playmode", "custom",
    };
    inline constexpr char const* LABEL_NAMES[LABEL_COUNT] = {
        "FPS counter", "CPS counter", "Attempt counter", "Percentage", "Clock",
        "Noclip accuracy", "Noclip deaths", "Total clicks", "Session time", "Best run", "Level name",
        "Attempt time", "Total deaths", "Max CPS", "Attempt clicks", "Date", "Frame counter",
        "Bot status", "Position", "Speed", "Game mode",
        "Run start", "Last death", "Cheat indicator", "Normal best", "Practice best", "Level attempts", "Level ID", "Creator", "Y velocity", "Play mode", "Custom text",
    };
    inline constexpr char const* LABEL_SETTINGS[LABEL_COUNT] = {
        "show-fps", "show-cps", "show-attempt", "show-percent", "show-clock",
        "show-accuracy", "show-deaths", "show-clicks", "show-session", "show-best", "show-level",
        "show-runtime", "show-totaldeaths", "show-maxcps", "show-jumps", "show-date", "show-frames",
        "show-bot", "show-position", "show-speed", "show-mode",
        "show-from", "show-lastdeath", "show-cheat", "show-normalbest", "show-practicebest", "show-levelattempts", "show-levelid", "show-creator", "show-yvel", "show-playmode", "show-custom",
    };
    inline constexpr char const* LABEL_SAMPLES[LABEL_COUNT] = {
        "FPS: 60", "CPS: 8", "Attempt: 12", "98.45%", "12:34",
        "Accuracy: 99.20%", "Deaths: 3", "Clicks: 142", "Time: 05:32", "Best: 87.5%", "Level Name",
        "Run: 12.34s", "Total Deaths: 27", "Max CPS: 14", "Jumps: 31", "2026-12-20", "Frame: 1234",
        "Bot: recording (24 inputs)", "X: 1234.5  Y: 105.0", "Speed: 1.00x", "Mode: Cube",
        "From: 45.00%", "Last death: 72.31%", "Clean", "Normal: 87%", "Practice: 100%", "Level attempts: 940", "ID: 128", "by Creator", "Y Vel: -4.20", "Practice", "My text",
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

    // BEGIN-GEOMETRY (plain C++ only, no Geode types)
    // --- Accurate Hitbox: the shapes of spikes and saws ---
    struct Pt { float x; float y; };
    struct Tri { Pt p[3]; };  // always counter-clockwise (the outline drawing expects it)
    struct Box { float minX; float minY; float maxX; float maxY; };

    // normal, half, small, tiny, ice and outline spikes
    inline bool isSpikeId(int id) {
        switch (id) {
            case 8: case 39: case 103: case 392: case 177: case 178: case 179:
            case 216: case 217: case 218: case 458: return true;
            default: return false;
        }
    }

    // the visible triangle of a spike: w, h = sprite size, degrees = clockwise rotation (as in cocos)
    inline Tri spikeTriangle(Pt center, float w, float h, float scaleX, float scaleY, bool flipY, float degrees) {
        float halfW = std::abs(w * scaleX) / 2.f;
        float halfH = h * scaleY / 2.f * (flipY ? -1.f : 1.f);
        float rad = -degrees * 3.14159265f / 180.f;
        float c = std::cos(rad);
        float s = std::sin(rad);
        Tri t{{{-halfW, -halfH}, {halfW, -halfH}, {0.f, halfH}}};
        if (halfH < 0.f) std::swap(t.p[0], t.p[1]);
        for (auto& p : t.p) p = {center.x + p.x * c - p.y * s, center.y + p.x * s + p.y * c};
        return t;
    }

    // separating axis test; touching edges do not count
    inline bool triangleHitsBox(Tri const& t, Box const& b) {
        Pt const box[4] = {{b.minX, b.minY}, {b.maxX, b.minY}, {b.maxX, b.maxY}, {b.minX, b.maxY}};
        Pt axes[5] = {{1.f, 0.f}, {0.f, 1.f}, {0.f, 0.f}, {0.f, 0.f}, {0.f, 0.f}};
        for (int i = 0; i < 3; ++i) {
            Pt a = t.p[i];
            Pt n = t.p[(i + 1) % 3];
            axes[2 + i] = {a.y - n.y, n.x - a.x};
        }
        for (auto const& axis : axes) {
            float triMin = 1e30f, triMax = -1e30f, boxMin = 1e30f, boxMax = -1e30f;
            for (auto const& p : t.p) {
                float v = p.x * axis.x + p.y * axis.y;
                triMin = std::min(triMin, v);
                triMax = std::max(triMax, v);
            }
            for (auto const& p : box) {
                float v = p.x * axis.x + p.y * axis.y;
                boxMin = std::min(boxMin, v);
                boxMax = std::max(boxMax, v);
            }
            if (triMax <= boxMin || boxMax <= triMin) return false;
        }
        return true;
    }

    inline bool circleHitsBox(Pt c, float radius, Box const& b) {
        float dx = c.x - std::clamp(c.x, b.minX, b.maxX);
        float dy = c.y - std::clamp(c.y, b.minY, b.maxY);
        return dx * dx + dy * dy < radius * radius;
    }

    // a saw is drawn about as wide as its sprite; 0.45 (not 0.5) leaves out the transparent edge
    inline float visualRadius(float w, float h, float scaleX, float scaleY) {
        return 0.45f * std::min(std::abs(w * scaleX), std::abs(h * scaleY));
    }
    // END-GEOMETRY

    // Only spikes and saws get a new shape; every other hazard keeps the game's own box.
    // The game's box lies inside the new shape, so this can only add deaths, never remove one.
    inline bool hasAccurateShape(GameObject* obj) {
        if (obj->m_isGroupDisabled || obj->m_isNoTouch) return false;
        return isSpikeId(obj->m_objectID) || obj->m_objectRadius > 0.f;
    }

    inline Tri spikeShape(GameObject* obj) {
        auto const size = obj->getContentSize();
        auto const pos = obj->getPosition();
        return spikeTriangle({pos.x, pos.y}, size.width, size.height, obj->getScaleX(), obj->getScaleY(),
                             obj->isFlipY(), obj->getRotationX());
    }

    inline float sawRadius(GameObject* obj) {
        auto const size = obj->getContentSize();
        float own = obj->m_objectRadius * std::max(std::abs(obj->getScaleX()), std::abs(obj->getScaleY()));
        return std::max(own, visualRadius(size.width, size.height, obj->getScaleX(), obj->getScaleY()));
    }

    inline bool accurateHit(GameObject* obj, Box const& box) {
        if (isSpikeId(obj->m_objectID)) return triangleHitsBox(spikeShape(obj), box);
        auto const pos = obj->getPosition();
        return circleHitsBox({pos.x, pos.y}, sawRadius(obj), box);
    }

    inline std::vector<CCPoint> accurateOutline(GameObject* obj) {
        std::vector<CCPoint> points;
        if (isSpikeId(obj->m_objectID)) {
            for (auto const& p : spikeShape(obj).p) points.push_back(ccp(p.x, p.y));
        } else {
            auto const pos = obj->getPosition();
            float r = sawRadius(obj);
            for (int i = 0; i < 24; ++i) {
                float a = static_cast<float>(i) * 6.2831853f / 24.f;
                points.push_back(ccp(pos.x + r * std::cos(a), pos.y + r * std::sin(a)));
            }
        }
        return points;
    }

    // --- Custom Level Complete screen ---
    // empty = keep what the game shows
    inline std::string completeText(char const* id) {
        return on("custom-complete") ? Mod::get()->getSettingValue<std::string>(id) : std::string();
    }

    inline bool isCompleteSprite(CCSprite* sprite) {
        for (auto name : {"GJ_levelComplete_001.png", "GJ_practiceComplete_001.png"}) {
            auto frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name);
            if (!frame || sprite->getTexture() != frame->getTexture()) continue;
            auto const a = sprite->getTextureRect();
            auto const b = frame->getRect();
            if (a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.size.width == b.size.width && a.size.height == b.size.height) return true;
        }
        return false;
    }

    // Puts our title where the "Level Complete!" picture is, and keeps a long message inside the screen.
    // The picture stays as an empty holder, so its pop-in and fade animations also move our text.
    inline void styleCompleteScreen(CCNode* parent, std::string const& title, std::string const& message, int depth) {
        if (!parent || !parent->getChildren()) return;
        for (auto child : CCArrayExt<CCNode*>(parent->getChildren())) {
            auto sprite = typeinfo_cast<CCSprite*>(child);
            if (sprite && !title.empty() && isCompleteSprite(sprite)) {
                auto label = CCLabelBMFont::create(title.c_str(), "goldFont.fnt");
                label->limitLabelWidth(sprite->getContentSize().width, 1.5f, 0.2f);
                sprite->setTextureRect(CCRect(0.f, 0.f, 0.f, 0.f));
                sprite->setCascadeOpacityEnabled(true);
                sprite->addChild(label);
                log::info("Moded: custom level complete title shown");
                continue;
            }
            auto text = typeinfo_cast<CCLabelBMFont*>(child);
            if (text && !message.empty() && message == text->getString()) {
                text->limitLabelWidth(320.f, text->getScale(), 0.2f);
                continue;
            }
            if (depth > 0) styleCompleteScreen(child, title, message, depth - 1);
        }
    }

    // --- Decorate: hiding parts of the screen ---
    // A node that Moded keeps hidden. It remembers how the node was, so it can be given back.
    struct HiddenNode {
        bool active = false;
        bool original = true;
    };

    inline void hideNode(CCNode* node, bool hide, HiddenNode& state) {
        if (!node) return;
        if (hide) {
            if (!state.active) {
                state.original = node->isVisible();
                state.active = true;
            }
            if (node->isVisible()) node->setVisible(false);
        } else if (state.active) {
            state.active = false;
            node->setVisible(state.original);
        }
    }

    // BEGIN-UI-DATA (plain C++ only, no Geode types)
    // --- panel pages: every tab is a list of pages, every page a header + a list of rows ---
    enum class RowKind { Toggle, Stepper, Presets, Cycle, Action };
    enum Act { ActNone = 0, ActDisableHacks = 1, ActBotSave = 2, ActBotLoad = 3, ActBotClear = 4, ActPlayIntro = 5, ActEditComplete = 6 };

    inline constexpr char const* HB_COLOR_NAMES[8] = {
        "Yellow", "Red", "Blue", "Cyan", "Green", "Pink", "Orange", "White",
    };
    inline constexpr char const* HIDE_ICON_NAMES[4] = {"Show All", "Hide P1", "Hide P2", "Hide Both"};
    inline constexpr char const* RAINBOW_PART_NAMES[3] = {"Both", "Primary", "Secondary"};

    inline constexpr char const* BUTTON_COLOR_NAMES[9] = {
        "White", "Cyan", "Pink", "Green", "Yellow", "Orange", "Purple", "Red", "Rainbow",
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

    // a switch with an "Edit" button next to it
    inline Row mkToggleEdit(char const* id, char const* text, int action) {
        Row r = mkToggle(id, text);
        r.action = action;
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

    // Tabs 0-4 (Hacks, Decorate, Safe, SpeedHack, Bot). Labels (5) and Info (6) are built by hand.
    inline constexpr int DATA_TABS = 5;

    inline TabData const& tabData(int tab) {
        static TabData const data[DATA_TABS] = {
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
                            mkAction(ActDisableHacks, "Disable All Hacks", true),
                        },
                    },
                    {
                        "Hitbox hacks - may get you banned",
                        {
                            mkToggle("hitbox-border", "Hitbox Border", true),
                            mkToggle("accurate-hitbox", "Accurate Hitbox", true),
                            mkToggle("hit-border", "Hit Border (Thread)", true),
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
                        "Gameplay hacks - may get you banned",
                        {
                            mkToggle("jump-hack", "Jump Hack", true),
                            mkToggle("auto-click", "Auto Clicker", true),
                            mkStepper("auto-click-cps", "Clicks per second", 1.0, 1.0, 20.0, 0, "", true, true),
                            mkToggle("frame-step", "Frame Stepper", true),
                        },
                    },
                    {
                        "Hitbox options",
                        {
                            mkToggle("hitbox-fill", "Hitbox Fill"),
                            mkStepper("hitbox-fill-opacity", "Fill opacity", 5.0, 10.0, 100.0, 0, "%", true),
                            mkToggle("hitbox-collision", "Collision Zones"),
                            mkStepper("hitbox-width", "Outline width", 0.25, 0.5, 3.0, 2, "x"),
                            mkStepper("hitbox-trail-length", "Trail length", 10.0, 10.0, 120.0, 0, "", true),
                        },
                    },
                    {
                        "Hitbox colors",
                        {
                            mkCycle("hitbox-player-color", "Player color", HB_COLOR_NAMES, 8, true),
                            mkCycle("hitbox-hazard-color", "Hazard color", HB_COLOR_NAMES, 8, true),
                            mkCycle("hitbox-solid-color", "Solid color", HB_COLOR_NAMES, 8, true),
                        },
                    },
                    {
                        "Assist - may get you banned",
                        {
                            mkToggle("trajectory", "Show Trajectory", true),
                            mkStepper("trajectory-length", "Path length", 10.0, 20.0, 180.0, 0, "f", true, true),
                            mkToggle("trajectory-fall", "Show Fall Path", true),
                            mkToggle("layout-mode", "Layout Mode", true),
                        },
                    },
                    {
                        "FPS Bypass - may get you banned",
                        {
                            mkToggle("fps-bypass", "FPS Bypass", true),
                            mkStepper("fps-value", "FPS limit", 10.0, 30.0, 1000.0, 0, "", true, true),
                            mkPresets("fps-value", {60.0, 120.0, 144.0, 240.0, 360.0, 480.0}, 30.0, 1000.0, "", true),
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
                            mkToggle("death-flash", "Death Flash"),
                            mkToggle("intro-banner", "Level Name Banner"),
                        },
                    },
                    {
                        "Icon looks - visual only",
                        {
                            mkStepper("icon-opacity", "Icon opacity", 10.0, 10.0, 100.0, 0, "%"),
                            mkCycle("hide-icons", "Hide icons", HIDE_ICON_NAMES, 4),
                            mkCycle("rainbow-part", "Rainbow part", RAINBOW_PART_NAMES, 3),
                            mkToggle("rainbow-labels", "Rainbow Labels"),
                        },
                    },
                    {
                        "Level looks - visual only",
                        {
                            mkToggle("rainbow-bg", "Rainbow Background"),
                            mkToggle("rainbow-hitboxes", "Rainbow Hitboxes"),
                            mkToggle("hide-ground", "Hide Ground"),
                            mkToggle("hide-bg", "Hide Background"),
                        },
                    },
                    {
                        "Screen effects",
                        {
                            mkToggle("screen-dimmer", "Screen Dimmer"),
                            mkStepper("dimmer-amount", "Dimmer amount", 10.0, 10.0, 80.0, 0, "%", true),
                            mkToggle("level-tint", "Level Tint"),
                            mkCycle("tint-color", "Tint color", HB_COLOR_NAMES, 8, true),
                            mkStepper("tint-amount", "Tint amount", 5.0, 5.0, 60.0, 0, "%", true),
                        },
                    },
                    {
                        "Showcase looks - hide parts of the screen",
                        {
                            mkToggle("cinematic-bars", "Cinematic Bars"),
                            mkStepper("bars-size", "Bars size", 2.0, 4.0, 20.0, 0, "%", true),
                            mkToggle("hide-attempt-label", "Hide Attempt Label"),
                            mkToggle("hide-percent", "Hide Percentage"),
                            mkToggle("hide-practice-buttons", "Hide Practice Buttons"),
                            mkToggle("hide-progress-bar", "Hide Progress Bar"),
                        },
                    },
                    {
                        "Effects - visual only",
                        {
                            mkToggle("no-glow", "No Glow"),
                            mkToggle("no-particles", "No Particles"),
                            mkToggle("no-shake", "No Camera Shake"),
                            mkToggle("no-spawn-effect", "No Respawn Flash"),
                            mkToggle("no-death-sound", "No Death Sound"),
                            mkToggle("instant-mirror", "Instant Mirror Flip"),
                        },
                    },
                    {
                        "Trails - visual only",
                        {
                            mkToggle("hide-wave-trail", "Hide Wave Trail"),
                            mkStepper("wave-size", "Wave trail size", 0.1, 0.2, 3.0, 1, "x"),
                            mkToggle("solid-wave", "Solid Wave Trail"),
                            mkToggle("rainbow-wave", "Rainbow Wave Trail"),
                            mkToggle("hide-icon-trail", "Hide Icon Trail"),
                            mkToggle("rainbow-ground", "Rainbow Ground"),
                        },
                    },
                    {
                        "More hiding - visual only",
                        {
                            mkToggle("hide-pause-button", "Invisible Pause Button"),
                            mkToggle("hide-checkpoints", "Hide Checkpoint Marks"),
                        },
                    },
                    {
                        "Moded button & intro",
                        {
                            mkCycle("button-color", "Button color", BUTTON_COLOR_NAMES, 9),
                            mkStepper("button-opacity", "Button opacity", 10.0, 20.0, 100.0, 0, "%"),
                            mkStepper("button-size", "Button size", 0.1, 0.5, 1.5, 1, "x"),
                            mkToggle("intro-cutscene", "Intro Cutscene"),
                            mkToggle("intro-keep-music", "Keep Intro Music"),
                            mkAction(ActPlayIntro, "Play Intro"),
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
                    {
                        "Restart & Practice",
                        {
                            mkToggle("instant-restart", "Instant Restart"),
                            mkToggle("practice-zero-complete", "0% Practice Complete"),
                            mkToggle("auto-checkpoint", "Auto Checkpoints"),
                            mkStepper("auto-checkpoint-interval", "Checkpoint every", 0.5, 1.0, 10.0, 1, "s"),
                        },
                    },
                    {
                        "Practice tools",
                        {
                            mkToggle("startpos-switcher", "StartPos Switcher"),
                            mkToggle("practice-music", "Practice Music Sync"),
                            mkToggle("accurate-percent", "Accurate Percentage"),
                            mkToggle("pause-info", "Pause Menu Info"),
                            mkToggle("break-reminder", "Break Reminder"),
                            mkStepper("break-minutes", "Remind every", 5.0, 10.0, 120.0, 0, "m", true),
                        },
                    },
                    {
                        "Level messages",
                        {
                            mkToggleEdit("custom-complete", "Custom Level Complete", ActEditComplete),
                            mkToggle("death-popup", "Death Percent Popup"),
                            mkToggle("session-summary", "Session Summary On Quit"),
                            mkToggle("attempt-milestones", "Attempt Milestones"),
                            mkStepper("percent-decimals", "Percent decimals", 1.0, 0.0, 3.0, 0, "", true),
                            mkToggle("clock-12h", "Clock 12-Hour"),
                        },
                    },
                    {
                        "Account safety & battery",
                        {
                            mkToggle("safe-lock", "Safe Mode Lock"),
                            mkToggle("hacks-off-launch", "Hacks Off On Launch"),
                            mkToggle("hacks-off-exit", "Hacks Off On Level Exit"),
                            mkToggle("menu-fps-saver", "Menu & Pause FPS Saver"),
                            mkStepper("menu-fps", "Menu FPS", 5.0, 15.0, 60.0, 0, "", true),
                        },
                    },
                    {
                        "Shadow Mode - visual only",
                        {
                            mkToggle("shadow-mode", "Shadow Mode (silhouette)"),
                            mkToggle("shadow-hide-deco", "Shadow: Hide Decoration"),
                            mkStepper("shadow-bg", "Grey background", 5.0, 10.0, 90.0, 0, "%", true),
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
            // 4 - Bot (red)
            {
                "Turn Record on, restart the level, then play it",
                true,
                {
                    {
                        "Showcase Bot - may get you banned",
                        {
                            mkToggle("bot-record", "Record Macro", true),
                            mkToggle("bot-replay", "Replay Macro", true),
                            mkAction(ActBotSave, "Save Macro"),
                            mkAction(ActBotLoad, "Load Macro"),
                            mkAction(ActBotClear, "Clear Macro", true),
                        },
                    },
                    {
                        "Showcase options",
                        {
                            mkToggle("bot-clean", "Clean Screen On Replay"),
                            mkToggle("bot-autoload", "Auto Load Macro"),
                        },
                    },
                },
            },
        };
        return data[tab];
    }

    // The values the "..." button of a stepper offers (at most 12). Known settings get a hand-made list,
    // every other one gets values spread over its range on the step grid.
    inline std::vector<double> pickerValues(Row const& row) {
        std::vector<double> out;
        if (row.hi <= row.lo) return out;  // nothing to choose from
        auto add = [&](double v) {
            if (v < row.lo - 1e-9 || v > row.hi + 1e-9) return;
            for (double e : out) {
                if (e - v < 1e-9 && v - e < 1e-9) return;
            }
            out.push_back(v);
        };
        std::string id = row.id;
        if (id == "fps-value") {
            for (double v : {30.0, 60.0, 90.0, 120.0, 144.0, 165.0, 240.0, 300.0, 360.0, 480.0, 500.0, 1000.0}) add(v);
        } else if (id == "speed") {
            for (double v : {0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0, 4.0, 5.0, 10.0}) add(v);
        } else if (id == "wave-size") {
            for (double v : {0.2, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 2.5, 3.0}) add(v);
        } else if (id == "menu-fps") {
            for (double v : {15.0, 20.0, 24.0, 30.0, 40.0, 45.0, 60.0}) add(v);
        } else if (id == "respawn-time") {
            for (double v : {0.0, 0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0}) add(v);
        } else if (id == "noclip-autokill-percent") {
            for (double v : {50.0, 60.0, 70.0, 75.0, 80.0, 85.0, 90.0, 95.0, 99.0}) add(v);
        } else {
            // every step if there are few of them, otherwise round numbers (multiples of a bigger stride)
            double step = row.step > 0.0 ? row.step : (row.hi - row.lo) / 10.0;
            int count = static_cast<int>((row.hi - row.lo) / step + 0.5) + 1;
            if (count <= 12) {
                for (int i = 0; i < count; ++i) add(std::round((row.lo + step * i) * 1e6) / 1e6);
            } else {
                long k = static_cast<long>(std::ceil((count - 1) / 10.0));
                double stride = static_cast<double>(k) * step;
                add(row.lo);
                for (long m = static_cast<long>(std::ceil(row.lo / stride - 1e-9)); static_cast<double>(m) * stride <= row.hi + 1e-9; ++m) {
                    add(std::round(static_cast<double>(m) * stride * 1e6) / 1e6);
                }
                add(row.hi);
            }
        }
        if (out.size() > 12) out.resize(12);
        return out;
    }

    // number of options in a tab (a presets row shares its setting with a stepper, so it does not count)
    inline int featureCount(int tab) {
        int n = 0;
        for (auto const& page : tabData(tab).pages) {
            for (auto const& row : page.rows) {
                if (row.kind != RowKind::Presets) ++n;
            }
        }
        return n;
    }

    // --- changelog shown in the Info tab (short lines; the full text is in changelog.md) ---
    struct ChangeEntry {
        char const* version;
        std::vector<char const*> lines;
    };

    inline std::vector<ChangeEntry> const& changelog() {
        static std::vector<ChangeEntry> const data = {
            {"v2.6.1", {
                "Hit Border (Thread) is back",
                "Updated to Geode 6.2.0",
            }},
            {"v2.6.0", {
                "Hacks: Hitbox Border (turns on Show Hitboxes)",
                "Hacks: Accurate Hitbox for spikes and saws",
                "Safe: Custom Level Complete screen",
                "Edit the title and the white message",
            }},
            {"v2.5.1", {
                "The intro plays when you first open this panel",
                "It no longer plays on the game's main menu",
            }},
            {"v2.5.0", {
                "The Moded button can be dragged anywhere",
                "Its position is saved",
                "New intro cutscene with music on the main menu",
                "Decorate: intro on/off, keep music, Play Intro",
            }},
            {"v2.4.0", {
                "Hacks: Jump Hack, Auto Clicker, Frame Stepper",
                "Safe: StartPos Switcher, Practice Music Sync",
                "Safe: Accurate %, Pause Info, Break Reminder",
                "Decorate: No Glow / Particles / Shake and more",
                "Decorate: wave trail options, Rainbow Ground",
                "11 new labels, including a Cheat indicator",
                "Safe Mode remembers hacks used in the attempt",
            }},
            {"v2.3.3", {
                "Shadow Mode: black icon, blocks, spikes and ground",
                "Grey background (brightness can be changed)",
                "Level name hidden in Shadow Mode (guess the level)",
            }},
            {"v2.3.2", {
                "Moded no longer touches the level editor at all",
                "Bot runs inside the level only (one hook less)",
                "New setting: Show Moded Button (Geode settings)",
            }},
            {"v2.3.1", {
                "Crash fixes: label font, quick taps, bad rows",
                "No frame-rate changes on phones (PC / Mac only)",
            }},
            {"v2.3.0", {
                "Hitboxes: stronger fill, Fill Opacity, Collision Zones",
                "Hitbox options split in two pages (options, colors)",
                "New ... button next to numbers: pick a ready value",
                "Bot: Replay loads the saved macro by itself",
                "Bot: a finished recording is saved automatically",
                "Bot status label shows while the bot is working",
                "Panel: page buttons in the middle, away from edges",
            }},
            {"v2.2.0", {
                "0% Practice Complete replaces One Attempt Practice",
                "Safe: Death Percent Popup, Session Summary on quit",
                "Safe: Attempt Milestones, Percent Decimals, 12h clock",
                "Safe: Menu & Pause FPS Saver (battery saver)",
                "Decorate: Screen Dimmer, Level Tint, Cinematic Bars",
                "Decorate: Death Flash, Level Name Banner",
                "Decorate: Rainbow Hitboxes, Moded button color",
            }},
            {"v2.1.0", {
                "Safe: Instant Restart, One Attempt Practice",
                "Safe: Auto Checkpoints in practice mode",
                "Safe: Safe Mode Lock, Hacks Off On Launch / Exit",
                "Decorate: Icon Opacity, Hide Icons, Rainbow Part",
                "Decorate: Rainbow Labels, Rainbow Background",
                "Decorate: Hide Ground / Background",
                "Decorate: hide Attempt, Percentage, Practice buttons",
            }},
            {"v2.0.1", {
                "Fixed the Android build error (Bot macro saving)",
                "Macros now live in the mod's saved data",
            }},
            {"v2.0.0", {
                "New Bot tab: record and replay macros for showcases",
                "Save, load and clear one macro per level",
                "Show Trajectory: predicts the cube's jump path",
                "Layout Mode: only gameplay blocks, no decoration",
                "Shadow Mode: black and white level, no decoration",
                "New labels: Bot status, Position, Speed, Game mode",
                "Info shows feature counts, categories, changelog",
                "Tidier panel: 7 tabs, a title on every page",
                "Safe Mode also counts Trajectory and Bot Replay",
            }},
            {"v1.9.0", {
                "Noclip Player 1 / 2 and Noclip Flash",
                "Hitbox options: fill, width, trail, colors",
                "Safe Mode Warning and a completion message",
                "SpeedHack: only inside levels",
                "Button opacity and size, Reset Label Styles",
                "6 new labels (17 total)",
            }},
            {"v1.8.0", {
                "Noclip accuracy and deaths, Noclip Auto-Kill",
                "Disable All Hacks; Safe Mode blocks completions",
                "SpeedHack Audio, FPS Bypass with presets",
                "Rainbow Icon, No Death Effect",
                "Auto Practice Mode, Custom Respawn Time",
                "6 new labels, pages in the panel",
            }},
            {"v1.7.0", {
                "New neon M logo for the floating button",
                "Removed No Spikes (Noclip does it better)",
                "Much clearer hitboxes and hitbox trail",
            }},
            {"v1.6.0", {
                "Show Hitboxes rewritten: drawn by Moded itself",
                "Hitbox Trail, Confirm Restart, Confirm Exit",
                "Percentage and Clock labels, label fonts",
                "Live preview in the label editor",
            }},
            {"v1.5.0", {
                "Button hidden while you play, shown when paused",
                "Label editor: corner, size, opacity and color",
            }},
            {"v1.4.0", {
                "Neon panel look: glowing frame and tabs",
                "Show Hitboxes moved to the Hacks tab",
            }},
            {"v1.3.0", {
                "6-tab panel: Hacks, Decorate, Safe, SpeedHack...",
                "FPS, CPS and Attempt labels",
            }},
            {"v1.2.0", {
                "Floating button and the first Moded panel",
                "SpeedHack with presets, Info tab with Discord",
            }},
            {"v1.0.0", {
                "First release: Noclip, SpeedHack, Safe Mode,",
                "Show Hitboxes and Unlock All Icons & Colors",
            }},
        };
        return data;
    }

    struct ChangePage {
        std::string title;
        std::vector<char const*> lines;
    };

    // the changelog cut into pages of at most 7 lines
    inline std::vector<ChangePage> const& changelogPages() {
        static std::vector<ChangePage> const pages = [] {
            std::vector<ChangePage> out;
            for (auto const& entry : changelog()) {
                size_t total = (entry.lines.size() + 6) / 7;
                for (size_t p = 0; p < total; ++p) {
                    ChangePage page;
                    page.title = entry.version;
                    if (total > 1) page.title += " (" + std::to_string(p + 1) + "/" + std::to_string(total) + ")";
                    for (size_t i = p * 7; i < entry.lines.size() && i < (p + 1) * 7; ++i) {
                        page.lines.push_back(entry.lines[i]);
                    }
                    out.push_back(std::move(page));
                }
            }
            return out;
        }();
        return pages;
    }
    // END-UI-DATA

    inline std::string formatValue(Row const& row, double value) {
        if (row.isInt) return fmt::format("{}{}", static_cast<long long>(std::llround(value)), row.suffix);
        return fmt::format("{:.{}f}{}", value, row.decimals, row.suffix);
    }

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
    if (moded::on("hacks-off-launch")) moded::disableHacks();
    log::info("Moded {} by HoangPhuccGD loaded", Mod::get()->getVersion().toVString());
    log::info("Join the community: {}", moded::DISCORD);
}

// ---------------------------------------------------------------------
// Intro cutscene: plays the first time the Moded panel is opened. Timed with a real clock (not the game's dt),
// so it stays in step with the music even when a frame is slow or SpeedHack is on.
// ---------------------------------------------------------------------
class ModedIntro : public CCLayer {
protected:
    // seconds, placed on the beats of Victory_Time.mp3
    static constexpr float BEAT = 0.691f, LOGO = 1.00f, TITLE = 2.39f, DROP = 3.76f, INFO = 4.46f, EXIT = 6.52f;

    CCLayerColor* m_back = nullptr;
    CCLayerColor* m_flash = nullptr;
    CCDrawNode* m_draw = nullptr;
    CCSprite* m_logo = nullptr;
    std::vector<CCLabelBMFont*> m_letters;
    std::vector<float> m_letterX;
    CCLabelBMFont* m_author = nullptr;
    CCLabelBMFont* m_info = nullptr;
    CCLabelBMFont* m_skip = nullptr;
    moded::Clock::time_point m_start;
    int m_ticks = 0;
    float m_time = 0.f;
    float m_exitAt = EXIT;
    float m_fade = 0.8f;
    float m_logoScale = 1.f;
    std::function<void()> m_done;  // runs when the cutscene is over (opens the panel)

    static float prog(float t, float start, float duration) { return std::clamp((t - start) / duration, 0.f, 1.f); }
    static float easeOut(float x) { float y = 1.f - x; return 1.f - y * y * y; }
    static float easeBack(float x) { float y = x - 1.f; return 1.f + 2.70158f * y * y * y + 1.70158f * y * y; }
    static GLubyte alpha8(float a) { return static_cast<GLubyte>(std::clamp(a, 0.f, 1.f) * 255.f); }
    static float noise(int i, float k) { float v = std::sin(static_cast<float>(i) * k) * 43758.5453f; return v - std::floor(v); }

    CCLabelBMFont* makeText(char const* text, char const* font, float scale, CCPoint pos) {
        auto label = CCLabelBMFont::create(text, font);
        label->setScale(scale);
        label->setPosition(pos);
        label->setOpacity(0);
        this->addChild(label, 3);
        return label;
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::get()->getWinSize();

        m_back = CCLayerColor::create(ccc4(5, 8, 24, 255), win.width, win.height);
        this->addChild(m_back, 0);
        m_draw = CCDrawNode::create();
        m_draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        this->addChild(m_draw, 1);

        m_logo = CCSprite::create(fmt::format("{}/moded-button.png", Mod::get()->getID()).c_str());
        if (m_logo) {
            m_logoScale = win.height * 0.34f / std::max(1.f, m_logo->getContentSize().height);
            m_logo->setPosition({win.width / 2.f, win.height * 0.66f});
            m_logo->setOpacity(0);
            this->addChild(m_logo, 2);
        }

        // "MODED", one label per letter so each can drop on its own
        float total = 0.f;
        for (char c : std::string("MODED")) {
            auto letter = this->makeText(std::string(1, c).c_str(), "goldFont.fnt", 1.5f, {0.f, win.height * 0.37f});
            m_letters.push_back(letter);
            total += letter->getScaledContentSize().width;
        }
        float x = win.width / 2.f - total / 2.f;
        for (auto letter : m_letters) {
            float w = letter->getScaledContentSize().width;
            m_letterX.push_back(x + w / 2.f);
            x += w;
        }

        int features = moded::LABEL_COUNT;
        for (int t = 0; t < moded::DATA_TABS; ++t) features += moded::featureCount(t);
        m_author = this->makeText("by HoangPhuccGD", "bigFont.fnt", 0.5f, {win.width / 2.f, win.height * 0.22f});
        auto info = fmt::format("{}  -  {} features", Mod::get()->getVersion().toVString(), features);
        m_info = this->makeText(info.c_str(), "bigFont.fnt", 0.32f, {win.width / 2.f, win.height * 0.14f});
        m_info->setColor(ccc3(110, 235, 255));
        m_skip = this->makeText("Tap to skip", "chatFont.fnt", 0.6f, {win.width - 45.f, 14.f});

        m_flash = CCLayerColor::create(ccc4(255, 255, 255, 0), win.width, win.height);
        this->addChild(m_flash, 4);

        this->setTouchEnabled(true);
        this->scheduleUpdate();
        return true;
    }

    // above the game's menus and the Moded button: nothing behind can be tapped during the cutscene
    void registerWithTouchDispatcher() override {
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -700, true);
    }

    bool ccTouchBegan(CCTouch*, CCEvent*) override {
        if (m_time > 0.3f && m_time < m_exitAt) {  // skip: fade out from here
            m_exitAt = m_time;
            m_fade = 0.35f;
        }
        return true;
    }

    void onEnter() override {
        CCLayer::onEnter();
        moded::introActive() = true;
    }

    void onExit() override {
        moded::introActive() = false;
        CCLayer::onExit();
    }

    static void playSong() {
        auto path = Mod::get()->getResourcesDir() / "Victory_Time.mp3";
        if (!path.exists()) return;
        FMODAudioEngine::sharedEngine()->playMusic(path.string(), true, 0.f, 0);
    }

    void update(float) override {
        if (m_ticks < 3) {  // let the loading hitch pass, then start the music and the clock together
            if (++m_ticks == 3) {
                m_start = moded::Clock::now();
                playSong();
            }
            return;
        }
        m_time = std::chrono::duration<float>(moded::Clock::now() - m_start).count();
        float t = m_time;
        float out = prog(t, m_exitAt, m_fade);
        float exit = out * out * out;
        float keep = 1.f - exit;
        if (out >= 1.f) {
            this->finish();
            return;
        }

        auto win = CCDirector::get()->getWinSize();
        CCPoint center = {win.width / 2.f, win.height * 0.66f};
        m_back->setOpacity(alpha8(keep));
        m_draw->clear();

        // rising neon dust
        for (int i = 0; i < 40; ++i) {
            float px = noise(i, 12.9898f) * win.width;
            float py = std::fmod(noise(i, 78.233f) * win.height + t * (12.f + 30.f * noise(i, 39.425f)), win.height);
            float a = (0.2f + 0.4f * noise(i, 4.1f)) * prog(t, 0.2f, 1.f) * keep;
            m_draw->drawDot({px, py}, 0.8f + 1.6f * noise(i, 9.7f), i % 2 ? ccc4f(0.3f, 0.9f, 1.f, a) : ccc4f(1.f, 0.35f, 0.65f, a));
        }

        // lines sweeping in from both sides, meeting on the first beat
        float lineAlpha = (1.f - prog(t, LOGO, 0.35f)) * keep;
        for (int i = 0; lineAlpha > 0.f && i < 4; ++i) {
            float head = easeOut(prog(t, 0.08f * i, LOGO - 0.08f * i)) * center.x;
            float tail = easeOut(prog(t, 0.3f + 0.08f * i, 0.9f)) * center.x;
            float y = center.y + (static_cast<float>(i) - 1.5f) * 14.f;
            m_draw->drawSegment({tail, y}, {head, y}, 1.5f, ccc4f(0.2f, 0.9f, 1.f, lineAlpha));
            m_draw->drawSegment({win.width - tail, y + 6.f}, {win.width - head, y + 6.f}, 1.5f, ccc4f(1.f, 0.3f, 0.65f, lineAlpha));
        }

        // soft glow behind the logo, pulsing on every beat
        float pulse = t < LOGO ? 0.f : std::exp(-7.f * std::fmod(t - LOGO, BEAT));
        float shown = easeOut(prog(t, LOGO, 0.6f));
        for (int i = 0; i < 4; ++i) {
            float radius = win.height * (0.15f + 0.035f * i) * shown * (1.f + 0.06f * pulse);
            m_draw->drawDot(center, radius, ccc4f(0.1f, 0.6f, 1.f, 0.06f * shown * keep));
        }

        // shockwave rings
        auto ring = [&](float start, float size, ccColor4F color) {
            float p = prog(t, start, 0.8f);
            if (p <= 0.f || p >= 1.f) return;
            float radius = 20.f + size * easeOut(p);
            color.a = (1.f - p) * keep;
            for (int i = 0; i < 48; ++i) {
                float a1 = i * 6.2831853f / 48.f, a2 = (i + 1) * 6.2831853f / 48.f;
                m_draw->drawSegment(center + ccp(std::cos(a1), std::sin(a1)) * radius,
                                    center + ccp(std::cos(a2), std::sin(a2)) * radius, 1.2f, color);
            }
        };
        ring(LOGO, win.height * 0.5f, ccc4f(0.2f, 0.9f, 1.f, 1.f));
        ring(LOGO + BEAT, win.height * 0.4f, ccc4f(1.f, 0.3f, 0.65f, 1.f));
        ring(DROP, win.width * 0.6f, ccc4f(1.f, 0.9f, 0.3f, 1.f));

        // particle burst on the drop
        float burst = prog(t, DROP, 1.3f);
        if (burst > 0.f && burst < 1.f) {
            for (int i = 0; i < 36; ++i) {
                float angle = i * 6.2831853f / 36.f;
                float radius = easeOut(burst) * (90.f + 170.f * noise(i, 21.17f));
                CCPoint pos = center + ccp(std::cos(angle), std::sin(angle)) * radius;
                m_draw->drawDot(pos, 3.5f * (1.f - burst), i % 2 ? ccc4f(1.f, 0.9f, 0.3f, keep) : ccc4f(0.3f, 0.9f, 1.f, keep));
            }
        }

        // underline growing under the title
        float line = easeOut(prog(t, TITLE + 0.7f, 0.6f)) * 110.f;
        if (line > 1.f) {
            m_draw->drawSegment({center.x - line, win.height * 0.285f}, {center.x + line, win.height * 0.285f}, 1.f,
                                ccc4f(0.2f, 0.9f, 1.f, keep));
        }

        if (m_logo) {
            float p = prog(t, LOGO, 0.6f);
            m_logo->setScale(m_logoScale * std::max(0.f, easeBack(p)) * (1.f + 0.07f * pulse + 0.6f * exit));
            m_logo->setRotation(-180.f * (1.f - easeOut(p)));
            m_logo->setOpacity(alpha8(p * 2.f * keep));
        }

        for (size_t i = 0; i < m_letters.size(); ++i) {
            float p = prog(t, TITLE + 0.17f * i, 0.45f);
            float wave = std::sin(t * 4.f + i * 0.7f) * 1.5f * p;
            float y = win.height * 0.37f + (1.f - easeBack(p)) * 60.f + wave + 30.f * exit;
            m_letters[i]->setPosition({m_letterX[i], y});
            m_letters[i]->setOpacity(alpha8(p * 2.f * keep));
        }

        float author = easeOut(prog(t, DROP, 0.5f));
        m_author->setPosition({center.x, win.height * 0.22f - 14.f * (1.f - author)});
        m_author->setOpacity(alpha8(author * keep));
        m_info->setOpacity(alpha8(prog(t, INFO, 0.5f) * keep));
        m_skip->setOpacity(alpha8(0.45f * prog(t, 0.5f, 0.5f) * keep));
        m_flash->setOpacity(alpha8(t < DROP ? 0.f : 0.65f * (1.f - prog(t, DROP, 0.45f)) * keep));
    }

    void finish() {
        this->unscheduleUpdate();
        this->setTouchEnabled(false);
        moded::introActive() = false;
        // the song loops as menu music until you play a level or come back to the menu
        if (!moded::on("intro-keep-music")) GameManager::sharedState()->fadeInMenuMusic();
        this->runAction(CCRemoveSelf::create());
        if (m_done) m_done();
    }

public:
    static ModedIntro* create(std::function<void()> done) {
        auto ret = new ModedIntro();
        ret->m_done = std::move(done);
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---------------------------------------------------------------------
// Value picker: the "..." button next to a number (FPS, speed, opacity...) or a list (colors)
// opens this window with ready-made values, so there is no need to tap + or - many times
// ---------------------------------------------------------------------
class ModedPicker : public Popup {
protected:
    moded::Row const* m_row = nullptr;
    std::function<void()> m_done;
    std::vector<double> m_values;

    // small neon-outlined button, the same look as the pills of the panel
    void makePill(char const* text, CCSize size, ccColor3B edge, ccColor3B fill, ccColor3B textColor, int tag, SEL_MenuHandler cb, CCPoint offset) {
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
        layer(CCSize(size.width + 6.f, size.height + 6.f), edge, 45);
        layer(size, edge, 255);
        layer(CCSize(size.width - 3.f, size.height - 3.f), fill, 255);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setColor(textColor);
        label->setScale(0.5f);
        label->limitLabelWidth(size.width - 10.f, 0.5f, 0.1f);
        label->setPosition(center);
        node->addChild(label);

        auto button = CCMenuItemSpriteExtra::create(node, this, cb);
        button->setTag(tag);
        m_buttonMenu->addChildAtPosition(button, Anchor::Center, offset);
    }

    bool init(moded::Row const* row, std::function<void()> done) {
        if (!row || (row->kind != moded::RowKind::Stepper && row->kind != moded::RowKind::Cycle)) return false;
        if (row->kind == moded::RowKind::Cycle && (!row->names || row->count <= 0)) return false;
        if (!Popup::init(300.f, 214.f)) return false;
        m_row = row;
        m_done = std::move(done);
        this->setID("moded-picker"_spr);
        m_buttonMenu->setZOrder(10);

        // neon look instead of the brown frame
        if (auto bg = m_mainLayer->getChildByType<CCScale9Sprite>(0)) bg->setVisible(false);
        ccColor3B edge = ccc3(0, 215, 255);
        ccColor3B navy = ccc3(8, 20, 62);
        auto addPanel = [&](CCSize size, ccColor3B color, GLubyte opacity) {
            auto panel = CCScale9Sprite::create("square02b_001.png", {0.f, 0.f, 80.f, 80.f});
            panel->setContentSize(size);
            panel->setColor(color);
            panel->setOpacity(opacity);
            m_mainLayer->addChildAtPosition(panel, Anchor::Center);
        };
        addPanel(CCSize(306.f, 220.f), edge, 70);
        addPanel(CCSize(302.f, 216.f), edge, 255);
        addPanel(CCSize(298.f, 212.f), navy, 250);

        auto title = CCLabelBMFont::create(row->text, "goldFont.fnt");
        title->setScale(0.7f);
        title->limitLabelWidth(250.f, 0.7f, 0.2f);
        m_mainLayer->addChildAtPosition(title, Anchor::Center, ccp(0.f, 88.f));

        bool isCycle = (row->kind == moded::RowKind::Cycle);
        double current = moded::getNum(*row);
        std::string now = isCycle
            ? std::string("Now: ") + row->names[std::clamp(static_cast<int>(std::llround(current)), 0, std::max(0, row->count - 1))]
            : "Now: " + moded::formatValue(*row, current);
        auto nowLabel = CCLabelBMFont::create(now.c_str(), "bigFont.fnt");
        nowLabel->setScale(0.4f);
        nowLabel->setColor(ccc3(110, 235, 255));
        m_mainLayer->addChildAtPosition(nowLabel, Anchor::Center, ccp(0.f, 66.f));

        if (isCycle) {
            for (int i = 0; i < row->count; ++i) m_values.push_back(static_cast<double>(i));
        } else {
            m_values = moded::pickerValues(*row);
        }

        // a grid of ready-made values: 4 per line (3 for names)
        int columns = isCycle ? 3 : 4;
        float cellW = isCycle ? 84.f : 62.f;
        for (size_t i = 0; i < m_values.size(); ++i) {
            int col = static_cast<int>(i) % columns;
            int line = static_cast<int>(i) / columns;
            float x = (static_cast<float>(col) - (columns - 1) / 2.f) * (cellW + 6.f);
            float y = 34.f - static_cast<float>(line) * 34.f;
            std::string text = isCycle ? std::string(row->names[static_cast<int>(m_values[i])]) : moded::formatValue(*row, m_values[i]);
            bool active = std::abs(m_values[i] - current) < 0.0001;
            ccColor3B textColor = (isCycle && row->colored) ? moded::hitboxColor3(static_cast<int>(m_values[i])) : ccc3(255, 255, 255);
            this->makePill(text.c_str(), CCSize(cellW, 26.f), edge, active ? ccc3(20, 100, 200) : navy, textColor,
                           static_cast<int>(i), menu_selector(ModedPicker::onChoose), ccp(x, y));
        }

        this->makePill("Close", CCSize(110.f, 24.f), edge, navy, ccc3(255, 255, 255), 0,
                       menu_selector(ModedPicker::onCloseButton), ccp(0.f, -84.f));
        return true;
    }

    void onChoose(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        if (tag < 0 || tag >= static_cast<int>(m_values.size())) return;
        moded::setNum(*m_row, m_values[tag]);
        if (m_done) m_done();
        this->onClose(nullptr);
    }

    void onCloseButton(CCObject*) {
        this->onClose(nullptr);
    }

public:
    static ModedPicker* create(moded::Row const* row, std::function<void()> done) {
        auto ret = new ModedPicker();
        if (ret->init(row, std::move(done))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---------------------------------------------------------------------
// Custom Level Complete: edit the title and the white message
// ---------------------------------------------------------------------
class ModedCompleteEditor : public Popup {
protected:
    TextInput* m_title = nullptr;
    TextInput* m_message = nullptr;
    std::function<void()> m_done;

    TextInput* addInput(char const* caption, char const* hint, char const* setting, int maxChars, float y) {
        auto label = CCLabelBMFont::create(caption, "bigFont.fnt");
        label->setScale(0.4f);
        m_mainLayer->addChildAtPosition(label, Anchor::Center, ccp(0.f, y + 24.f));

        auto input = TextInput::create(270.f, hint, "bigFont.fnt");
        input->setCommonFilter(CommonFilter::Any);
        input->setMaxCharCount(maxChars);
        input->setString(Mod::get()->getSettingValue<std::string>(setting), false);
        m_mainLayer->addChildAtPosition(input, Anchor::Center, ccp(0.f, y));
        return input;
    }

    void addButton(char const* text, SEL_MenuHandler callback, float x) {
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(0.7f);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
        m_buttonMenu->addChildAtPosition(button, Anchor::Center, ccp(x, -68.f));
    }

    bool init(std::function<void()> done) {
        if (!Popup::init(320.f, 230.f)) return false;
        m_done = std::move(done);
        this->setTitle("Level Complete Screen");

        m_title = this->addInput("Title (gold text)", "Level Complete!", "complete-title", 30, 38.f);
        m_message = this->addInput("Message (white text)", "Empty = game's message", "complete-message", 40, -26.f);

        this->addButton("Save", menu_selector(ModedCompleteEditor::onSave), -55.f);
        this->addButton("Default", menu_selector(ModedCompleteEditor::onDefault), 55.f);

        auto note = CCLabelBMFont::create("The game's font has no accented letters", "chatFont.fnt");
        note->setScale(0.6f);
        m_mainLayer->addChildAtPosition(note, Anchor::Center, ccp(0.f, -96.f));
        return true;
    }

    void onSave(CCObject*) {
        std::string title = m_title->getString();
        std::string message = m_message->getString();
        Mod::get()->setSettingValue<std::string>("complete-title", title);
        Mod::get()->setSettingValue<std::string>("complete-message", message);
        Mod::get()->setSettingValue<bool>("custom-complete", true);
        log::info("Moded: level complete texts saved (title '{}', message '{}')", title, message);
        Notification::create("Saved", NotificationIcon::Success, 1.5f)->show();
        if (m_done) m_done();
        this->onClose(nullptr);
    }

    void onDefault(CCObject*) {
        m_title->setString("", false);
        m_message->setString("", false);
    }

public:
    static ModedCompleteEditor* create(std::function<void()> done) {
        auto ret = new ModedCompleteEditor();
        if (ret->init(std::move(done))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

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

    // 0-4 are built from moded::tabData, 5 and 6 by hand
    static constexpr int TAB_COUNT = 7;
    static constexpr int TAB_LABELS = 5;
    static constexpr int TAB_INFO = 6;

    static constexpr TabInfo TABS[TAB_COUNT] = {
        {"Hacks", true},
        {"Decorate", false},
        {"Safe", false},
        {"SpeedHack", true},
        {"Bot", true},
        {"Labels", false},
        {"Info", false},
    };

    int m_tab = 0;
    int m_page = 0;  // current page of the current tab
    int m_sub = -1;  // Labels tab: -1 = list, otherwise the label being edited
    std::vector<CCNode*> m_nodes;
    bool m_rebuildQueued = false;  // a rebuild is already waiting for the next frame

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
        CCPoint offset = ccp(-155.f, 84.f - i * 30.f);

        char const* file = red
            ? (selected ? "moded-tab-pink-on.png" : "moded-tab-pink.png")
            : (selected ? "moded-tab-cyan-on.png" : "moded-tab-cyan.png");

        auto back = sprite(file);
        if (!back) {
            // plain fallback
            ccColor3B edge = red ? ccc3(255, 70, 190) : edgeColor();
            ccColor3B fill = selected ? (red ? ccc3(150, 45, 210) : ccc3(20, 100, 200)) : ccc3(10, 18, 55);
            this->addPill(TABS[i].name, CCSize(92.f, 24.f), edge, fill, i, menu_selector(ModedPopup::onTab), offset);
            return;
        }

        auto size = back->getContentSize();
        auto label = CCLabelBMFont::create(TABS[i].name, "bigFont.fnt");
        label->setColor((red && !selected) ? ccc3(255, 150, 230) : white());
        label->setScale(0.5f);
        label->limitLabelWidth(size.width - 28.f, 0.5f, 0.1f);
        label->setPosition({size.width / 2, size.height / 2});
        back->addChild(label);
        back->setScale(0.8f);

        auto button = CCMenuItemSpriteExtra::create(back, this, menu_selector(ModedPopup::onTab));
        button->setTag(i);
        this->place(button, m_buttonMenu, offset);
    }

    // rows are 24 px apart, six per page
    static float rowY(int row) {
        return 58.f - row * 24.f;
    }

    CCLabelBMFont* addToggle(char const* id, char const* text, float y, bool red = false) {
        auto toggler = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(ModedPopup::onToggle), 0.62f);
        toggler->setID(id);
        toggler->toggle(moded::on(id));
        this->place(toggler, m_buttonMenu, ccp(-75.f, y));
        return this->addLabel(text, ccp(-52.f, y), 0.45f, true, red ? pink() : white());
    }

    void addHeader(char const* text, bool red) {
        auto label = this->addLabel(text, ccp(55.f, 82.f), 0.4f, false, red ? pink() : cyan());
        label->limitLabelWidth(215.f, 0.4f, 0.1f);
    }

    void addFooter(char const* text, bool red = false) {
        auto label = this->addLabel(text, ccp(55.f, -103.f), 0.28f, false, red ? pink() : white());
        label->limitLabelWidth(255.f, 0.28f, 0.1f);
    }

    // < page > in the middle of the bottom edge (inside the panel, away from its rounded corners)
    void addPager(int pages) {
        if (pages <= 1) return;
        this->addPill("<", CCSize(30.f, 18.f), edgeColor(), navyColor(), -1, menu_selector(ModedPopup::onPage), ccp(15.f, -86.f));
        auto text = fmt::format("{}/{}", m_page + 1, pages);
        this->addLabel(text.c_str(), ccp(55.f, -86.f), 0.45f, false, cyan());
        this->addPill(">", CCSize(30.f, 18.f), edgeColor(), navyColor(), 1, menu_selector(ModedPopup::onPage), ccp(95.f, -86.f));
    }

    int pageCount() const {
        if (m_tab < moded::DATA_TABS) return static_cast<int>(moded::tabData(m_tab).pages.size());
        if (m_tab == TAB_LABELS && m_sub < 0) return (moded::LABEL_COUNT + moded::LABELS_PER_PAGE - 1) / moded::LABELS_PER_PAGE;
        if (m_tab == TAB_INFO && m_sub == 0) return static_cast<int>(moded::changelogPages().size());
        return 1;
    }

    static std::string valueText(moded::Row const& row) {
        return moded::formatValue(row, moded::getNum(row));
    }

    // --- generic rows (Hacks, Decorate, Safe, SpeedHack) --------------
    void addRow(moded::Row const& row, int index) {
        float y = rowY(index);
        ccColor3B edge = edgeColor();
        ccColor3B navy = navyColor();

        switch (row.kind) {
            case moded::RowKind::Toggle:
                if (row.action == moded::ActNone) {
                    this->addToggle(row.id, row.text, y, row.red);
                } else {
                    // keep the name clear of the Edit button
                    this->addToggle(row.id, row.text, y, row.red)->limitLabelWidth(188.f, 0.45f, 0.1f);
                    this->addPill("Edit", CCSize(44.f, 22.f), edge, navy, row.action, menu_selector(ModedPopup::onAction), ccp(165.f, y));
                }
                break;

            case moded::RowKind::Stepper: {
                auto step = menu_selector(ModedPopup::onStep);
                CCSize smallSize(34.f, 22.f);
                auto name = this->addLabel(row.text, ccp(-85.f, y), 0.45f, true, row.red ? pink() : white());
                name->limitLabelWidth(112.f, 0.45f, 0.2f);
                this->addPill("-", smallSize, edge, navy, index * 10 + 0, step, ccp(60.f, y));
                auto value = valueText(row);
                auto valueLabel = this->addLabel(value.c_str(), ccp(100.f, y), 0.55f, false, white(), 1);
                valueLabel->limitLabelWidth(40.f, 0.55f, 0.2f);
                this->addPill("+", smallSize, edge, navy, index * 10 + 1, step, ccp(140.f, y));
                // the button on the right opens a list of values to pick from
                this->addPill("...", CCSize(30.f, 22.f), edge, navy, index * 10, menu_selector(ModedPopup::onPick), ccp(178.f, y));
                break;
            }

            case moded::RowKind::Presets: {
                double current = moded::getNum(row);
                for (int i = 0; i < row.count; ++i) {
                    float x = 55.f + (static_cast<float>(i) - (row.count - 1) / 2.f) * 46.f;
                    auto text = fmt::format("{:g}{}", row.presets[i], row.suffix);
                    bool active = std::abs(current - row.presets[i]) < 0.0001;
                    this->addPill(text.c_str(), CCSize(44.f, 24.f), edge, active ? activeColor() : navy,
                                  index * 10 + i, menu_selector(ModedPopup::onPreset), ccp(x, y));
                }
                break;
            }

            case moded::RowKind::Cycle: {
                int value = std::clamp(static_cast<int>(std::llround(moded::getNum(row))), 0, std::max(0, row.count - 1));
                ccColor3B textColor = row.colored ? moded::hitboxColor3(value) : white();
                auto name = this->addLabel(row.text, ccp(-85.f, y), 0.45f, true, row.red ? pink() : white());
                name->limitLabelWidth(125.f, 0.45f, 0.2f);
                this->addPill(row.names[value], CCSize(100.f, 22.f), edge, navy, index * 10,
                              menu_selector(ModedPopup::onCycle), ccp(110.f, y), textColor);
                this->addPill("...", CCSize(30.f, 22.f), edge, navy, index * 10, menu_selector(ModedPopup::onPick), ccp(178.f, y));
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
        if (tab == 4 && m_page == 0) {
            // Bot tab, first page: what is in the macro right now
            auto status = moded::botStatus();
            this->addLabel(status.c_str(), ccp(55.f, -62.f), 0.4f, false, cyan());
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
    // --- Info tab -----------------------------------------------------
    void buildInfo() {
        int total = moded::LABEL_COUNT;
        for (int t = 0; t < moded::DATA_TABS; ++t) total += moded::featureCount(t);

        auto name = fmt::format("Moded {}", Mod::get()->getVersion().toVString());
        this->addLabel(name.c_str(), ccp(55.f, 66.f), 0.8f, false, white(), 1);
        this->addLabel("by HoangPhuccGD", ccp(55.f, 46.f), 0.45f, false);
        auto summary = fmt::format("{} features in {} categories", total, TAB_INFO);
        this->addLabel(summary.c_str(), ccp(55.f, 28.f), 0.42f, false, cyan());

        // one button per category with its number of features; tap to jump there
        for (int t = 0; t < TAB_INFO; ++t) {
            int count = (t == TAB_LABELS) ? moded::LABEL_COUNT : moded::featureCount(t);
            auto text = fmt::format("{}: {}", TABS[t].name, count);
            float x = (t % 2 == 0) ? -15.f : 125.f;
            float y = 6.f - (t / 2) * 22.f;
            bool red = TABS[t].red;
            this->addPill(text.c_str(), CCSize(128.f, 20.f), red ? ccc3(255, 70, 190) : edgeColor(), navyColor(),
                          t, menu_selector(ModedPopup::onTab), ccp(x, y), red ? ccc3(255, 150, 230) : white());
        }

        this->addPill("Changelog", CCSize(88.f, 20.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onChangelog), ccp(-40.f, -64.f));
        this->addPill("Discord", CCSize(88.f, 20.f), ccc3(130, 140, 255), ccc3(60, 70, 200), 0, menu_selector(ModedPopup::onDiscord), ccp(55.f, -64.f));
        this->addPill("Reset Labels", CCSize(88.f, 20.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onResetStyles), ccp(150.f, -64.f));
        this->addFooter("Hacks may get you banned - use them at your own risk", true);
    }

    void buildChangelog() {
        auto const& pages = moded::changelogPages();
        m_page = std::clamp(m_page, 0, static_cast<int>(pages.size()) - 1);
        auto const& page = pages[m_page];

        this->addPill("< Back", CCSize(60.f, 22.f), edgeColor(), navyColor(), 0, menu_selector(ModedPopup::onChangelogBack), ccp(-52.f, 82.f));
        auto title = fmt::format("Changelog - {}", page.title);
        auto titleLabel = this->addLabel(title.c_str(), ccp(75.f, 82.f), 0.42f, false, cyan());
        titleLabel->limitLabelWidth(130.f, 0.42f, 0.1f);

        for (size_t i = 0; i < page.lines.size(); ++i) {
            auto line = fmt::format("- {}", page.lines[i]);
            auto label = this->addLabel(line.c_str(), ccp(-85.f, 54.f - static_cast<float>(i) * 20.f), 0.38f, true);
            label->limitLabelWidth(285.f, 0.38f, 0.1f);
        }
        this->addFooter("The full history is in changelog.md");
        this->addPager(static_cast<int>(pages.size()));
    }

    void build() {
        for (int i = 0; i < TAB_COUNT; ++i) this->addTab(i);

        if (m_tab < moded::DATA_TABS) {
            this->buildTab(m_tab);
        } else if (m_tab == TAB_LABELS) {
            if (m_sub < 0) this->buildLabelList();
            else this->buildLabelEditor(m_sub);
        } else {
            if (m_sub == 0) this->buildChangelog();
            else this->buildInfo();
        }
    }

    void rebuildNextFrame() {
        // never delete the button that is being pressed: rebuild on the next frame, and only once
        if (m_rebuildQueued) return;
        m_rebuildQueued = true;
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
        m_rebuildQueued = false;
        if (!this->getParent()) return;  // the panel was closed in the meantime
        for (auto node : m_nodes) {
            if (node) node->removeFromParent();
        }
        m_nodes.clear();
        this->build();
    }

    void onToggle(CCObject* sender) {
        auto toggler = static_cast<CCMenuItemToggler*>(sender);
        // GD flips the toggler after the callback, so the new value is the opposite of the current state
        bool value = !toggler->isToggled();
        std::string id = toggler->getID();

        // Safe Mode Lock: ask before Safe Mode is turned off
        if (!value && id == "safe-mode" && moded::on("safe-lock")) {
            this->rebuildNextFrame();  // puts the switch back until the player confirms
            Ref<ModedPopup> self = this;
            createQuickPopup(
                "Safe Mode",
                "Turn Safe Mode off? Progress made with hacks on can then be saved to your account.",
                "Keep On", "Turn Off",
                [self](FLAlertLayer*, bool off) {
                    if (!off) return;
                    Mod::get()->setSettingValue<bool>("safe-mode", false);
                    self->rebuildNextFrame();
                }
            );
            return;
        }

        Mod::get()->setSettingValue<bool>(id, value);
        log::info("Moded: {} {}", id, value ? "on" : "off");

        // Hitbox Border needs the hitboxes on screen
        if (value && id == "hitbox-border" && !moded::on("hitboxes")) {
            Mod::get()->setSettingValue<bool>("hitboxes", true);
            Notification::create("Show Hitboxes turned on", NotificationIcon::Success, 2.f)->show();
        } else if (!value && id == "hitboxes") {
            Mod::get()->setSettingValue<bool>("hitbox-border", false);
        }

        // the bot either records or replays, never both
        if (value && id == "bot-record") {
            Mod::get()->setSettingValue<bool>("bot-replay", false);
            Notification::create("Bot: recording - restart the level, then play it", NotificationIcon::Success, 3.f)->show();
            this->rebuildNextFrame();
        } else if (value && id == "bot-replay") {
            Mod::get()->setSettingValue<bool>("bot-record", false);
            if (moded::botMacro().empty()) {
                // inside a level: load the saved macro of this level right away
                std::string message;
                bool loaded = moded::botLoad(message);
                if (loaded) {
                    Notification::create("Bot: " + message + " - restart the level to replay it", NotificationIcon::Success, 3.f)->show();
                } else {
                    Notification::create("Bot: " + message + " - record one first", NotificationIcon::Warning, 3.f)->show();
                }
            } else {
                Notification::create("Bot: restart the level to replay the macro", NotificationIcon::Success, 3.f)->show();
            }
            this->rebuildNextFrame();
        }
    }

    // the row of a stepper / presets button: tag = row * 10 + something
    moded::Row const* rowForTag(int tag) const {
        if (m_tab >= moded::DATA_TABS) return nullptr;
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
        if (!row || row->kind != moded::RowKind::Stepper) return;
        double direction = (tag % 10 == 1) ? 1.0 : -1.0;
        moded::setNum(*row, moded::getNum(*row) + direction * row->step);
        this->rebuildNextFrame();
    }

    // tag = row * 10 + preset index
    void onPreset(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        int i = tag % 10;
        if (!row || row->kind != moded::RowKind::Presets || i < 0 || i >= row->count) return;
        moded::setNum(*row, row->presets[i]);
        this->rebuildNextFrame();
    }

    // tag = row * 10: the "..." button of a number or list opens a window with ready-made values
    void onPick(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        if (!row || (row->kind != moded::RowKind::Stepper && row->kind != moded::RowKind::Cycle)) return;
        Ref<ModedPopup> self = this;
        if (auto picker = ModedPicker::create(row, [self]() { self->rebuildNextFrame(); })) picker->show();
    }

    // tag = row * 10: next value in the list, back to the first one after the last
    void onCycle(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        auto row = this->rowForTag(tag);
        if (!row || row->kind != moded::RowKind::Cycle || row->count <= 0 || !row->names) return;
        int value = static_cast<int>(std::llround(moded::getNum(*row))) + 1;
        if (value >= row->count) value = 0;
        moded::setNum(*row, value);
        this->rebuildNextFrame();
    }

    void onAction(CCObject* sender) {
        int action = static_cast<CCNode*>(sender)->getTag();
        if (action == moded::ActPlayIntro) {
            auto scene = CCDirector::get()->getRunningScene();
            if (!scene || PlayLayer::get()) {  // the song would replace the level's music
                Notification::create("Not available inside a level", NotificationIcon::Warning, 2.f)->show();
                return;
            }
            this->onClose(nullptr);
            auto intro = ModedIntro::create([] { if (auto popup = ModedPopup::create()) popup->show(); });
            if (intro) scene->addChild(intro, 20000);
            return;
        }
        if (action == moded::ActEditComplete) {
            Ref<ModedPopup> self = this;
            if (auto editor = ModedCompleteEditor::create([self]() { self->rebuildNextFrame(); })) editor->show();
            return;
        }
        std::string message;
        switch (action) {
            case moded::ActDisableHacks:
                for (auto id : moded::HACK_IDS) Mod::get()->setSettingValue<bool>(id, false);
                log::info("Moded: all hacks disabled");
                Notification::create("All hacks disabled", NotificationIcon::Success, 1.5f)->show();
                break;
            case moded::ActBotSave: {
                bool ok = moded::botSave(message);
                Notification::create(message, ok ? NotificationIcon::Success : NotificationIcon::Error, 2.f)->show();
                break;
            }
            case moded::ActBotLoad: {
                bool ok = moded::botLoad(message);
                Notification::create(message, ok ? NotificationIcon::Success : NotificationIcon::Error, 2.f)->show();
                break;
            }
            case moded::ActBotClear:
                moded::botMacro().clear();
                moded::botIndex() = 0;
                Notification::create("Macro cleared", NotificationIcon::Success, 1.5f)->show();
                break;
            default:
                break;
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

    void onChangelog(CCObject*) {
        m_sub = 0;
        m_page = 0;
        this->rebuildNextFrame();
    }

    void onChangelogBack(CCObject*) {
        m_sub = -1;
        m_page = 0;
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
class ModedButton : public CCLayer {
protected:
    CCSprite* m_look = nullptr;
    float m_appliedOpacity = -1.f;
    float m_appliedSize = -1.f;
    bool m_shown = true;
    bool m_pressed = false;
    bool m_dragging = false;
    CCPoint m_touchStart;
    CCPoint m_grabOffset;

    bool init() override {
        if (!CCLayer::init()) return false;

        // the Moded logo; if the sprite is missing the old round ">_" button is used
        CCSprite* look = CCSprite::create(fmt::format("{}/moded-button.png", Mod::get()->getID()).c_str());
        if (!look) {
            auto label = CCLabelBMFont::create(">_", "bigFont.fnt");
            label->setScale(0.6f);
            look = CircleButtonSprite::create(label, CircleBaseColor::Green, CircleBaseSize::Small);
        }
        m_look = look;
        this->addChild(look);

        // the saved position is a fraction of the screen, so it works on every screen size
        auto win = CCDirector::get()->getWinSize();
        double x = Mod::get()->getSavedValue<double>("button-x", 32.0 / win.width);
        double y = Mod::get()->getSavedValue<double>("button-y", 0.6);
        look->setPosition(this->clampToScreen({static_cast<float>(x) * win.width, static_cast<float>(y) * win.height}));

        this->setTouchEnabled(true);
        return true;
    }

    // above normal menus, so the button can still be tapped and dragged when it sits on top of one
    void registerWithTouchDispatcher() override {
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -600, true);
    }

    CCPoint clampToScreen(CCPoint p) {
        auto win = CCDirector::get()->getWinSize();
        auto size = m_look->getScaledContentSize();
        float hw = size.width / 2.f, hh = size.height / 2.f;
        return {std::clamp(p.x, hw, std::max(hw, win.width - hw)), std::clamp(p.y, hh, std::max(hh, win.height - hh))};
    }

    void press(bool down) {
        float size = m_appliedSize > 0.f ? m_appliedSize : 1.f;
        m_look->stopAllActions();
        m_look->runAction(CCEaseBackOut::create(CCScaleTo::create(0.25f, down ? size * 1.2f : size)));
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (m_pressed || !m_shown || !this->isVisible()) return false;
        auto point = this->convertToNodeSpace(touch->getLocation());
        if (!m_look->boundingBox().containsPoint(point)) return false;
        m_pressed = true;
        m_dragging = false;
        m_touchStart = point;
        m_grabOffset = m_look->getPosition() - point;
        this->press(true);
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        auto point = this->convertToNodeSpace(touch->getLocation());
        // a few pixels of finger wobble still count as a tap
        if (!m_dragging && ccpDistance(point, m_touchStart) > 6.f) m_dragging = true;
        if (m_dragging) m_look->setPosition(this->clampToScreen(point + m_grabOffset));
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        bool tapped = m_pressed && !m_dragging;
        this->endTouch();
        if (tapped) this->onOpen();
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override { this->endTouch(); }

    void endTouch() {
        if (m_dragging) {
            auto win = CCDirector::get()->getWinSize();
            Mod::get()->setSavedValue<double>("button-x", m_look->getPositionX() / win.width);
            Mod::get()->setSavedValue<double>("button-y", m_look->getPositionY() / win.height);
        }
        m_pressed = false;
        m_dragging = false;
        this->press(false);
    }

    // the director removes the button from old scenes (which stops its scheduled update),
    // so the update is scheduled again every time it enters a scene
    void onEnter() override {
        CCLayer::onEnter();
        m_pressed = false;
        m_dragging = false;
        if (m_appliedSize > 0.f) m_look->setScale(m_appliedSize);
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
        if (!m_look) return;
        auto mod = Mod::get();
        float opacity = std::clamp(static_cast<float>(mod->getSettingValue<double>("button-opacity")), 20.f, 100.f);
        float size = std::clamp(static_cast<float>(mod->getSettingValue<double>("button-size")), 0.5f, 1.5f);

        // Button color (the last choice is a rainbow that keeps moving)
        int colorIndex = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("button-color")), 0, 8);
        m_look->setColor(colorIndex == 8 ? moded::hsv(moded::rainbowHue(0.f)) : moded::paletteColor(colorIndex));

        if (opacity != m_appliedOpacity) {
            m_appliedOpacity = opacity;
            m_look->setOpacity(static_cast<GLubyte>(opacity * 255.f / 100.f));
        }
        if (size != m_appliedSize) {
            m_appliedSize = size;
            m_look->setScale(size);
            m_look->setPosition(this->clampToScreen(m_look->getPosition()));
        }
    }

    void refreshVisibility() {
        bool show = true;
        if (PlayLayer::get() || LevelEditorLayer::get()) {
            // in a level: only while the pause menu is open
            auto scene = CCDirector::get()->getRunningScene();
            show = scene && (scene->getChildByType<PauseLayer>(0) != nullptr ||
                             scene->getChildByType<EditorPauseLayer>(0) != nullptr);
        }

        if (!moded::on("show-button") || moded::introActive()) show = false;

        m_shown = show;
        m_look->setVisible(show);
    }

    void onOpen() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || scene->getChildByID("moded-panel"_spr) || moded::introActive()) return;

        auto openPanel = [] { if (auto popup = ModedPopup::create()) popup->show(); };

        // first time the panel is opened after launch: cutscene first, then the panel.
        // Not inside a level, because the song would replace the level's music
        static bool introPlayed = false;
        if (!introPlayed && !PlayLayer::get() && moded::on("intro-cutscene")) {
            if (auto intro = ModedIntro::create(openPanel)) {
                introPlayed = true;
                scene->addChild(intro, 20000);
                return;
            }
        }
        openPanel();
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

        // Nothing of Moded is added to the level editor, and "Show Moded Button" can switch the button off everywhere
        if (!moded::on("show-button") || scene->getChildByType<LevelEditorLayer>(0)) {
            if (button) button->removeFromParent();
            return;
        }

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
    void customSetup() {
        PauseLayer::customSetup();
        if (!moded::on("pause-info") || !PlayLayer::get()) return;
        auto const& stats = moded::session();
        int total = static_cast<int>(std::chrono::duration<double>(moded::Clock::now() - stats.start).count());
        auto text = fmt::format("Attempts {} | Deaths {} | Best {:.1f}% | {:02}:{:02}", stats.attempts, stats.deaths, stats.best, total / 60, total % 60);
        auto label = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
        label->setScale(0.6f);
        label->setAnchorPoint({0.f, 1.f});
        label->setPosition({6.f, CCDirector::get()->getWinSize().height - 4.f});
        this->addChild(label, 20);
    }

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
            moded::showSessionSummary();
            PauseLayer::onQuit(sender);
            return;
        }
        createQuickPopup("Exit", "Exit the level?", "No", "Yes", [this, sender](FLAlertLayer*, bool yes) {
            if (yes) {
                moded::showSessionSummary();
                PauseLayer::onQuit(sender);
            }
        });
    }
};

// ---------------------------------------------------------------------
// Click tracking (CPS / Clicks labels), bot recording and No Death Effect
// ---------------------------------------------------------------------
class $modify(ModedPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton button) {
        auto pl = PlayLayer::get();
        if (pl) {
            bool first = (this == pl->m_player1);
            bool second = (this == pl->m_player2);
            if (button == PlayerButton::Jump && first) {
                moded::recordClick();
            }
            if (button == PlayerButton::Jump && (first || second)) moded::pendingMark(second) = 1;
            if (moded::botRecording() && (first || second)) {
                moded::botRecord(true, second, static_cast<int>(button));
            }
        }
        if (pl && button == PlayerButton::Jump && moded::on("jump-hack") && (this == pl->m_player1 || this == pl->m_player2)) {
            m_isOnGround = true;
        }
        return PlayerObject::pushButton(button);
    }

    void playSpawnEffect() {
        if (PlayLayer::get() && moded::on("no-spawn-effect")) return;
        PlayerObject::playSpawnEffect();
    }

    bool releaseButton(PlayerButton button) {
        if (auto pl = PlayLayer::get(); pl && button == PlayerButton::Jump && (this == pl->m_player1 || this == pl->m_player2)) {
            moded::pendingMark(this == pl->m_player2) = 2;
        }
        if (moded::botRecording()) {
            auto pl = PlayLayer::get();
            if (pl && (this == pl->m_player1 || this == pl->m_player2)) {
                moded::botRecord(false, this == pl->m_player2, static_cast<int>(button));
            }
        }
        return PlayerObject::releaseButton(button);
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
        ccColor3B flashColor = ccc3(255, 30, 30);
        float bestBefore = 0.f;  // best percent of the session before this attempt started

        // Decorate: Screen Dimmer, Level Tint and Cinematic Bars (created when first needed)
        CCLayerColor* dimLayer = nullptr;
        CCLayerColor* tintLayer = nullptr;
        CCLayerColor* barTop = nullptr;
        CCLayerColor* barBottom = nullptr;
        float barsApplied = -1.f;

        // Shadow Mode / Layout Mode
        bool visualsActive = false;
        bool shadowActive = false;
        bool hidMiddleground = false;
        std::vector<std::pair<Ref<CCSprite>, ccColor3B>> iconColors;  // icon colors from before Shadow Mode

        // Show Trajectory (the player's speed is measured, so speed portals work)
        CCDrawNode* trajNode = nullptr;
        float trajLastX = 0.f;
        float trajLastY = 0.f;
        float trajVx = 5.193f;  // units per 1/60 s
        float trajVy = 0.f;

        // respawn time / safe mode for completions
        bool respawnQueued = false;
        bool autoKilling = false;
        bool forcedTest = false;
        bool originalTest = false;

        // 0% Practice Complete (checked for every attempt) / Auto Checkpoints
        bool checkpointPlaced = false;     // a checkpoint was placed during this attempt
        float attemptStartPercent = 0.f;   // where this attempt started (0 = the beginning of the level)
        bool forcedNormal = false;         // this run was switched from practice to normal mode
        float checkpointTimer = 0.f;

        // Decorate: what Moded keeps hidden or changed (so it can be given back)
        moded::HiddenNode hideAttempt;
        moded::HiddenNode hidePercent;
        moded::HiddenNode hideGround1;
        moded::HiddenNode hideGround2;
        moded::HiddenNode hideBackground;
        moded::HiddenNode hideMiddleground;
        bool iconHidden1 = false;
        bool iconHidden2 = false;
        bool iconFaded = false;
        bool practiceButtonsHidden = false;

        CCDrawNode* hitboxNode = nullptr;
        std::deque<CCRect> trail;
        // Hit Border: the path of each player and where jump was pressed / released
        std::deque<std::pair<CCPoint, int>> path[2];

        // Auto Clicker
        bool autoHeld = false;
        float autoTimer = 0.f;
        // StartPos Switcher
        std::vector<StartPosObject*> startPositions;
        int startPosIndex = -1;
        CCMenu* startPosMenu = nullptr;
        CCLabelBMFont* startPosText = nullptr;
        // Frame Stepper
        CCMenu* stepMenu = nullptr;
        // trails, ground, HUD
        bool waveHidden = false;
        bool waveRainbow = false;
        bool trailHidden = false;
        bool glowHidden = false;
        ccColor3B waveColor1 = ccc3(255, 255, 255);
        ccColor3B waveColor2 = ccc3(255, 255, 255);
        moded::HiddenNode hideProgress;
        int pauseOpacity = -1;
        float lastDeath = -1.f;

        Fields() {
            for (auto& font : fontApplied) font = -1;
        }
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        moded::attemptTainted() = false;
        moded::stepQueued() = false;
        moded::stepArmed() = false;
        if (moded::on("practice-music")) m_practiceMusicSync = true;
        this->setupModedStartPos();
        moded::session() = moded::SessionStats{};
        moded::totalClicks() = 0;
        moded::attemptClicks() = 0;
        moded::maxCps() = 0;
        moded::clicks().clear();

        // a new level starts with an empty macro. Replay always needs the saved one, so it is loaded on its own;
        // Auto Load Macro also loads it when you are not replaying
        moded::botMacro().clear();
        moded::botFrame() = 0;
        moded::botIndex() = 0;
        if (moded::botReplaying() || moded::on("bot-autoload")) {
            std::string message;
            bool loaded = moded::botLoad(message);
            if (moded::botReplaying()) {
                if (loaded) {
                    Notification::create("Bot: replaying - " + message, NotificationIcon::Success, 3.f)->show();
                } else {
                    Notification::create("Bot: no saved macro for this level, record one first", NotificationIcon::Warning, 3.f)->show();
                }
            } else if (loaded) {
                Notification::create("Bot: " + message, NotificationIcon::Success, 2.f)->show();
            }
        } else if (moded::botRecording()) {
            Notification::create("Bot: recording - play the level, a death starts a new recording", NotificationIcon::Success, 3.f)->show();
        }

        if (moded::on("auto-practice") && !m_isPracticeMode) {
            this->togglePracticeMode(true);
        }

        // Level Name Banner: the level's name fades in and out at the top of the screen
        if (moded::on("intro-banner") && !moded::on("shadow-mode") && m_uiLayer && m_level) {
            std::string name = std::string(m_level->m_levelName);
            if (!name.empty()) {
                auto win = CCDirector::get()->getWinSize();
                auto banner = CCLabelBMFont::create(name.c_str(), "goldFont.fnt");
                banner->setScale(0.9f);
                banner->limitLabelWidth(win.width * 0.8f, 0.9f, 0.2f);
                banner->setPosition({win.width / 2.f, win.height * 0.78f});
                banner->setOpacity(0);
                banner->runAction(CCSequence::create(
                    CCFadeIn::create(0.4f),
                    CCDelayTime::create(1.6f),
                    CCFadeOut::create(0.6f),
                    CCRemoveSelf::create(),
                    nullptr
                ));
                m_uiLayer->addChild(banner, 90);
            }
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

    void addObject(GameObject* object) {
        PlayLayer::addObject(object);
        if (object && object->m_objectID == 31) {
            m_fields->startPositions.push_back(static_cast<StartPosObject*>(object));
        }
    }

    void togglePracticeMode(bool practice) {
        if (moded::on("practice-music")) m_practiceMusicSync = true;
        PlayLayer::togglePracticeMode(practice);
    }

    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        if (moded::on("accurate-percent") && m_percentageLabel) {
            int decimals = std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("percent-decimals")), 0, 3);
            m_percentageLabel->setString(fmt::format("{:.{}f}%", this->getCurrentPercent(), decimals).c_str());
        }
    }

    // --- StartPos Switcher: < > at the bottom of the screen, only in levels that have start positions ---
    void setupModedStartPos() {
        auto f = m_fields.self();
        if (!moded::on("startpos-switcher") || f->startPositions.empty() || !m_uiLayer) return;
        std::sort(f->startPositions.begin(), f->startPositions.end(), [](StartPosObject* a, StartPosObject* b) {
            return a->getPositionX() < b->getPositionX();
        });
        for (size_t i = 0; i < f->startPositions.size(); ++i) {
            if (f->startPositions[i] == m_startPosObject) f->startPosIndex = static_cast<int>(i);
        }
        auto win = CCDirector::get()->getWinSize();
        f->startPosMenu = CCMenu::create();
        f->startPosMenu->setPosition({win.width / 2.f, 22.f});
        auto arrow = [&](char const* text, float x, int dir) {
            auto label = CCLabelBMFont::create(text, "bigFont.fnt");
            label->setOpacity(150);
            auto item = CCMenuItemSpriteExtra::create(label, this, menu_selector(ModedPlayLayer::onModedStartPos));
            item->setTag(dir);
            item->setPosition({x, 0.f});
            f->startPosMenu->addChild(item);
        };
        arrow("<", -50.f, -1);
        arrow(">", 50.f, 1);
        f->startPosText = CCLabelBMFont::create("", "bigFont.fnt");
        f->startPosText->setScale(0.45f);
        f->startPosText->setOpacity(150);
        f->startPosMenu->addChild(f->startPosText);
        this->updateModedStartPosText();
        m_uiLayer->addChild(f->startPosMenu, 110);
    }

    void updateModedStartPosText() {
        auto f = m_fields.self();
        if (f->startPosText) {
            f->startPosText->setString(fmt::format("{}/{}", f->startPosIndex + 1, f->startPositions.size()).c_str());
        }
    }

    void onModedStartPos(CCObject* sender) {
        auto f = m_fields.self();
        int count = static_cast<int>(f->startPositions.size());
        if (count == 0 || m_hasCompletedLevel) return;
        // -1 is the beginning of the level
        int next = f->startPosIndex + static_cast<CCNode*>(sender)->getTag();
        if (next < -1) next = count - 1;
        if (next >= count) next = -1;
        f->startPosIndex = next;
        m_startPosObject = next < 0 ? nullptr : f->startPositions[next];
        for (int i = m_checkpointArray ? static_cast<int>(m_checkpointArray->count()) : 0; i > 0; --i) this->removeCheckpoint(false);
        m_isTestMode = true;  // runs after switching are never saved
        this->resetLevel();
        m_isTestMode = true;
        this->startMusic();
        this->updateModedStartPosText();
    }

    void onModedStep(CCObject*) { moded::stepQueued() = true; }

    void updateModedHacks(float dt) {
        auto f = m_fields.self();
        if (moded::cheating()) moded::attemptTainted() = true;

        bool autoOn = moded::on("auto-click") && m_player1 && !m_player1->m_isDead && !m_hasCompletedLevel;
        if (autoOn) {
            float cps = static_cast<float>(std::clamp<int64_t>(Mod::get()->getSettingValue<int64_t>("auto-click-cps"), 1, 20));
            f->autoTimer += dt;
            if (f->autoTimer >= 0.5f / cps) {
                f->autoTimer = 0.f;
                f->autoHeld = !f->autoHeld;
                this->handleButton(f->autoHeld, 1, true);
            }
        } else if (f->autoHeld) {
            f->autoHeld = false;
            this->handleButton(false, 1, true);
        }

        bool step = moded::on("frame-step");
        if (step && !f->stepMenu && m_uiLayer) {
            auto win = CCDirector::get()->getWinSize();
            f->stepMenu = CCMenu::create();
            f->stepMenu->setPosition({win.width - 45.f, 45.f});
            auto label = CCLabelBMFont::create("Step", "bigFont.fnt");
            label->setScale(0.7f);
            f->stepMenu->addChild(CCMenuItemSpriteExtra::create(label, this, menu_selector(ModedPlayLayer::onModedStep)));
            m_uiLayer->addChild(f->stepMenu, 110);
        }
        if (f->stepMenu) f->stepMenu->setVisible(step);
        moded::stepArmed() = step && f->stepMenu;
    }

    // trails, ground, glow and HUD parts (all visual)
    void updateModedExtras() {
        auto f = m_fields.self();
        moded::hideParticles() = moded::on("no-particles");

        bool hideWave = moded::on("hide-wave-trail");
        bool rainbowWave = moded::on("rainbow-wave");
        bool hideTrail = moded::on("hide-icon-trail");
        if (m_player1 && m_player1->m_waveTrail && m_player2 && m_player2->m_waveTrail) {
            auto w1 = m_player1->m_waveTrail;
            auto w2 = m_player2->m_waveTrail;
            if (hideWave) { w1->setVisible(false); w2->setVisible(false); f->waveHidden = true; }
            else if (f->waveHidden) { w1->setVisible(true); w2->setVisible(true); f->waveHidden = false; }
            if (rainbowWave) {
                if (!f->waveRainbow) { f->waveColor1 = w1->getColor(); f->waveColor2 = w2->getColor(); f->waveRainbow = true; }
                w1->setColor(moded::hsv(moded::rainbowHue()));
                w2->setColor(moded::hsv(moded::rainbowHue(180.f)));
            } else if (f->waveRainbow) {
                w1->setColor(f->waveColor1);
                w2->setColor(f->waveColor2);
                f->waveRainbow = false;
            }
        }
        if (hideTrail || f->trailHidden) {
            for (auto player : {m_player1, m_player2}) {
                if (!player) continue;
                if (player->m_regularTrail) player->m_regularTrail->setVisible(!hideTrail);
                if (player->m_shipStreak) player->m_shipStreak->setVisible(!hideTrail);
            }
            f->trailHidden = hideTrail;
        }

        if (moded::on("rainbow-ground") && !moded::on("shadow-mode") && !moded::on("layout-mode")) {
            auto color = moded::hsv(moded::rainbowHue(60.f), 0.8f, 0.9f);
            moded::tintTree(m_groundLayer, &color, 4);
            moded::tintTree(m_groundLayer2, &color, 4);
        }

        bool noGlow = moded::on("no-glow");
        if ((noGlow || f->glowHidden) && m_objects) {
            float px = m_player1 ? m_player1->getPositionX() : 0.f;
            float range = CCDirector::get()->getWinSize().width * 2.f;
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || !obj->m_glowSprite) continue;
                if (noGlow && std::abs(obj->getPositionX() - px) > range) continue;
                obj->m_glowSprite->setVisible(!noGlow);
            }
            f->glowHidden = noGlow;
        }

        moded::hideNode(m_progressBar, moded::on("hide-progress-bar"), f->hideProgress);

        // the pause button stays tappable, it is only invisible
        if (m_uiLayer && m_uiLayer->m_pauseBtn) {
            if (auto sprite = typeinfo_cast<CCSprite*>(m_uiLayer->m_pauseBtn->getNormalImage())) {
                if (moded::on("hide-pause-button")) {
                    if (f->pauseOpacity < 0) f->pauseOpacity = sprite->getOpacity();
                    sprite->setOpacity(0);
                } else if (f->pauseOpacity >= 0) {
                    sprite->setOpacity(static_cast<GLubyte>(f->pauseOpacity));
                    f->pauseOpacity = -1;
                }
            }
        }

        if (moded::on("hide-checkpoints") && m_checkpointArray) {
            for (auto checkpoint : CCArrayExt<CheckpointObject*>(m_checkpointArray)) {
                if (checkpoint && checkpoint->m_physicalCheckpointObject) checkpoint->m_physicalCheckpointObject->setVisible(false);
            }
        }
    }

    // Break Reminder: time since the last reminder, across levels
    void updateModedBreak() {
        static auto last = moded::Clock::now();
        auto now = moded::Clock::now();
        if (!moded::on("break-reminder")) { last = now; return; }
        auto minutes = Mod::get()->getSettingValue<int64_t>("break-minutes");
        if (now - last >= std::chrono::minutes(minutes)) {
            last = now;
            Notification::create(fmt::format("{} minutes played - take a short break!", minutes), NotificationIcon::Info, 4.f)->show();
        }
    }

    void resetLevel() {
        auto f = m_fields.self();

        // 0% Practice Complete made the last run a normal one: practice mode comes back for the next run
        if (f->forcedNormal) {
            m_isPracticeMode = true;
            f->forcedNormal = false;
        }

        PlayLayer::resetLevel();
        f->attemptCount++;

        // 0% Practice Complete: every attempt is judged from where it started
        f->checkpointPlaced = false;
        f->attemptStartPercent = this->getCurrentPercent();
        f->checkpointTimer = 0.f;
        f->bestBefore = f->best;
        if (moded::on("attempt-milestones") && f->attemptCount > 1 && f->attemptCount % 25 == 0) {
            Notification::create(fmt::format("Attempt {}!", f->attemptCount), NotificationIcon::Success, 2.f)->show();
        }
        f->path[0].clear();
        f->path[1].clear();
        moded::pendingMark(false) = 0;
        moded::pendingMark(true) = 0;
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
        moded::attemptTainted() = moded::cheating();
        f->autoHeld = false;
        f->autoTimer = 0.f;
        moded::botRestart();
        if (moded::botReplaying()) moded::botInject(this);  // the clicks recorded for the very first frame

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
            this->onModedRealDeath();
        }

        // Instant Restart / Custom Respawn Time: replace the game's restart delay with our own
        bool instant = moded::on("instant-restart");
        if ((instant || moded::on("respawn-custom")) && !f->respawnQueued && player && player->m_isDead && (object != m_anticheatSpike || f->autoKilling)) {
            float delay = instant ? 0.f : std::clamp(static_cast<float>(Mod::get()->getSettingValue<double>("respawn-time")), 0.f, 2.f);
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

    // Hacks Off On Level Exit: switched off after the game has finished with the level,
    // so Safe Mode still protects the level that is being left
    void onQuit() {
        PlayLayer::onQuit();
        moded::attemptTainted() = false;
        if (moded::on("hacks-off-exit")) moded::disableHacks();
    }

    // a real death (not one blocked by Noclip): Death Flash and the Death Percent Popup
    void onModedRealDeath() {
        auto f = m_fields.self();
        f->lastDeath = this->getCurrentPercent();
        if (moded::on("death-flash")) {
            f->flashColor = ccc3(255, 255, 255);
            f->flashAlpha = 0.6f;
        }
        if (moded::on("death-popup") && m_uiLayer) {
            float percent = this->getCurrentPercent();
            int decimals = std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("percent-decimals")), 0, 3);
            bool newBest = percent > f->bestBefore + 0.0001f;
            std::string text = newBest ? fmt::format("New best! {:.{}f}%", percent, decimals)
                                       : fmt::format("Died at {:.{}f}%", percent, decimals);
            auto win = CCDirector::get()->getWinSize();
            auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            label->setScale(0.6f);
            label->setColor(newBest ? ccc3(255, 225, 90) : ccc3(255, 255, 255));
            label->setPosition({win.width / 2.f, win.height * 0.86f});
            label->runAction(CCSequence::create(CCDelayTime::create(0.7f), CCFadeOut::create(0.4f), CCRemoveSelf::create(), nullptr));
            m_uiLayer->addChild(label, 90);
        }
    }

    // A checkpoint (placed by you or by Auto Checkpoints) means this attempt is a real practice run
    void markCheckpoint() {
        m_fields->checkpointPlaced = true;
        PlayLayer::markCheckpoint();
    }

    // Safe Mode: a level completed with hacks on is not saved or submitted.
    // 0% Practice Complete: a practice run that started at 0% and never placed a checkpoint counts as a normal completion.
    void levelComplete() {
        auto f = m_fields.self();

        // Showcase bot: after the end there is no pause menu to tap Save Macro, so a finished recording is saved here
        if (moded::botRecording() && !moded::botMacro().empty()) {
            std::string message;
            bool saved = moded::botSave(message);
            Notification::create("Bot: " + message, saved ? NotificationIcon::Success : NotificationIcon::Error, 3.f)->show();
        }

        if (moded::blockSaving()) {
            if (!f->forcedTest) {
                f->originalTest = m_isTestMode;
                f->forcedTest = true;
            }
            m_isTestMode = true;
            log::info("Moded Safe Mode: completion not saved");
            Notification::create("Moded Safe Mode: completion not saved", NotificationIcon::Warning, 3.f)->show();
        } else if (moded::on("practice-zero-complete") && m_isPracticeMode && !m_isTestMode
                   && !f->checkpointPlaced && f->attemptStartPercent < 0.5f) {
            m_isPracticeMode = false;
            f->forcedNormal = true;
            log::info("Moded: 0% Practice Complete counted as a normal completion");
            Notification::create("0% Practice Complete: counted as a normal completion", NotificationIcon::Success, 3.f)->show();
        }
        PlayLayer::levelComplete();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        this->updateModedStats(dt);
        this->updateModedAccurate();  // before Noclip, so its hits are counted this frame
        this->updateModedNoclip();
        this->updateModedFlash();
        this->updateModedHitboxes();
        this->updateModedTrajectory(dt);
        this->updateModedRainbow();
        this->updateModedCheckpoints(dt);
        this->updateModedDecorate();
        this->updateModedExtras();
        this->updateModedVisuals();  // after rainbow / decorate, so Shadow and Layout Mode are not painted over
        this->updateModedScreenFx();
        this->updateModedLabels();
        this->updateModedSession();
        this->updateModedHacks(dt);
        this->updateModedBreak();

        // Showcase bot: this frame is over. Count it, then press / release what was recorded for the next one
        ++moded::botFrame();
        if (moded::botReplaying()) moded::botInject(this);
    }

    // numbers for the Session Summary (shown when quitting from the pause menu)
    void updateModedSession() {
        auto f = m_fields.self();
        auto& stats = moded::session();
        stats.attempts = f->attemptCount;
        stats.deaths = f->totalDeaths;
        stats.best = f->best;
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
                if (moded::on("noclip-flash")) {
                    f->flashColor = ccc3(255, 30, 30);
                    f->flashAlpha = 0.5f;
                }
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
        f->flash->setColor(f->flashColor);
        f->flash->setOpacity(static_cast<GLubyte>(std::clamp(f->flashAlpha, 0.f, 1.f) * 255.f));
        f->flashAlpha -= 0.04f;
    }

    // --- Accurate Hitbox: the rest of a spike / saw picture kills too ---
    // shortcut: checked once per rendered frame, not per physics step; move to the collision hook if grazes get missed
    void updateModedAccurate() {
        if (!moded::on("accurate-hitbox") || m_hasCompletedLevel || !m_objects) return;
        for (auto player : {m_player1, m_player2}) {
            if (!player || player->m_isDead) continue;
            if (player == m_player2 && !m_gameState.m_isDualMode) continue;
            auto r = player->getObjectRect();
            moded::Box box{r.getMinX(), r.getMinY(), r.getMaxX(), r.getMaxY()};
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || obj->m_objectType != GameObjectType::Hazard) continue;
                // cheap distance test first: most objects are nowhere near the player
                float reach = 60.f * std::max(std::abs(obj->getScaleX()), std::abs(obj->getScaleY())) + 30.f;
                if (std::abs(obj->getPositionX() - player->getPositionX()) > reach) continue;
                if (!moded::hasAccurateShape(obj) || !moded::accurateHit(obj, box)) continue;
                static bool logged = false;
                if (!logged) {
                    logged = true;
                    log::info("Moded: Accurate Hitbox hit object {}", obj->m_objectID);
                }
                this->destroyPlayer(player, obj);
                break;
            }
        }
    }

    // Custom Level Complete: the "Level Complete!" that pops up before the end screen
    void showCompleteText() {
        PlayLayer::showCompleteText();
        auto title = moded::completeText("complete-title");
        moded::styleCompleteScreen(this, title, "", 0);
        moded::styleCompleteScreen(m_uiLayer, title, "", 0);
    }

    // the real outline of an object's hitbox: circle (saws), triangle (slopes), rotated box or plain box
    static std::vector<CCPoint> modedShape(GameObject* obj) {
        std::vector<CCPoint> points;
        if (obj->m_objectRadius > 0.f) {
            float radius = obj->m_objectRadius * std::max(std::abs(obj->m_scaleX), std::abs(obj->m_scaleY));
            CCPoint center = obj->getPosition();
            for (int i = 0; i < 20; ++i) {
                float angle = i * 6.2831853f / 20.f;
                points.push_back(center + ccp(std::cos(angle), std::sin(angle)) * radius);
            }
            return points;
        }
        auto r = obj->getObjectRect();
        if (obj->m_objectType == GameObjectType::Slope) {
            points = {{r.getMinX(), r.getMinY()}, {r.getMinX(), r.getMaxY()}, {r.getMaxX(), r.getMinY()}};
            CCPoint topRight = {r.getMaxX(), r.getMaxY()};
            switch (obj->m_slopeDirection) {
                case 0: case 7: points[1] = topRight; break;
                case 1: case 5: points[0] = topRight; break;
                case 3: case 6: points[2] = topRight; break;
                default: break;
            }
            return points;
        }
        if (std::abs(std::remainder(obj->getRotation(), 90.f)) > 0.5f) {
            if (auto box = obj->getOrientedBox()) {
                for (auto const& corner : box->m_corners) points.push_back(corner);
                return points;
            }
        }
        points = {{r.getMinX(), r.getMinY()}, {r.getMaxX(), r.getMinY()}, {r.getMaxX(), r.getMaxY()}, {r.getMinX(), r.getMaxY()}};
        return points;
    }

    // grows a hitbox by half of the player's box (convex hull of every point moved to the 4 corners).
    // After that the player can be treated as one point: touching the border = touching the object
    static std::vector<CCPoint> modedGrow(std::vector<CCPoint> const& shape, float hw, float hh) {
        std::vector<CCPoint> all;
        for (auto const& p : shape) {
            for (float dx : {-hw, hw}) {
                for (float dy : {-hh, hh}) all.push_back({p.x + dx, p.y + dy});
            }
        }
        std::sort(all.begin(), all.end(), [](CCPoint const& a, CCPoint const& b) {
            return a.x < b.x || (a.x == b.x && a.y < b.y);
        });
        auto cross = [](CCPoint const& o, CCPoint const& a, CCPoint const& b) {
            return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
        };
        std::vector<CCPoint> hull;
        for (int pass = 0; pass < 2; ++pass) {  // lower side, then upper side
            size_t start = hull.size();
            for (auto const& p : all) {
                while (hull.size() >= start + 2 && cross(hull[hull.size() - 2], hull.back(), p) <= 0.f) hull.pop_back();
                hull.push_back(p);
            }
            hull.pop_back();
            std::reverse(all.begin(), all.end());
        }
        return hull;
    }

    static float modedDistance(CCPoint const& p, CCPoint const& a, CCPoint const& b) {
        float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
        float t = length > 0.f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.f, 1.f) : 0.f;
        return ccpDistance(p, ccp(a.x + dx * t, a.y + dy * t));
    }

    // Hit Border style: touching shapes of one kind share one outer border, the player is only a thin line
    void drawModedHitBorder(CCDrawNode* node, float widthMul, ccColor4F playerColor, ccColor4F hazardColor, ccColor4F solidColor) {
        auto f = m_fields.self();
        std::vector<std::vector<CCPoint>> solids, others, hazards;
        float px = m_player1 ? m_player1->getPositionX() : 0.f;
        float range = CCDirector::get()->getWinSize().width * 1.2f;
        if (m_objects) {
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || obj->m_isGroupDisabled || std::abs(obj->getPositionX() - px) > range) continue;
                switch (obj->m_objectType) {
                    case GameObjectType::Hazard:
                    case GameObjectType::AnimatedHazard:
                        if (obj->m_isNoTouch) break;
                        if (obj->m_objectType == GameObjectType::Hazard && moded::on("accurate-hitbox") && moded::hasAccurateShape(obj)) {
                            hazards.push_back(moded::accurateOutline(obj));
                        } else {
                            hazards.push_back(modedShape(obj));
                        }
                        break;
                    case GameObjectType::Solid:
                    case GameObjectType::Slope:
                    case GameObjectType::Breakable:
                        if (!obj->m_isNoTouch) solids.push_back(modedShape(obj));
                        break;
                    case GameObjectType::Decoration:
                    case GameObjectType::Collectible:
                    case GameObjectType::CollisionObject:
                    case GameObjectType::Special:
                    case GameObjectType::EnterEffectObject:
                        break;
                    case GameObjectType::Modifier: {  // triggers share this type: only the speed portals are drawn
                        int id = obj->m_objectID;
                        if (id == 200 || id == 201 || id == 202 || id == 203 || id == 1334) others.push_back(modedShape(obj));
                        break;
                    }
                    default:  // portals, pads, orbs, coins
                        others.push_back(modedShape(obj));
                        break;
                }
            }
        }

        float hw = 15.f, hh = 15.f;  // half of the player's box; smaller for mini and wave
        if (m_player1) {
            auto r = m_player1->getObjectRect();
            hw = r.size.width / 2.f;
            hh = r.size.height / 2.f;
        }
        for (auto group : {&solids, &others, &hazards}) {
            for (auto& shape : *group) shape = modedGrow(shape, hw, hh);
        }

        // borders of a whole group first, then its fills on top: inner lines get covered, the outer edge stays
        auto drawGroup = [node, widthMul](std::vector<std::vector<CCPoint>>& shapes, ccColor4F color) {
            ccColor4F edge = ccc4f(color.r, color.g, color.b, 1.f);
            ccColor4F inside = ccc4f(color.r * 0.55f, color.g * 0.55f, color.b * 0.55f, 0.88f);
            for (auto const& p : shapes) {
                for (size_t i = 0; i < p.size(); ++i) node->drawSegment(p[i], p[(i + 1) % p.size()], 1.5f * widthMul, edge);
            }
            for (auto& p : shapes) {
                node->drawPolygon(p.data(), static_cast<unsigned int>(p.size()), inside, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
            }
        };
        drawGroup(solids, solidColor);
        drawGroup(others, ccc4f(0.1f, 1.f, 0.1f, 1.f));
        drawGroup(hazards, hazardColor);

        // white edge where the player almost touches a hazard; after a death also the block that was hit
        if (m_player1) {
            auto r = m_player1->getObjectRect();
            CCPoint center = {r.getMidX(), r.getMidY()};
            auto highlight = [&](std::vector<std::vector<CCPoint>> const& shapes) {
                for (auto const& p : shapes) {
                    for (size_t i = 0; i < p.size(); ++i) {
                        auto const& a = p[i];
                        auto const& b = p[(i + 1) % p.size()];
                        if (modedDistance(center, a, b) < 6.f) node->drawSegment(a, b, 1.f * widthMul, ccc4f(1.f, 1.f, 1.f, 0.95f));
                    }
                }
            };
            highlight(hazards);
            if (m_player1->m_isDead) highlight(solids);
        }

        for (int i = 0; i < 2; ++i) {
            auto player = i == 0 ? m_player1 : m_player2;
            auto& path = f->path[i];
            if (!player || (i == 1 && !player->isVisible())) {
                path.clear();
                continue;
            }
            int& mark = moded::pendingMark(i == 1);
            if (!player->m_isDead) {  // the line stays where you died
                auto box = player->getObjectRect();
                path.push_back({ccp(box.getMidX(), box.getMidY()), mark});
                mark = 0;
                while (path.size() > 300) path.pop_front();
            }
            for (size_t j = 1; j < path.size(); ++j) {
                // no line across a teleport
                if (ccpDistance(path[j - 1].first, path[j].first) < 150.f) {
                    node->drawSegment(path[j - 1].first, path[j].first, 0.6f * widthMul, playerColor);
                }
            }
            if (!path.empty()) node->drawDot(path.back().first, 1.3f * widthMul, ccc4f(1.f, 1.f, 1.f, 1.f));  // where you are now
            for (auto const& [pos, kind] : path) {
                if (kind == 1) node->drawDot(pos, 3.f, playerColor);  // pressed: filled dot
                if (kind != 2) continue;  // released: hollow dot
                for (int k = 0; k < 12; ++k) {
                    float a1 = k * 6.2831853f / 12.f, a2 = (k + 1) * 6.2831853f / 12.f;
                    node->drawSegment(pos + ccp(std::cos(a1), std::sin(a1)) * 3.f, pos + ccp(std::cos(a2), std::sin(a2)) * 3.f, 0.5f, playerColor);
                }
            }
        }
    }

    // --- Show Hitboxes / Hitbox Trail: drawn by Moded itself (not by the game's debug draw) ---
    void updateModedHitboxes() {
        auto f = m_fields.self();
        bool dead = m_player1 && m_player1->m_isDead;
        bool clean = moded::botReplaying() && moded::on("bot-clean");
        bool border = moded::on("hitbox-border");
        bool boxes = !clean && (moded::on("hitboxes") || border || (moded::on("hitboxes-on-death") && dead));
        bool hitBorder = !clean && moded::on("hit-border");
        bool trail = !clean && !hitBorder && moded::on("hitbox-trail");
        boxes = boxes || hitBorder;
        if (!hitBorder) {
            f->path[0].clear();
            f->path[1].clear();
        }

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
        if (border) {  // Hitbox Border: thick outlines, nothing inside
            widthMul = std::min(widthMul * 2.2f, 4.f);
            fill = false;
        }
        size_t trailMax = static_cast<size_t>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("hitbox-trail-length"), 10, 120));
        ccColor4F playerColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-player-color")));
        ccColor4F hazardColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-hazard-color")));
        ccColor4F solidColor = moded::hitboxColor(static_cast<int>(mod->getSettingValue<int64_t>("hitbox-solid-color")));

        if (moded::on("rainbow-hitboxes")) {
            playerColor = moded::toColor4F(moded::hsv(moded::rainbowHue(0.f)));
            hazardColor = moded::toColor4F(moded::hsv(moded::rainbowHue(120.f)));
            solidColor = moded::toColor4F(moded::hsv(moded::rainbowHue(240.f)));
        }

        if (hitBorder) {
            this->drawModedHitBorder(node, widthMul, playerColor, hazardColor, solidColor);
            return;
        }

        // Fill opacity is a setting, because a faint fill is hard to see on a bright level
        float fillOpacity = static_cast<float>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("hitbox-fill-opacity"), 10, 100)) / 100.f;
        bool collisionZones = moded::on("hitbox-collision");

        // inside of a box: no border at all, so the whole rectangle is filled
        auto fillRect = [node, fill](CCRect const& r, ccColor4F color, float alpha) {
            if (!fill) return;
            CCPoint pts[4] = {
                ccp(r.getMinX(), r.getMinY()), ccp(r.getMaxX(), r.getMinY()),
                ccp(r.getMaxX(), r.getMaxY()), ccp(r.getMinX(), r.getMaxY()),
            };
            node->drawPolygon(pts, 4, ccc4f(color.r, color.g, color.b, std::clamp(alpha, 0.f, 1.f)), 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
        };

        // outline of a box: nothing inside
        auto lineRect = [node, widthMul](CCRect const& r, ccColor4F border, float width) {
            CCPoint pts[4] = {
                ccp(r.getMinX(), r.getMinY()), ccp(r.getMaxX(), r.getMinY()),
                ccp(r.getMaxX(), r.getMaxY()), ccp(r.getMinX(), r.getMaxY()),
            };
            node->drawPolygon(pts, 4, ccc4f(0.f, 0.f, 0.f, 0.f), width * widthMul, border);
        };

        // a solid colored box (used for the touch zones)
        auto solidZone = [node](CCRect const& z, ccColor4F color) {
            CCPoint pts[4] = {
                ccp(z.getMinX(), z.getMinY()), ccp(z.getMaxX(), z.getMinY()),
                ccp(z.getMaxX(), z.getMaxY()), ccp(z.getMinX(), z.getMaxY()),
            };
            node->drawPolygon(pts, 4, color, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
        };

        // the part of two boxes that lies inside both of them
        auto overlap = [](CCRect const& a, CCRect const& b, CCRect& out) {
            float x1 = std::max(a.getMinX(), b.getMinX());
            float y1 = std::max(a.getMinY(), b.getMinY());
            float x2 = std::min(a.getMaxX(), b.getMaxX());
            float y2 = std::min(a.getMaxY(), b.getMaxY());
            if (x2 - x1 < 0.5f || y2 - y1 < 0.5f) return false;
            out = CCRect(x1, y1, x2 - x1, y2 - y1);
            return true;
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
                    ccColor4F color = ccc4f(0.2f, 0.9f, 1.f, 1.f);
                    fillRect(r, color, fillOpacity * (0.1f + 0.4f * t));
                    lineRect(r, ccc4f(0.2f, 0.9f, 1.f, 0.25f + 0.7f * t), 1.2f);
                    ++index;
                }
            } else {
                f->trail.clear();
            }
        }

        if (!boxes) return;

        // objects near the player: hazards and solid blocks
        std::vector<CCRect> hazardRects;
        std::vector<CCRect> solidRects;
        std::vector<GameObject*> shaped;  // Accurate Hitbox: drawn with their real shape
        bool accurate = moded::on("accurate-hitbox");
        float px = m_player1 ? m_player1->getPositionX() : 0.f;
        float range = CCDirector::get()->getWinSize().width * 1.2f;
        if (m_objects) {
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || std::abs(obj->getPositionX() - px) > range) continue;

                auto type = obj->m_objectType;
                if (type == GameObjectType::Hazard) {
                    if (accurate && moded::hasAccurateShape(obj)) shaped.push_back(obj);
                    else hazardRects.push_back(obj->getObjectRect());
                }
                else if (type == GameObjectType::Solid) solidRects.push_back(obj->getObjectRect());
            }
        }

        // 1) every inside first, so no outline is ever covered by a neighbour
        for (auto const& r : solidRects) fillRect(r, solidColor, fillOpacity * 0.75f);
        for (auto const& r : hazardRects) fillRect(r, hazardColor, fillOpacity);
        ccColor4F none = ccc4f(0.f, 0.f, 0.f, 0.f);
        for (auto obj : shaped) {
            if (!fill) break;
            auto points = moded::accurateOutline(obj);
            node->drawPolygon(points.data(), static_cast<unsigned int>(points.size()),
                              ccc4f(hazardColor.r, hazardColor.g, hazardColor.b, fillOpacity), 0.f, none);
        }

        // 2) then the outlines, with a dark edge underneath
        for (auto const& r : solidRects) {
            lineRect(r, shadow, 2.4f);
            lineRect(r, solidColor, 1.1f);
        }
        for (auto const& r : hazardRects) {
            lineRect(r, shadow, 2.6f);
            lineRect(r, hazardColor, 1.2f);
        }
        for (auto obj : shaped) {
            auto points = moded::accurateOutline(obj);
            auto count = static_cast<unsigned int>(points.size());
            node->drawPolygon(points.data(), count, none, 2.6f * widthMul, shadow);
            node->drawPolygon(points.data(), count, none, 1.2f * widthMul, hazardColor);
        }

        // 3) the players on top, and the zone where a player touches a hazard (red) or a block (orange),
        //    filled solid so it is easy to see why you died
        for (auto player : {m_player1, m_player2}) {
            if (!player || !player->isVisible()) continue;
            auto r = player->getObjectRect();

            fillRect(r, playerColor, std::min(1.f, fillOpacity * 1.4f));
            lineRect(r, shadow, 3.6f);
            lineRect(r, playerColor, 1.8f);

            if (!collisionZones) continue;
            moded::Box box{r.getMinX(), r.getMinY(), r.getMaxX(), r.getMaxY()};
            for (auto obj : shaped) {
                if (moded::accurateHit(obj, box)) solidZone(r, ccc4f(1.f, 0.1f, 0.1f, 0.9f));
            }
            CCRect zone;
            for (auto const& h : hazardRects) {
                if (overlap(r, h, zone)) solidZone(zone, ccc4f(1.f, 0.1f, 0.1f, 0.9f));
            }
            for (auto const& b : solidRects) {
                if (overlap(r, b, zone)) solidZone(zone, ccc4f(1.f, 0.55f, 0.1f, 0.9f));
            }
        }
    }

    // --- Show Trajectory: where the cube goes if you jump now (and where it falls if you do not) ---
    // Approximate: cube only, constants of a normal-size cube, flat ground under the start point.
    void updateModedTrajectory(float dt) {
        auto f = m_fields.self();
        auto player = m_player1;

        // measure the real speed of the player in units per 1/60 s
        if (player && dt > 0.f) {
            float px = player->getPositionX();
            float py = player->getPositionY();
            float dx = (px - f->trajLastX) / (dt * 60.f);
            float dy = (py - f->trajLastY) / (dt * 60.f);
            if (dx > 0.5f && dx < 30.f) f->trajVx = dx;
            f->trajVy = (std::abs(dy) < 40.f) ? dy : 0.f;
            f->trajLastX = px;
            f->trajLastY = py;
        }

        if (!moded::on("trajectory") || !player || player->m_isDead || !m_objectLayer) {
            if (f->trajNode) {
                f->trajNode->clear();
                f->trajNode->setVisible(false);
            }
            return;
        }

        if (!f->trajNode) {
            f->trajNode = CCDrawNode::create();
            m_objectLayer->addChild(f->trajNode, 999);
            log::info("Moded: trajectory layer created");
        }

        auto node = f->trajNode;
        node->clear();
        node->setVisible(true);

        // only the cube is predicted
        if (player->m_isShip || player->m_isBall || player->m_isBird || player->m_isDart || player->m_isRobot || player->m_isSpider) {
            return;
        }

        int frames = std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("trajectory-length")), 20, 180);
        float dir = player->m_isUpsideDown ? -1.f : 1.f;
        float vx = f->trajVx;
        bool grounded = std::abs(f->trajVy) < 0.05f;

        CCRect body = player->getObjectRect();
        float w = body.size.width;
        float h = body.size.height;
        CCPoint start = ccp(body.getMidX(), body.getMidY());

        // hazards and solid blocks in the way
        std::vector<CCRect> hazards;
        std::vector<CCRect> solids;
        float ahead = vx * static_cast<float>(frames) + 120.f;
        if (m_objects) {
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj) continue;
                float x = obj->getPositionX();
                if (x < start.x - 60.f || x > start.x + ahead) continue;
                auto type = obj->m_objectType;
                if (type == GameObjectType::Hazard) hazards.push_back(obj->getObjectRect());
                else if (type == GameObjectType::Solid) solids.push_back(obj->getObjectRect());
            }
        }

        // one dotted path: red dot = hazard, orange dot = block, green dot = landing
        auto trace = [&](float vy, bool landOnStartHeight, ccColor4F color) {
            CCPoint pos = start;
            for (int i = 0; i < frames; ++i) {
                vy -= 0.958199f * dir;
                pos.x += vx;
                pos.y += vy;

                CCRect box(pos.x - w / 2.f, pos.y - h / 2.f, w, h);
                for (auto const& r : hazards) {
                    if (box.intersectsRect(r)) {
                        node->drawDot(pos, 4.f, ccc4f(1.f, 0.15f, 0.15f, 1.f));
                        return;
                    }
                }
                // back at the height it started from: it lands (checked before the blocks under the start)
                if (landOnStartHeight && i > 2 && (pos.y - start.y) * dir <= 0.f) {
                    node->drawDot(pos, 3.f, ccc4f(0.3f, 1.f, 0.45f, 1.f));
                    return;
                }
                for (auto const& r : solids) {
                    if (box.intersectsRect(r)) {
                        node->drawDot(pos, 3.f, ccc4f(1.f, 0.7f, 0.2f, 1.f));
                        return;
                    }
                }
                node->drawDot(pos, 1.4f, color);
            }
        };

        if (grounded) {
            trace(11.180032f * dir, true, ccc4f(0.2f, 0.9f, 1.f, 1.f));  // jump now
        } else if (moded::on("trajectory-fall")) {
            trace(f->trajVy, false, ccc4f(1.f, 1.f, 1.f, 0.6f));         // keep falling
        }
    }

    // --- Shadow Mode (Safe) and Layout Mode (Hacks): both only change how the level looks ---
    // Shadow Mode is the "guess the level" silhouette: icon, blocks, spikes and ground pure black, grey background
    void updateModedVisuals() {
        auto f = m_fields.self();
        bool layout = moded::on("layout-mode");
        bool shadow = moded::on("shadow-mode") && !layout;  // Layout Mode wins when both are on
        bool hideDeco = layout || (shadow && moded::on("shadow-hide-deco"));

        if (f->shadowActive && !shadow) this->endModedShadow();

        if (!layout && !shadow) {
            if (f->visualsActive) {
                f->visualsActive = false;
                // give the decoration back (colors come back when the level restarts)
                if (m_objects) {
                    for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                        if (obj && obj->m_objectType == GameObjectType::Decoration) obj->setVisible(true);
                    }
                }
            }
            return;
        }
        f->visualsActive = true;

        ccColor3B const solidColor = ccc3(255, 255, 255);
        ccColor3B const hazardColor = ccc3(255, 90, 90);
        ccColor3B const otherColor = ccc3(110, 215, 255);
        ccColor3B const backdrop = ccc3(28, 38, 80);

        // hide the decoration around the player (a wide range, for parts where the camera zooms out)
        float px = m_player1 ? m_player1->getPositionX() : 0.f;
        float range = CCDirector::get()->getWinSize().width * 2.f;
        if (m_objects) {
            for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj || std::abs(obj->getPositionX() - px) > range) continue;

                auto type = obj->m_objectType;
                if (type == GameObjectType::Decoration) {
                    if (hideDeco) obj->setVisible(false);
                    continue;
                }

                if (layout) {
                    ccColor3B const* color = (type == GameObjectType::Solid) ? &solidColor
                                           : (type == GameObjectType::Hazard) ? &hazardColor : &otherColor;
                    moded::tintTree(obj, color, 2);
                }
            }
        }

        if (shadow) {
            this->paintModedShadow();
            return;
        }

        // Layout Mode background and ground: everything except the object layer and the UI
        if (auto children = this->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) {
                if (!child || child == m_objectLayer || child == m_uiLayer) continue;
                moded::tintTree(child, &backdrop, 3);
            }
        }
    }

    // keeps the color every sprite of the icon had before Shadow Mode painted it
    void rememberIconColors(CCNode* node, int depth) {
        if (!node || depth < 0) return;
        auto f = m_fields.self();
        if (auto sprite = typeinfo_cast<CCSprite*>(node)) {
            bool known = false;
            for (auto const& saved : f->iconColors) {
                if (saved.first.data() == sprite) {
                    known = true;
                    break;
                }
            }
            if (!known) f->iconColors.emplace_back(Ref<CCSprite>(sprite), sprite->getColor());
        }
        if (auto children = node->getChildren()) {
            for (auto child : CCArrayExt<CCNode*>(children)) this->rememberIconColors(child, depth - 1);
        }
    }

    void paintModedShadow() {
        auto f = m_fields.self();
        f->shadowActive = true;
        ccColor3B const black = ccc3(0, 0, 0);

        // the icon (new sprites can appear when the game mode changes, so this is checked every frame)
        for (auto player : {m_player1, m_player2}) {
            if (!player) continue;
            this->rememberIconColors(player, 5);
            player->setColor(black);
            player->setSecondColor(black);
            moded::tintTree(player, &black, 5);
        }

        // blocks, spikes, orbs, portals and their glow and detail parts all live in the object layer
        moded::tintTree(m_objectLayer, &black, 6);

        // the ground, and the far hills behind it
        moded::tintTree(m_groundLayer, &black, 5);
        moded::tintTree(m_groundLayer2, &black, 5);
        if (m_middleground) {
            if (moded::on("shadow-hide-deco")) {
                m_middleground->setVisible(false);
                f->hidMiddleground = true;
            } else {
                if (f->hidMiddleground) {
                    m_middleground->setVisible(true);
                    f->hidMiddleground = false;
                }
                moded::tintTree(m_middleground, &black, 5);
            }
        }

        // background: grey
        if (m_background) {
            int percent = std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("shadow-bg")), 10, 90);
            auto grey = static_cast<GLubyte>(percent * 255 / 100);
            m_background->setColor(ccc3(grey, grey, grey));
        }
    }

    // Shadow Mode switched off: give the icon its colors back, and the far hills
    void endModedShadow() {
        auto f = m_fields.self();
        f->shadowActive = false;

        for (auto& saved : f->iconColors) saved.first->setColor(saved.second);
        f->iconColors.clear();

        auto gm = GameManager::sharedState();
        auto primary = gm->colorForIdx(gm->getPlayerColor());
        auto second = gm->colorForIdx(gm->getPlayerColor2());
        if (m_player1) {
            m_player1->setColor(primary);
            m_player1->setSecondColor(second);
        }
        if (m_player2) {
            m_player2->setColor(second);
            m_player2->setSecondColor(primary);
        }

        if (f->hidMiddleground && m_middleground) m_middleground->setVisible(true);
        f->hidMiddleground = false;
    }

    // --- Decorate: Screen Dimmer, Level Tint and Cinematic Bars (plain colored layers over the level) ---
    void updateModedScreenFx() {
        auto f = m_fields.self();
        bool dim = moded::on("screen-dimmer");
        bool tint = moded::on("level-tint");
        bool bars = moded::on("cinematic-bars");

        if (!f->dimLayer) {
            if (!dim && !tint && !bars) return;
            if (!m_uiLayer) return;
            auto size = CCDirector::get()->getWinSize();
            // negative z: behind the buttons and labels of the UI layer, above the level
            auto make = [&](ccColor4B color, float height, float y, int z) {
                auto layer = CCLayerColor::create(color, size.width, height);
                layer->setPosition({0.f, y});
                layer->setVisible(false);
                m_uiLayer->addChild(layer, z);
                return layer;
            };
            f->tintLayer = make(ccc4(255, 255, 255, 0), size.height, 0.f, -10);
            f->dimLayer = make(ccc4(0, 0, 0, 0), size.height, 0.f, -9);
            f->barTop = make(ccc4(0, 0, 0, 255), 1.f, size.height - 1.f, -8);
            f->barBottom = make(ccc4(0, 0, 0, 255), 1.f, 0.f, -8);
            log::info("Moded: screen effect layers created");
        }

        auto mod = Mod::get();
        auto win = CCDirector::get()->getWinSize();

        f->dimLayer->setVisible(dim);
        if (dim) {
            int amount = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("dimmer-amount")), 10, 80);
            f->dimLayer->setOpacity(static_cast<GLubyte>(amount * 255 / 100));
        }

        f->tintLayer->setVisible(tint);
        if (tint) {
            int amount = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("tint-amount")), 5, 60);
            int index = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("tint-color")), 0, 7);
            f->tintLayer->setColor(moded::hitboxColor3(index));
            f->tintLayer->setOpacity(static_cast<GLubyte>(amount * 255 / 100));
        }

        f->barTop->setVisible(bars);
        f->barBottom->setVisible(bars);
        if (bars) {
            int percent = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("bars-size")), 4, 20);
            float height = win.height * static_cast<float>(percent) / 100.f;
            if (height != f->barsApplied) {
                f->barsApplied = height;
                f->barTop->setContentSize(CCSize(win.width, height));
                f->barTop->setPosition({0.f, win.height - height});
                f->barBottom->setContentSize(CCSize(win.width, height));
            }
        }
    }

    // --- Rainbow Icon: cycles the icon colors through the whole spectrum ---
    void updateModedRainbow() {
        if (!moded::on("rainbow-icon")) return;

        float hue = moded::rainbowHue();
        auto first = moded::hsv(hue);
        auto second = moded::hsv(hue + 120.f);
        int part = static_cast<int>(Mod::get()->getSettingValue<int64_t>("rainbow-part"));  // 0 both, 1 primary, 2 secondary

        for (auto player : {m_player1, m_player2}) {
            if (!player) continue;
            if (part != 2) player->setColor(first);
            if (part != 1) player->setSecondColor(second);
        }
    }

    // --- Auto Checkpoints (Safe): in practice mode, a checkpoint every few seconds ---
    void updateModedCheckpoints(float dt) {
        auto f = m_fields.self();
        if (!moded::on("auto-checkpoint") || !m_isPracticeMode || !m_player1 || m_player1->m_isDead || m_hasCompletedLevel) {
            f->checkpointTimer = 0.f;
            return;
        }

        float interval = std::clamp(static_cast<float>(Mod::get()->getSettingValue<double>("auto-checkpoint-interval")), 1.f, 10.f);
        f->checkpointTimer += dt;
        if (f->checkpointTimer >= interval) {
            f->checkpointTimer = 0.f;
            this->markCheckpoint();
        }
    }

    // --- Decorate: icon opacity, hidden icons, rainbow background, hidden ground / background / HUD parts.
    // Everything here is visual only; what Moded hides or changes is given back when the option is turned off. ---
    void updateModedDecorate() {
        auto f = m_fields.self();
        auto mod = Mod::get();

        // hidden icons: 0 show all, 1 hide player 1, 2 hide player 2, 3 hide both
        int hideIcons = static_cast<int>(mod->getSettingValue<int64_t>("hide-icons"));
        bool hide1 = hideIcons == 1 || hideIcons == 3;
        bool hide2 = hideIcons == 2 || hideIcons == 3;
        if (m_player1) {
            if (hide1) {
                m_player1->setVisible(false);
                f->iconHidden1 = true;
            } else if (f->iconHidden1) {
                f->iconHidden1 = false;
                if (!m_player1->m_isDead) m_player1->setVisible(true);
            }
        }
        if (m_player2) {
            if (hide2) {
                m_player2->setVisible(false);
                f->iconHidden2 = true;
            } else if (f->iconHidden2) {
                f->iconHidden2 = false;
                m_player2->setVisible(m_gameState.m_isDualMode);
            }
        }

        // icon opacity
        float opacity = std::clamp(static_cast<float>(mod->getSettingValue<double>("icon-opacity")), 10.f, 100.f);
        if (opacity < 99.5f) {
            auto value = static_cast<GLubyte>(opacity * 255.f / 100.f);
            for (auto player : {m_player1, m_player2}) {
                if (player) player->setOpacity(value);
            }
            f->iconFaded = true;
        } else if (f->iconFaded) {
            f->iconFaded = false;
            for (auto player : {m_player1, m_player2}) {
                if (player) player->setOpacity(255);
            }
        }

        // rainbow background (Layout Mode and Shadow Mode have their own colors, so they win)
        if (moded::on("rainbow-bg") && !moded::on("layout-mode") && !moded::on("shadow-mode") && m_background) {
            m_background->setColor(moded::hsv(moded::rainbowHue(), 0.6f, 0.9f));
        }

        // hidden parts of the level and of the screen
        bool hideGround = moded::on("hide-ground");
        bool hideBackground = moded::on("hide-bg");
        moded::hideNode(m_groundLayer, hideGround, f->hideGround1);
        moded::hideNode(m_groundLayer2, hideGround, f->hideGround2);
        moded::hideNode(m_background, hideBackground, f->hideBackground);
        moded::hideNode(m_middleground, hideBackground, f->hideMiddleground);
        moded::hideNode(m_attemptLabel, moded::on("hide-attempt-label"), f->hideAttempt);
        moded::hideNode(m_percentageLabel, moded::on("hide-percent"), f->hidePercent);

        // practice buttons: the game shows them in practice mode only
        if (m_uiLayer && m_uiLayer->m_checkpointMenu) {
            if (moded::on("hide-practice-buttons")) {
                m_uiLayer->m_checkpointMenu->setVisible(false);
                f->practiceButtonsHidden = true;
            } else if (f->practiceButtonsHidden) {
                f->practiceButtonsHidden = false;
                m_uiLayer->toggleCheckpointsMenu(m_isPracticeMode);
            }
        }
    }

    // --- corner labels (created the first time they are needed) ---
    void ensureLabels() {
        if (m_fields->labels[0] || !m_uiLayer) return;
        for (int i = 0; i < moded::LABEL_COUNT; ++i) {
            int font = moded::style(i).font;
            auto label = moded::makeLabel("", font);
            if (!label) continue;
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
            case 3: {
                int decimals = std::clamp(static_cast<int>(Mod::get()->getSettingValue<int64_t>("percent-decimals")), 0, 3);
                return fmt::format("{:.{}f}%", percent, decimals);
            }
            case 4: {
                std::time_t t = std::time(nullptr);
                std::tm const* lt = std::localtime(&t);
                if (!lt) return std::string("--:--");
                if (moded::on("clock-12h")) {
                    int hour = lt->tm_hour % 12;
                    if (hour == 0) hour = 12;
                    return fmt::format("{}:{:02} {}", hour, lt->tm_min, lt->tm_hour >= 12 ? "PM" : "AM");
                }
                return fmt::format("{:02}:{:02}", lt->tm_hour, lt->tm_min);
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
            case 10: return (m_level && !moded::on("shadow-mode")) ? std::string(m_level->m_levelName) : std::string();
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
            case 17: return moded::botStatus();
            case 18:
                return m_player1 ? fmt::format("X: {:.1f}  Y: {:.1f}", m_player1->getPositionX(), m_player1->getPositionY())
                                 : std::string("X: -  Y: -");
            case 19: return fmt::format("Speed: {:.2f}x", moded::speed());
            case 20: {
                auto p = m_player1;
                if (!p) return std::string("Mode: -");
                char const* mode = p->m_isShip ? "Ship" : p->m_isBall ? "Ball" : p->m_isBird ? "UFO"
                                 : p->m_isDart ? "Wave" : p->m_isRobot ? "Robot" : p->m_isSpider ? "Spider" : "Cube";
                return fmt::format("Mode: {}", mode);
            }
            case 21: return fmt::format("From: {:.2f}%", f->attemptStartPercent);
            case 22: return f->lastDeath < 0.f ? std::string("Last death: -") : fmt::format("Last death: {:.2f}%", f->lastDeath);
            case 23: return moded::blockSaving() ? "Hacks: not saving" : (moded::cheating() || moded::attemptTainted()) ? "CHEATING - Safe Mode OFF" : "Clean";
            case 24: return m_level ? fmt::format("Normal: {}%", m_level->m_normalPercent.value()) : std::string();
            case 25: return m_level ? fmt::format("Practice: {}%", m_level->m_practicePercent) : std::string();
            case 26: return m_level ? fmt::format("Level attempts: {}", m_level->m_attempts.value()) : std::string();
            case 27: return (m_level && !moded::on("shadow-mode")) ? fmt::format("ID: {}", m_level->m_levelID.value()) : std::string();
            case 28: {
                if (!m_level || moded::on("shadow-mode")) return std::string();
                std::string creator = m_level->m_creatorName;
                return creator.empty() ? std::string() : "by " + creator;
            }
            case 29: return m_player1 ? fmt::format("Y Vel: {:.2f}", m_player1->m_yVelocity) : std::string();
            case 30: return m_isTestMode ? "Test" : m_isPracticeMode ? "Practice" : "Normal";
            case 31: return Mod::get()->getSettingValue<std::string>("custom-text");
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
        bool clean = moded::botReplaying() && moded::on("bot-clean");  // Showcase: no Moded labels
        bool rainbowLabels = moded::on("rainbow-labels");
        float labelHue = moded::rainbowHue();

        for (int i = 0; i < moded::LABEL_COUNT; ++i) {
            auto label = f->labels[i];
            if (!label) continue;
            bool show = !clean && (moded::on(moded::LABEL_SETTINGS[i]) || (i == 17 && (moded::botRecording() || moded::botReplaying())));
            label->setVisible(show);
            if (!show) continue;

            auto const& s = moded::style(i);

            // font changed in the panel: build a new label (changing the font of a label that is already on
            // screen is not safe, it can crash the game)
            if (f->fontApplied[i] != s.font) {
                auto fresh = moded::makeLabel("", s.font);
                if (!fresh || !m_uiLayer) continue;
                label->removeFromParent();
                label = fresh;
                label->setVisible(true);
                m_uiLayer->addChild(label, 100);
                f->labels[i] = label;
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
            label->setColor(rainbowLabels ? moded::hsv(labelHue + 17.f * static_cast<float>(i), 0.7f, 1.f) : moded::paletteColor(s.color));
            if (i == 23) {  // cheat indicator: green clean, orange protected, red unprotected
                bool used = moded::cheating() || moded::attemptTainted();
                label->setColor(!used ? ccc3(100, 255, 120) : moded::on("safe-mode") ? ccc3(255, 170, 50) : ccc3(255, 60, 60));
            }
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
        float scaled = dt * speed;
        if (moded::on("frame-step") && moded::stepArmed()) {
            auto pl = PlayLayer::get();
            // only freeze a running attempt: level start, death, pause and level end stay normal
            if (pl && !pl->m_isPaused && !pl->m_hasCompletedLevel && pl->m_player1 && !pl->m_player1->m_isDead && moded::botFrame() > 2) {
                if (!moded::stepQueued()) return;
                moded::stepQueued() = false;
                scaled = 1.f / 240.f;
            }
        }
        CCScheduler::update(scaled);
    }
};

// ---------------------------------------------------------------------
// Decorate: camera shake, mirror flip, death sound, wave trail, particles
// ---------------------------------------------------------------------
class $modify(ModedBaseGameLayer, GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (PlayLayer::get() && moded::on("no-shake")) return;
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }

    void toggleFlipped(bool flip, bool noEffects) {
        GJBaseGameLayer::toggleFlipped(flip, noEffects || (PlayLayer::get() && moded::on("instant-mirror")));
    }
};

class $modify(ModedAudio, FMODAudioEngine) {
    int playEffect(std::string path, float speed, float p2, float volume) {
        if (PlayLayer::get() && moded::on("no-death-sound") && std::string(path).find("explode_11") != std::string::npos) return 0;
        return FMODAudioEngine::playEffect(path, speed, p2, volume);
    }
};

class $modify(ModedStreak, HardStreak) {
    void updateStroke(float dt) {
        if (!PlayLayer::get()) {
            HardStreak::updateStroke(dt);
            return;
        }
        float size = m_waveSize;
        bool solid = m_isSolid;
        m_waveSize *= static_cast<float>(Mod::get()->getSettingValue<double>("wave-size"));
        if (moded::on("solid-wave")) m_isSolid = true;
        HardStreak::updateStroke(dt);
        m_waveSize = size;
        m_isSolid = solid;
    }
};

class $modify(ModedParticles, CCParticleSystemQuad) {
    void draw() {
        if (moded::hideParticles() && PlayLayer::get()) return;
        CCParticleSystemQuad::draw();
    }
};

class $modify(ModedParticleBatch, CCParticleBatchNode) {
    void draw() {
        if (moded::hideParticles() && PlayLayer::get()) return;
        CCParticleBatchNode::draw();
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
// Custom Level Complete: title and white message of the end screen (visual only)
// ---------------------------------------------------------------------
class $modify(ModedEndLevelLayer, EndLevelLayer) {
    char const* getEndText() {
        static std::string custom;  // the returned pointer must stay valid
        custom = moded::completeText("complete-message");
        return custom.empty() ? EndLevelLayer::getEndText() : custom.c_str();
    }

    void customSetup() {
        EndLevelLayer::customSetup();
        moded::styleCompleteScreen(this, moded::completeText("complete-title"),
                                   moded::completeText("complete-message"), 3);
    }
};

// ---------------------------------------------------------------------
// Safe Mode: never save progress while hacking
// ---------------------------------------------------------------------
class $modify(ModedLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (moded::blockSaving()) {
            log::info("Moded Safe Mode: progress not saved ({}%)", percent);
            return;
        }
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};
