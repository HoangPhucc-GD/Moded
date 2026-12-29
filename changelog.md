# Moded Changelog

## v2.6.1

- **Hit Border (Thread)** is back (Hacks tab, Hitbox hacks): enlarged hitboxes with merged outlines, the player is only a thread, near misses light up. Follows Accurate Hitbox shapes when that is on
- Updated to Geode 6.2.0 (fixes the GitHub build error)

## v2.6.0

- **Hacks: Hitbox Border** - thick hitbox outlines without fill; turning it on also turns on Show Hitboxes
- **Hacks: Accurate Hitbox** - spikes use a triangle and saws a full circle matching their pictures. This changes gameplay (levels get harder), so Safe Mode does not save progress while it is on
- **Safe: Custom Level Complete** - set your own title (instead of "Level Complete!") and your own white message; tap *Edit* next to the switch. Visual only
- The game's fonts have no accented letters, so write the texts without accents
- Logs: switches flipped in the panel, saved texts and the custom title are written to the Geode log

## v2.5.1

- The intro cutscene now plays only when the Moded panel is opened (first time after launch, outside levels), not on the main menu

## v2.5.0

- **Fix**: the floating Moded button can now be dragged anywhere; its position is saved
- **Intro cutscene** with music the first time the main menu opens (tap to skip)
- Decorate tab: Intro Cutscene, Keep Intro Music, Play Intro

## v2.4.0

**Hacks**: Jump Hack, Auto Clicker (1-20 CPS), Frame Stepper

**Safe**: StartPos Switcher, Practice Music Sync, Accurate Percentage, Pause Menu Info, Break Reminder

**Decorate**: No Glow, No Particles, No Camera Shake, No Respawn Flash, No Death Sound, Instant Mirror Flip, Hide / Solid / Rainbow Wave Trail and Wave Trail Size, Hide Icon Trail, Rainbow Ground, Hide Progress Bar, Invisible Pause Button, Hide Checkpoint Marks

**Labels** (11 new): Run Start, Last Death, Cheat Indicator, Normal Best, Practice Best, Level Attempts, Level ID, Creator, Y Velocity, Play Mode, Custom Text

**Fix**: Safe Mode now remembers hacks used during the attempt, so turning them off right before the end no longer saves the run

## v2.3.3

**Shadow Mode** is now the silhouette look used for "guess the level".

- Icon, blocks, spikes, orbs, portals, their glow and the ground are **pure black**; the background is **grey** (new setting *Grey background*, 10-90%, default 50%)
- The **level name** (Level Name label and Level Name Banner) is hidden while Shadow Mode is on, so it does not give the answer away
- Shadow Mode now runs after Rainbow Icon and the Decorate options, so nothing paints over it
- Turning it off gives the icon its colors back right away; restart the level if some objects stay black
- *Shadow: Hide Decoration* still decides whether decoration is hidden (on) or shown as black shapes (off)

## v2.3.2

