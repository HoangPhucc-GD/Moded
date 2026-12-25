# Moded

<p align="center"><img src="logo.png" width="160" alt="Moded logo"></p>

QoL and mega-hack toolkit for **Geometry Dash**, built with [Geode](https://geode-sdk.org).

- Developer: **HoangPhuccGD**
- GitHub: [Hoangphucc-GD](https://github.com/Hoangphucc-GD)
- Discord: https://discord.gg/xppM27hKrt
- Target: Geometry Dash 2.2091, Geode 6.1.0+ (Windows, Android 32/64-bit)

## Moded panel

Tap the Moded logo button (left side of the screen) to open the panel. The button is hidden while you play a level and shows again when you pause.
Tabs with many options have several pages: use the **<** and **>** buttons in the bottom corners.

| Tab | Color | Content |
|---|---|---|
| Hacks | red | Page 1: Safe Mode, Safe Mode Warning, Noclip, Show Hitboxes, Hitbox Trail, Disable All Hacks. Page 2 (Hitbox hacks): Hitbox Border, Accurate Hitbox. Page 3 (Noclip options): Noclip Player 1 / 2, Auto-Kill (+ accuracy limit), Noclip Flash. Page 4 (Hitbox options): Fill, Fill Opacity, Collision Zones, Outline width, Trail Length. Page 5 (Hitbox colors): player / hazard / solid colors. Page 6 (Assist): Show Trajectory (+ length, fall path), Layout Mode. Page 7: FPS Bypass, FPS limit and presets |
| Decorate | normal | Page 1: Unlock All Icons & Colors, Rainbow Icon (+ speed), No Death Effect, Death Flash, Level Name Banner. Page 2 (Icon looks): Icon Opacity, Hide Icons, Rainbow Part, Rainbow Labels. Page 3 (Level looks): Rainbow Background, Rainbow Hitboxes, Hide Ground, Hide Background. Page 4 (Screen effects): Screen Dimmer, Level Tint (+ color, amount). Page 5 (Showcase looks): Cinematic Bars, Hide Attempt Label, Hide Percentage, Hide Practice Buttons. Page 6: Moded button color, opacity, size |
| Safe | normal | Page 1: Confirm Restart, Confirm Exit, Auto Practice Mode, Hitboxes On Death, Custom Respawn Time (+ delay). Page 2 (Restart & Practice): Instant Restart, 0% Practice Complete, Auto Checkpoints (+ interval). Page 3 (Level messages): Custom Level Complete (+ Edit), Death Percent Popup, Session Summary On Quit, Attempt Milestones, Percent Decimals, Clock 12-Hour. Page 4 (Account safety & battery): Safe Mode Lock, Hacks Off On Launch / Level Exit, Menu & Pause FPS Saver (+ Menu FPS). Page 5: Shadow Mode (black silhouettes on grey), Hide Decoration, Grey background |
| SpeedHack | red | SpeedHack toggle, multiplier (- / +) and presets (0.25x - 5x), SpeedHack Audio, Only Inside Levels |
| Bot | red | Showcase bot: Record Macro, Replay Macro, Save / Load / Clear Macro; page 2: Clean Screen On Replay, Auto Load Macro |
| Labels | normal | 21 labels: FPS, CPS, Attempt, Percentage, Clock, Noclip Accuracy, Noclip Deaths, Total Clicks, Session Time, Best Run, Level Name, Attempt Time, Total Deaths, Max CPS, Attempt Clicks, Date, Frame Counter, Bot status, Position, Speed, Game mode. Tap *Edit* to change corner, size, opacity, color and font |
| Info | normal | Number of features, categories (tap one to jump to it), Changelog viewer, Discord link and Reset Labels |

Red tabs contain features that may get you banned. Use them at your own risk.
Safe Mode (on by default) does not save level progress or completions while Noclip, Show Hitboxes, Accurate Hitbox, Show Trajectory, SpeedHack or a Bot replay is active.
Everything is off by default, and the same options are also available in the Geode mod settings.

### Safe helpers

- **Instant Restart** (Safe, page 2) restarts the level the moment you die. It wins over Custom Respawn Time.
- **0% Practice Complete** (page 2) counts a practice run that started at 0% and never placed a checkpoint as a normal completion (see below).
- **Auto Checkpoints** places a checkpoint every few seconds (1-10) while you are in practice mode. It turns off 0% Practice Complete for that run, because a checkpoint was placed.
- **Death Percent Popup**, **Session Summary On Quit**, **Attempt Milestones**, **Percent Decimals** and **Clock 12-Hour** (page 3) add small messages and formats while you play.
- **Menu & Pause FPS Saver** (page 4) uses a low frame rate in menus and while paused, to save battery. FPS Bypass and this option work on Windows and Mac only; on phones they do nothing.
- **Safe Mode Lock** (page 4) asks for confirmation before Safe Mode is turned off in the Moded panel.
- **Hacks Off On Launch / Hacks Off On Level Exit** switch every hack off when the game starts or when you leave a level, so you never start playing with Noclip or SpeedHack on by mistake. Safe Mode still protects the level you are leaving.

### Decorate options

All of these only change how the game looks. Rainbow Icon, Rainbow Labels and Rainbow Background share the same **Rainbow speed**.

- **Icon Opacity**, **Hide Icons** (player 1, player 2 or both) and **Rainbow Part** (both colors, only the primary or only the secondary one).
- **Rainbow Labels** colors the Moded labels, **Rainbow Background** colors the level background (restart the level after turning it off to get the original colors back).
- **Hide Ground**, **Hide Background**, **Hide Attempt Label**, **Hide Percentage** and **Hide Practice Buttons**.
- **Death Flash**, **Level Name Banner**, **Screen Dimmer**, **Level Tint**, **Cinematic Bars**, **Rainbow Hitboxes** and the **Moded button** color (or rainbow).

### 0% Practice Complete

Turn it on in **Safe**, page 2. Play a level in practice mode **without placing any checkpoint** (Auto Checkpoints must be off too): if you beat it from 0%, the run counts as a normal-mode completion. If you place a checkpoint, or an attempt starts from a checkpoint or start position, that attempt is a normal practice run and does not count. Safe Mode still blocks it while a hack is on.

### The floating button

The Moded button appears in menus and in the pause menu of a level. It is never added to the level editor. If you want it gone completely, turn off **Show Moded Button** in the Geode settings of the mod.

### Value picker

Next to every number (FPS limit, speed, opacity, delays...) and every color or list there is a **"..."** button. It opens a window of ready-made values: tap one to set it. The **+** and **-** buttons are still there for fine changes.

### Showcase bot

1. Open the pause menu, go to the **Bot** tab and turn **Record Macro** on, then restart the level.
2. Play the level. If you die, the recording starts again from the next attempt.
3. When you reach the end of the level the macro is **saved by itself** (one macro per level name). You can also tap **Save Macro** from the pause menu at any time.
4. Turn **Replay Macro** on (Record switches off) and restart the level: the saved macro of that level is loaded for you and the recorded clicks are played back. A message tells you what the bot is doing, and the Bot status label shows while it works. Use the same FPS as when you recorded (FPS Bypass can lock it).

The bot counts game frames, so replays can drift on very long levels and do not support practice-mode checkpoints.

### Level helpers

- **Show Trajectory** (Hacks, page 4) draws where the cube goes if you jump now. It is an approximation: cube only, flat ground under the start point.
- **Layout Mode** (Hacks, page 4) hides all decoration and shows flat colored blocks.
- **Shadow Mode** (Safe, page 5) is the "guess the level" silhouette: icon, blocks, spikes and ground pure black on a grey background (brightness adjustable), with the level name hidden. Restart the level after turning Layout or Shadow Mode off to get the original colors back.

## Install

1. Install Geode and Geometry Dash 2.2091.
2. Download `hoangphuccgd.moded.geode` from the Releases page.
3. Put it in `Geometry Dash/geode/mods` (Android: through the Geode launcher) and restart the game.

## Logs

On startup Moded writes to the Geode log:

```
Moded v2.3.3 by HoangPhuccGD loaded
Join the community: https://discord.gg/xppM27hKrt
```

When Safe Mode blocks a save you will see `Moded Safe Mode: progress not saved (<percent>%)`.

See [changelog.md](changelog.md) for the full version history.
