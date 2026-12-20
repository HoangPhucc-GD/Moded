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
| Hacks | red | Safe Mode, Noclip, Show Hitboxes, Hitbox Trail; page 2: Noclip Auto-Kill (+ accuracy limit), Disable All Hacks; page 3: FPS Bypass, FPS limit and presets |
| Decorate | normal | Unlock All Icons & Colors, Rainbow Icon (+ speed), No Death Effect |
| Safe | normal | Confirm Restart, Confirm Exit, Auto Practice Mode, Hitboxes On Death, Custom Respawn Time (+ delay) |
| SpeedHack | red | SpeedHack toggle, multiplier (- / +) and presets (0.25x - 5x), SpeedHack Audio |
| Labels | normal | FPS, CPS, Attempt, Percentage, Clock, Noclip Accuracy, Noclip Deaths, Total Clicks, Session Time, Best Run and Level Name. Tap *Edit* to change corner, size, opacity, color and font |
| Info | normal | Version, developer and Discord link |

Red tabs contain features that may get you banned. Use them at your own risk.
Safe Mode (on by default) does not save level progress or completions while Noclip, Show Hitboxes or SpeedHack is active.
Everything is off by default, and the same options are also available in the Geode mod settings.

## Install

1. Install Geode and Geometry Dash 2.2091.
2. Download `hoangphuccgd.moded.geode` from the Releases page.
3. Put it in `Geometry Dash/geode/mods` (Android: through the Geode launcher) and restart the game.

## Logs

On startup Moded writes to the Geode log:

```
Moded v1.8.0 by HoangPhuccGD loaded
Join the community: https://discord.gg/xppM27hKrt
```

When Safe Mode blocks a save you will see `Moded Safe Mode: progress not saved (<percent>%)`.

See [changelog.md](changelog.md) for the full version history.