Moded now stays out of the level editor (a crash was reported in the editor's group window, and it went away when Moded was turned off).

- **No Moded in the level editor**: the floating button is no longer added to the editor scene, and the Bot no longer hooks the editor's game loop. The bot now counts frames and plays the clicks back inside the level (`PlayLayer`) only, with the same timing as before
- New setting **Show Moded Button** (Geode mod settings only, on by default): turn it off to remove the floating button everywhere. Handy to find out whether the button is the cause of a crash
- Fewer hooks overall: `GJBaseGameLayer::update` is no longer hooked

## v2.3.1

Crash fixes (the game sometimes crashed when pressing a button).

- **Label font**: choosing a font in the label editor changed the font of a label that was already on screen, which the game does not always survive. Moded now builds a new label with the chosen font instead
- **Quick taps**: the panel is rebuilt only once per frame, never after it was closed, and a rebuild can no longer overlap another one
- **Buttons check their row**: a number, preset, color or "..." button now does nothing if the row it belongs to is not of the right kind (this could happen when two buttons were tapped within the same frame)
- The value picker refuses rows it cannot show and ranges with nothing to choose from
- **Phones**: FPS Bypass and the Menu & Pause FPS Saver do nothing on Android and iOS any more, because changing the frame interval of the game loop is not safe there. They still work on Windows and Mac
- A label that could not be created is skipped instead of being used

## v2.3.0

Clearer hitboxes, a working bot workflow, a "..." value picker and a tidier panel.

**Hitboxes** (Hacks tab, pages 3 and 4)
- The inside of the hitboxes is now drawn as its own layer, so it is no longer hidden behind the outline, and it is much more solid by default. **Fill Opacity** (10-100%, default 55%) lets you make it as strong as you like
- **Collision Zones**: the part where the player touches a hazard is filled red, and where it touches a block it is filled orange, so you can see exactly why you died. Zones that only touch (standing on a block) are not drawn
- The player's box is filled more strongly than the rest, and all insides are drawn before the outlines so no outline is covered
- The options moved to their own pages: *Hitbox options* (Fill, Fill Opacity, Collision Zones, Outline width, Trail length) and *Hitbox colors*

**Bot**
- **Replay now loads the saved macro of the level by itself** when the level starts (before, the macro was emptied on entering a level and only came back with Auto Load Macro, so a replay did nothing)
- **A recording that reaches the end of the level is saved automatically** (after the end there is no pause menu, so Save Macro could not be tapped before)
- Turning Replay on inside a level loads the saved macro right away, and Moded tells you what it did: recording, replaying, or no saved macro yet
- The **Bot status** label shows by itself while the bot is recording or replaying

**Panel**
- A **"..." button** at the right of every number (FPS limit, speed, opacity, delays...) and every color / list opens a window of ready-made values: tap one to set it, no more tapping + or - many times
- The page buttons (< 1/5 >) are now in the middle of the bottom edge instead of the corners, the footer text is lower, and the rows of numbers are laid out so nothing sticks out of the panel

**Other**
- All new options are also available in the Geode mod settings

## v2.2.0

**0% Practice Complete** replaces One Attempt Practice, and the Safe and Decorate tabs get a lot more options. Safe now has 5 pages and Decorate has 6 pages, each with its own title.

**Practice**
- **0% Practice Complete** (Safe, page 2): if you beat a level in practice mode **from 0%** and **never placed a checkpoint** in that attempt, the run is counted as a normal-mode completion (progress, stars and orbs are saved as in normal mode). A checkpoint placed by you or by **Auto Checkpoints**, or an attempt that started from a checkpoint or a start position, does not count. Safe Mode still blocks it while hacks are on. A message tells you when a run was counted, and practice mode comes back for the next run
- One Attempt Practice (and its *On death* setting) was removed

**Safe**
- **Death Percent Popup**: shows where you died at the top of the screen, and says *New best!* when you beat your best of the session
- **Session Summary On Quit**: when you quit from the pause menu, a message shows your attempts, deaths, best percent and time
- **Attempt Milestones**: a message every 25 attempts
- **Percent Decimals** (0-3) for the Percentage label and the popup, and **Clock 12-Hour** (AM / PM) for the Clock label
- **Menu & Pause FPS Saver** (with a Menu FPS setting, 15-60): a low frame rate in menus and while paused, to save battery. It works together with FPS Bypass, which still applies inside levels
- Restart & Practice, Account safety (with the battery saver) and Shadow Mode are separate pages

**Decorate** (all visual only)
- **Death Flash**: the screen flashes white when you die
- **Level Name Banner**: the level's name fades in and out when the level starts
- **Screen effects** (page 4): **Screen Dimmer** (10-80%) and **Level Tint** (8 colors, 5-60%)
- **Cinematic Bars** (4-20% of the screen) on the *Showcase looks* page, together with Hide Attempt Label, Hide Percentage and Hide Practice Buttons
- **Rainbow Hitboxes** (page 3, with Rainbow Background, Hide Ground and Hide Background)
- **Moded button** (page 6): button color (White, Cyan, Pink, Green, Yellow, Orange, Purple, Red or Rainbow), plus the opacity and size that were already there

**Other**
- The Info tab counts the new options automatically
- All new options are also available in the Geode mod settings

## v2.1.0

More Safe and Decorate options. The Safe tab now has 4 pages and the Decorate tab 4 pages, each with its own title.

**Safe**
- **Instant Restart** (page 2): the level restarts the moment you die. It takes priority over Custom Respawn Time
- **One Attempt Practice**: in practice mode you get a single attempt. **On death** chooses *Exit Practice* (back to normal mode from the start) or *Fresh Practice* (stay in practice mode, checkpoints removed)
- **Auto Checkpoints**: in practice mode a checkpoint is placed every few seconds (**Checkpoint every**, 1-10 s)
- **Safe Mode Lock** (page 3): asks for confirmation before Safe Mode is turned off in the Moded panel
- **Hacks Off On Launch**: every hack is switched off when the game starts
- **Hacks Off On Level Exit**: every hack is switched off when you leave a level (Safe Mode still protects the level you are leaving)
- Shadow Mode moved to page 4

**Decorate** (all visual only)
- **Icon Opacity** (page 2), **Hide Icons** (Show All / Hide P1 / Hide P2 / Hide Both) and **Rainbow Part** (Both / Primary / Secondary)
- **Rainbow Labels**: the Moded labels cycle through the rainbow
- **Rainbow Background** (page 3): the level background cycles through the rainbow. Restart the level after turning it off to get the original colors back
- **Hide Ground** and **Hide Background**
- **HUD** (page 4): **Hide Attempt Label**, **Hide Percentage** and **Hide Practice Buttons**
- Rainbow Icon, Rainbow Labels and Rainbow Background all use the same Rainbow speed

## v2.0.1

- Fixed the build error on Android: the Bot's macro saving used file paths that the Geode 6 SDK does not accept
- Macros are now stored in the mod's saved data (one per level name) instead of a `bot/` folder, so Save / Load Macro work the same on every platform
- Fixed a compiler warning about the floating button's `init`

## v2.0.0

A big update: a new **Bot** tab, three new level helpers and a tidier panel. The panel now has 7 tabs and every page has its own title.

**Bot (new tab, red)**
- **Showcase bot**: record your clicks while you play a level, then replay them (for showcase videos). Macros are saved per level name with **Save Macro**, **Load Macro** and **Clear Macro**
- **Record** and **Replay** switch each other off; turn Record on, restart the level and play it without dying (a death starts a new recording)
- **Clean Screen On Replay** hides the Moded labels and hitbox drawings while a macro replays
- **Auto Load Macro** loads the macro saved for a level when it starts
- The first page shows how many inputs the current macro has; a **Bot status** label can show it in game
- Replays need the same FPS as the recording and do not support practice-mode checkpoints. Safe Mode counts Replay as a hack, so a bot run is not saved or submitted

**Hacks**
- **Show Trajectory** (page 4): dotted path of where the cube goes if you jump now (cyan); in the air it shows where the cube falls (white). Red dot = hazard, orange = block, green = landing. Approximate and cube only. Counts as a hack for Safe Mode
- **Layout Mode** (page 4): hides every decoration and turns the level into flat colored blocks (white blocks, red hazards, cyan orbs/pads/portals) on a dark background. Visual only
- **Disable All Hacks** moved to page 1 and now also switches off Trajectory, Layout Mode and the Bot
- FPS Bypass is now on page 5

**Safe**
- **Shadow Mode** (page 2): black and white level; **Shadow: Hide Decoration** also hides the decoration to simplify the level

**Labels** (now 21, in 4 pages)
- New labels: **Bot status**, **Position**, **Speed** and **Game mode**

**Info**
- The Info tab shows the number of features, one button per category with its feature count (tap to jump there), a **Changelog** viewer, **Discord** and **Reset Labels**

**Other**
- Smaller, evenly spaced tab buttons so all 7 tabs fit
- Layout Mode and Shadow Mode change colors on the fly: restart the level after turning them off to get the original colors back

## v1.9.0

More options in every tab. The Hacks tab now has 4 pages, each with its own title.

**Hacks**
- **Noclip Player 1 / Player 2**: choose which player Noclip protects
- **Noclip Flash**: the screen flashes red each time Noclip saves you
- **Hitbox options** (page 3): Hitbox Fill on/off, Hitbox Width, Trail Length (10-120 frames) and colors for the player, hazards and solid blocks (Yellow, Red, Blue, Cyan, Green, Pink, Orange, White)
- **Safe Mode Warning**: at the start of a level, a message tells you if hacks are on and whether Safe Mode protects you or is OFF
- When Safe Mode blocks a level completion, a message now tells you so
- **Disable All Hacks** moved to the last page (FPS Bypass)

**SpeedHack**
- **Only Inside Levels**: the speed multiplier applies only while playing, so menus stay normal

**Decorate**
- **Button Opacity** and **Button Size** for the floating Moded button

**Labels** (now 17, in 3 pages)
- New labels: **Attempt Time**, **Total Deaths**, **Max CPS**, **Attempt Clicks**, **Date** and **Frame Counter**

**Info**
- **Reset Label Styles** button puts every label back to its default look

## v1.8.0

Big update: many new hacks, safe mods, visual mods and labels. The panel now has **pages** (< and > in the bottom corners) so every tab can hold more options.

**Hacks**
- **Noclip Accuracy / Noclip Deaths**: Noclip now counts the frames you would have died, so you can see your accuracy and deaths (shown as labels)
- **Noclip Auto-Kill**: die automatically when the accuracy of the attempt drops below a limit you choose (50-99%)
- **FPS Bypass** with an FPS limit (30-1000) and presets (60, 120, 144, 240, 360, 480), on page 3 of the Hacks tab
- **Disable All Hacks** button (Hacks tab, page 2): switches off Noclip, Auto-Kill, Hitboxes, Hitbox Trail, FPS Bypass and SpeedHack at once
- **Safe Mode now also blocks level completions**: a level finished with hacks on is no longer saved or submitted (before, only the percentage was blocked)

**SpeedHack tab**
- **SpeedHack Audio**: the music pitch follows the speed multiplier
- More speed presets: 0.25x, 0.5x, 1x, 2x, 3x, 5x (the active one is highlighted)

**Decorate**
- **Rainbow Icon** (with a speed setting)
- **No Death Effect**

**Safe**
- **Auto Practice Mode**: every level starts in practice mode
- **Hitboxes On Death**: show the hitboxes only after you die (does not count as a hack for Safe Mode)
- **Custom Respawn Time**: choose the delay (0 - 2 s) before the level restarts after a death, 0 = instant

**Labels** (now 11, in 2 pages, all customizable)
- New labels: **Noclip Accuracy**, **Noclip Deaths**, **Total Clicks**, **Session Time**, **Best Run**, **Level Name**

**Other**
- Smaller toggles and 24 px rows so more options fit on a page; values of steppers are shown next to the - / + buttons
- All new options are also available in the Geode mod settings

## v1.7.0

- The floating button is now the **Moded logo** (the neon M) instead of the round `>_` button; it still hides while you play and shows when the game is paused
- Removed **No Spikes**: it only did a part of what Noclip does
- **Hitboxes are much easier to see**: the player's hitbox is a thick yellow box with a filled body and a dark outline, hazards and blocks also get a dark outline so they show on any background
- **Hitbox Trail** now fades from faint to bright, with a visible outline and fill
- Safe Mode no longer mentions No Spikes

## v1.6.0

- **Show Hitboxes rewritten**: Moded now draws the hitboxes itself (hazards red, solid blocks blue, players green) instead of relying on the game's debug draw, which is what QOL Mod does as well
- New hacks: **No Spikes** (hazards do not kill you) and **Hitbox Trail**
- New safe mods: **Confirm Restart** and **Confirm Exit** for the pause menu
- New labels: **Percentage** (2 decimals) and **Clock**
- Labels can now use a different **font** (Pusab, Gold, Chat, Font 1-3); color, size, opacity and corner were already customizable
- The label editor shows a live preview in the footer strip
- Safe Mode also blocks saving while No Spikes is on
- Removed the game debug-draw hook used by the old Show Hitboxes

## v1.5.0

- The floating button is now hidden (and cannot be tapped) while you play a level or use the editor, and shows up again when the game is paused
- **Label customization like QOL Mod**: in the Labels tab tap *Edit* on a label to change its corner (top/bottom, left/right), size, opacity and color, with a live preview. Labels in the same corner stack neatly
- Corner labels are created on demand, so they no longer depend on a level setup callback
- Show Hitboxes now also forces the game's hitbox draw variable while the hack is on, and switches it off cleanly when the hack is turned off
- Added log lines the first time Noclip, SpeedHack, Show Hitboxes and the labels do something (easier to debug)

## v1.4.0

- New neon look for the Moded panel: glowing blue-purple frame, title plate, glowing tabs and a dark content panel with a footer note on every page
- Red tabs (Hacks, SpeedHack) use a pink glow; the selected tab is filled
- **Show Hitboxes** moved to the **Hacks** tab and is now treated as a hack (Safe Mode also blocks saving progress while it is on)
- The Safe tab is empty for now (more safe mods are coming soon)
- Small buttons (-, +, speed presets, Discord) now have neon outlines
- If a sprite is missing the panel falls back to plain colored shapes, so it always opens
- The floating button is still the v1.3.2 version with the `>_` icon (the avatar icon is on hold)

## v1.3.2

- Temporary test build to track down a green screen on startup (V1.3.0 and V1.3.1)
- Removed the avatar icon and the main menu hook; the floating button is back to the v1.2.1 version with the `>_` icon
- Everything else from v1.3.x is unchanged: the 6-tab panel and the FPS / CPS / Attempt labels

## v1.3.1

- Safer startup: the floating button is created when the first scene opens (like v1.2.1) and no longer touches the main menu scene
- The avatar icon is applied once the main menu is ready, with a `>_` fallback if the icon texture is not loaded yet
- The button is moved between scenes without cleanup (the same way Geode handles persistent nodes)
- Added startup log lines for the floating button to make debugging easier

## v1.3.0

- Redesigned the Moded panel with 6 tabs: **Hacks**, **Decorate**, **Safe**, **SpeedHack**, **Labels**, **Info**
- Hacks and SpeedHack (things that can get you banned) are colored red
- Fixed tab buttons overflowing the panel and the speed preset buttons overlapping
- The floating button now shows your in-game icon instead of the `>_` symbol
- Added corner labels: **FPS**, **CPS** and **Attempt** counters (Labels tab)
- Moved Safe Mode to the Hacks tab, Show Hitboxes to the Safe tab, Unlock All Icons & Colors to the Decorate tab
- The floating button is created once the main menu is ready (icons are loaded by then)

## v1.2.1

- Fixed the build error (missing SceneManager header): the floating button is now moved into each new scene with a CCDirector hook
- Added a Windows build to the GitHub Actions workflow (Android 32/64-bit + Windows)
- Added the Moded logo (logo.png)

## v1.2.0

- Added a floating round **>_** button that stays on screen in menus and in levels
- Added the **Moded panel**: tabs on the left (Level, Speed, Icons, Info) and checkboxes on the right
- Speed tab: speedhack toggle, - / + buttons (0.1 step) and presets (0.5x, 1x, 2x, 5x)
- Info tab: version, developer and a Discord button
- Removed the old top-right "Moded" button and the pause menu button (replaced by the floating button)
- Panel toggles use the same settings as the Geode mod settings, so both stay in sync

## v1.1.0

- Added a **Moded** button (top-right corner) to the main menu and the pause menu
- The button opens the Moded panel with every toggle and the speed slider
- Updated for Geode 6.1.0
- Fixed the GitHub Actions workflow (Android 32/64-bit builds, nightly SDK)

## v1.0.0

- Initial release
- Added **Noclip** (anti-cheat spike still kills, so self-destruct triggers keep working)
- Added **Speedhack** with a 0.1x - 10x multiplier
- Added **Show Hitboxes**
- Added **Unlock All Icons & Colors**
- Added **Safe Mode** - level progress is not saved while Noclip or Speedhack is active
- Added startup log lines (mod version, developer, Discord link)
- Added GitHub Actions workflow for Windows, macOS, Android (32/64-bit) and iOS builds
