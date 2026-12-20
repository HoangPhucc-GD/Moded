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
| Hacks | red | Page 1: Safe Mode, Safe Mode Warning, Noclip, Show Hitboxes, Hitbox Trail, Disable All Hacks. Page 2 (Noclip options): Noclip Player 1 / 2, Auto-Kill (+ accuracy limit), Noclip Flash. Page 3 (Hitbox options): Fill, Width, Trail Length, player / hazard / solid colors. Page 4 (Assist): Show Trajectory (+ length, fall path), Layout Mode. Page 5: FPS Bypass, FPS limit and presets |
| Decorate | normal | Unlock All Icons & Colors, Rainbow Icon (+ speed), No Death Effect, Button Opacity, Button Size |
| Safe | normal | Page 1: Confirm Restart, Confirm Exit, Auto Practice Mode, Hitboxes On Death, Custom Respawn Time (+ delay). Page 2: Shadow Mode (black and white level), Hide Decoration |
| SpeedHack | red | SpeedHack toggle, multiplier (- / +) and presets (0.25x - 5x), SpeedHack Audio, Only Inside Levels |
| Bot | red | Showcase bot: Record Macro, Replay Macro, Save / Load / Clear Macro; page 2: Clean Screen On Replay, Auto Load Macro |
| Labels | normal | 21 labels: FPS, CPS, Attempt, Percentage, Clock, Noclip Accuracy, Noclip Deaths, Total Clicks, Session Time, Best Run, Level Name, Attempt Time, Total Deaths, Max CPS, Attempt Clicks, Date, Frame Counter, Bot status, Position, Speed, Game mode. Tap *Edit* to change corner, size, opacity, color and font |
| Info | normal | Number of features, categories (tap one to jump to it), Changelog viewer, Discord link and Reset Labels |

Red tabs contain features that may get you banned. Use them at your own risk.
Safe Mode (on by default) does not save level progress or completions while Noclip, Show Hitboxes, Show Trajectory, SpeedHack or a Bot replay is active.
Everything is off by default, and the same options are also available in the Geode mod settings.

### Showcase bot

1. Open the pause menu, go to the **Bot** tab and turn **Record Macro** on, then restart the level.
2. Play the level. If you die, the recording starts again from the next attempt.
3. After you finish, pause and tap **Save Macro** (one macro per level name).
4. Turn **Replay Macro** on (Record switches off) and restart the level: the recorded clicks are played back. Use the same FPS as when you recorded (FPS Bypass can lock it).

The bot counts game frames, so replays can drift on very long levels and do not support practice-mode checkpoints.

### Level helpers

- **Show Trajectory** (Hacks, page 4) draws where the cube goes if you jump now. It is an approximation: cube only, flat ground under the start point.
- **Layout Mode** (Hacks, page 4) hides all decoration and shows flat colored blocks.
- **Shadow Mode** (Safe, page 2) makes the level black and white. Restart the level after turning Layout or Shadow Mode off to get the original colors back.

## Install

1. Install Geode and Geometry Dash 2.2091.
2. Download `hoangphuccgd.moded.geode` from the Releases page.
3. Put it in `Geometry Dash/geode/mods` (Android: through the Geode launcher) and restart the game.

## Logs

On startup Moded writes to the Geode log:

```
Moded v2.0.0 by HoangPhuccGD loaded
Join the community: https://discord.gg/xppM27hKrt
```

When Safe Mode blocks a save you will see `Moded Safe Mode: progress not saved (<percent>%)`.

See [changelog.md](changelog.md) for the full version history.
