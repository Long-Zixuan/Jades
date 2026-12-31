![Jades](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![Platform](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![Loader](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# Jades🔍

**English** | [简体中文](README_zh.md) | [繁體中文（台灣）](README_zh_TW.md) | [繁體中文（香港）](README_zh_HK.md) | [日本語](README_ja.md)

**Jades🔍** is a client-side target-information HUD mod for Minecraft Bedrock Edition. Point at a block, entity, or container to see a compact, readable info card at the top of the screen.

Supports Minecraft Bedrock 26.60.x, LeviLamina 26.60.13, and Windows x64.

## Screenshots

| Block tooltip | Entity tooltip |
| --- | --- |
| ![Block tooltip](screenshot/img1.png) | ![Entity tooltip](screenshot/img2.png) |

| Container preview | Dyed cauldron |
| --- | --- |
| ![Container preview](screenshot/img4.png) | ![Dyed cauldron](screenshot/img11.png) |

| Third-party mod support | Player |
| --- | --- |
| ![Third-party mod support](screenshot/img3.png) | ![Player](screenshot/img12.png) |

## Features

### Blocks and containers

- **Block info** — displays the name, icon, and source mod, with an optional full block ID.
- **Harvest hints** — shows the best tool and required tier; a red `X` appears when your held item cannot obtain drops.
- **Container preview** — see the items, counts, and durability inside chests and other containers, including some modded containers.
- **Third-party descriptions** — other mods can add their own description text to blocks, entities, and items, shown alongside the regular information in the same info card.
- **More block details** — redstone, brewing stands, beehives, note blocks, jukeboxes, lecterns, mob spawners, item frames, crop growth, composter levels, cauldron details, and more, each with its own setting.

### Entities

- **Entity info** — displays the name, current/max health, and source mod, with an optional full entity ID.
- **Name tags** — named creatures show their name tag instead of their species name.
- **Villagers and mounts** — villager professions; speed and jump strength for horses, donkeys, mules, and llamas.
- **Pets and status** — owner, baby state, leash, armor, status effects, and more.
- **Breeding and recovery timers** — shows animal breeding cooldowns and zombie villager recovery time. In multiplayer, the server must enable the matching feature.

### Make it yours

- **Themes** — Dark, Classic, One Probe, Create, and Slim.
- **Background and text opacity** — set the background opacity (80% by default) and text opacity (100% by default) independently in 10% steps. Item icons follow the text opacity.
- **Position** — drag the HUD directly on the Position page; press Esc to save and exit.
- **Profiles** — four independent settings profiles; switch or reset the current one at any time.
- **Mod name translations** — Minecraft and several popular mods use localized names by default; unknown names stay unchanged.
- **Languages** — the interface, tooltip labels, and messages follow the game language: English, Simplified Chinese, Traditional Chinese (Taiwan), Traditional Chinese (Hong Kong), and Japanese.
- **Auto-hide** — hides while menus, chat input, loading screens, or containers are open, so it does not clash with the vanilla UI.

| General settings | Plugin settings |
| --- | --- |
| ![General settings](screenshot/img9.png) | ![Plugin settings](screenshot/img10.png) |

## Multiplayer settings

Single-player worlds do not show “Multiplayer Settings”, and server-side switches do not affect single-player play. As long as a feature is enabled in your client settings, it works as usual.

When you enter multiplayer, a “Multiplayer Settings” entry appears on the settings home screen. The host and server administrators can open it and change the options; regular players see a gray, non-clickable entry.

![Multiplayer settings](screenshot/img8.png)

The page has three server-side switches:

- **Container contents preview**
- **Animal breeding cooldown display**
- **Zombie villager recovery time display**

The settings page contains only these three switches because they are the only Jades features that currently require the client to send requests to the server. More players and more frequent lookups can increase server load and affect performance, so the host and administrators can decide which features to offer based on the server’s capacity and play style. Everything else is handled locally on the client and adds no server load, so it does not need a switch here.

These switches apply to everyone on the server:

- When an administrator enables or disables a feature, all players see “XXX has been enabled/disabled by the server administrator”.
- When a player joins, disabled features are announced with “XXX has been disabled by the server administrator”; enabled features send no message.
- When the server disables a feature, the matching switch in each player’s “Plugin Settings” turns gray, changes to “Disabled by server”, and cannot be clicked. It becomes clickable again once the server re-enables the feature.
- While a feature is disabled by the server, the client does not send the matching request and the server does not answer it.
- Server settings are stored separately and never change individual players’ client settings.

| Settings home for host / administrators | Settings home for regular players |
| --- | --- |
| ![Administrator settings home](screenshot/img7.png) | ![Regular player settings home](screenshot/img6.png) |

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

> [!WARNING]
> The current version may fail to enter the game in the following two cases: 1. When playing with friends, if the host has not installed Jades, or has a different Jades version from yours. 2. If the server you play on has not installed the Jades server package, or has a different Jades server package version from yours. A new mode is planned to address both situations.

### Dedicated server

Extract `dist/jades-server-windows-x64.zip` into the server’s `mods` directory. The server package provides multiplayer container previews, breeding cooldown and zombie villager recovery timers, and the server side of Multiplayer Settings. It contains no HUD. Players still need the client package to see Jades tooltips in multiplayer. Use the same mod version on both sides.

## Feedback and bug reports

Server owners, your feedback is very welcome! If you run into a bug, a compatibility issue, or have a feature suggestion while using Jades on your server, please open an issue on [GitHub Issues](https://github.com/Long-Zixuan/Jades/issues). Including your Minecraft and LeviLamina versions, a description of the problem, reproduction steps, and any screenshots or logs will help a lot.

## Extension API

Other LeviLamina client mods can dynamically load the C API to append tooltip lines, replace the icon, or add a provider. See the [API documentation](docs/API_en.md).

## Credits

- [**Jade**](https://modrinth.com/mod/jade) — thank you for inspiring this project; the target-information tooltip idea comes from Jade.
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) — Bedrock native mod loader.
