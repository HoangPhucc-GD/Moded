# Moded

<p align="center"><img src="logo.png" width="160" alt="Moded logo"></p>

All-in-one QoL and mega-hack toolkit for **Geometry Dash**, built with [Geode](https://geode-sdk.org).

- Developer: **HoangPhuccGD**
- GitHub: [Hoangphucc-GD](https://github.com/Hoangphucc-GD)
- Discord: https://discord.gg/xppM27hKrt
- Target: Geometry Dash 2.2091, Geode 6.1.0+ (Windows, Android 32/64-bit)

## Features

| Feature | Category | Description |
|---|---|---|
| Noclip | Mega hack | Survive hazards and collisions. Self-destruct objects still kill you. |
| Speedhack | Mega hack | Game speed multiplier (0.1x - 10x). |
| Show Hitboxes | Mega hack | Draws player and object hitboxes during gameplay. |
| Unlock All Icons & Colors | QoL | Every icon and color becomes selectable. |
| Moded Panel | QoL | Floating round button that opens a panel with tabs (Level, Speed, Icons, Info) and checkboxes for every feature. |
| Safe Mode | QoL / Safety | Level progress is not saved while Noclip or Speedhack is active. On by default. |

All options live in the mod settings and everything is off by default (except Safe Mode).

## Install

1. Install Geode and Geometry Dash 2.2091.
2. Download `hoangphuccgd.moded.geode` from the [Actions artifacts](../../actions) or Releases.
3. Put it in `Geometry Dash/geode/mods` (Android: through the Geode launcher) and restart the game.

## Build

Local build (needs the Geode SDK + CLI):

```
geode build
```

Or just push to GitHub - the included workflow builds Windows, macOS, Android and iOS automatically.

## Logs

On startup Moded writes to the Geode log:

```
Moded v1.2.1 by HoangPhuccGD loaded
Join the community: https://discord.gg/xppM27hKrt
```

When Safe Mode blocks a save you will see `Moded Safe Mode: progress not saved (<percent>%)`.

See [changelog.md](changelog.md) for the full version history.
