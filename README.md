![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![Platform](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![Loader](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# Jades🔍

**English** | [简体中文](README_zh.md) | [繁體中文（台灣）](README_zh_TW.md) | [繁體中文（香港）](README_zh_HK.md) | [日本語](README_ja.md)

**Jades🔍** is a client-side target-information HUD mod for Minecraft Bedrock Edition. Point at a block, an entity, or a container to see a compact, readable info card at the top of the screen.

Supports Minecraft Bedrock 26.60.x client, LeviLamina 26.60.13, Windows x64.

## Screenshots

| Block tooltip | Entity tooltip |
| --- | --- |
| ![Block tooltip](screenshot/img1.png) | ![Entity tooltip](screenshot/img2.png) |

| Third-party mod block | Container preview |
| --- | --- |
| ![Third-party mod block](screenshot/img3.png) | ![Chest preview](screenshot/img4.png) |

## Features

### Blocks and containers

- **Block info** — shows the name, icon, and source mod, with an optional full block ID.
- **Harvest hints** — shows the fastest tool and required tier; a red `X` appears when your held item cannot obtain drops.
- **Container preview** — check the items and counts inside chests and other containers. Empty containers show “Empty”.
- **More block details** — redstone, brewing stands, beehives, note blocks, jukeboxes, lecterns, mob spawners, item frames, crop growth, and more. Each can be toggled in settings.

### Entities

- **Entity info** — shows the name, `current/max health`, and source mod, with an optional full entity ID.
- **Name tags** — named creatures show the name tag text instead of their species name.
- **Villagers and mounts** — villager professions; speed and jump strength for horses, donkeys, mules, and llamas.
- **Pets and status** — owner, baby or leashed state, equipped armor, status effects, and more.

### Make it yours

- **Themes** — Dark, Classic, One Probe, Create, and Slim.
- **Opacity** — adjust the whole HUD, from 100% down to 20% in 10% steps.
- **Position** — drag the HUD directly on the Position page in settings; press Esc to save and exit.
- **Profiles** — four independent settings profiles; switch or reset the current one at any time.
- **Mod name translations** — Minecraft and several popular mods use localized names by default; unknown names stay unchanged.
- **Languages** — the interface, tooltip labels, and messages follow the game language: English, Simplified Chinese, Traditional Chinese (Taiwan), Traditional Chinese (Hong Kong), and Japanese.
- **Auto-hide** — hides while menus, chat input, loading screens, or containers are open, so it does not clash with the vanilla UI.

## Controls

| Default key | Action |
| --- | --- |
| NumPad `0` | Open / close settings |
| NumPad `1` | Show / hide the Jades HUD |
| NumPad `3` | View recipes (requires JEI) |
| NumPad `4` | View uses (requires JEI) |

All shortcuts can be reassigned under Settings → Keybindings.

### JEI integration

With JEI-Bedrock `0.1.0` or `0.1.1` installed, point at a block or entity and use the matching shortcut to view recipes or uses for that item. Jades opens the JEI screen and brings up your inventory automatically.

![Recipe lookup](screenshot/img5.png)

### Commands

- `/jades settings open` — open the settings screen
- `/jades settings reset` — reset the current settings profile

These commands work without cheats enabled.

## Installation

### Client

Extract `dist/jades-client-windows-x64.zip` into the game’s `mods` directory. You should get `mods/jades/jades.dll` and `mods/jades/manifest.json`. Single-player worlds and LAN worlds you host only need the client package.

### Dedicated server

Extract `dist/jades-server-windows-x64.zip` into the server’s `mods` directory. The server package provides container previews in multiplayer and contains no HUD; without it, container previews fall back to a normal block card. Players who want to see container contents in multiplayer also need the client package. Use the same mod version on both sides.

## Extension API

Other LeviLamina client mods can dynamically load the C API to append tooltip lines, replace the icon, or add a provider. See the [API documentation](docs/API_en.md).

## Credits

- [**Jade**](https://modrinth.com/mod/jade) — thank you for inspiring this project; the target-information tooltip idea comes from Jade.
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) — Bedrock native mod loader.
