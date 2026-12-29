![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![Platform](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![Loader](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# Jades🔍

**English** | [简体中文](README_zh.md) | [繁體中文（台灣）](README_zh_TW.md) | [繁體中文（香港）](README_zh_HK.md) | [日本語](README_ja.md)

**Jades🔍** is a client-side target-information HUD mod for Minecraft Bedrock Edition. Point at a block or an entity to show a compact info card at the top of the screen.

Inspired by [Jade](https://modrinth.com/mod/jade) — thank you to the Jade project for the inspiration.

Supports Minecraft Bedrock 26.60.x client, LeviLamina 26.60.13, Windows x64.

## Screenshots

| Block tooltip | Entity tooltip |
| --- | --- |
| ![Block tooltip](screenshot/img1.png) | ![Entity tooltip](screenshot/img2.png) |

| Third-party mod block | Chest preview |
| --- | --- |
| ![Third-party mod block](screenshot/img3.png) | ![Chest preview](screenshot/img4.png) |

## Features

- **Block info**: shows the item icon, localized name, and namespace. Beds, variant blocks, and third-party mod blocks are resolved through the game's item mapping.
- **Chest preview**: pointing at a chest or another container shows its name and contents, stack counts, and tool durability bars like the reference. A double chest shows up to 54 non-empty stacks; an empty container shows `空`. The client only sends coordinate requests and receives snapshots; it never reads the server world directly. Single-player/LAN-hosted worlds are answered by the local server bridge inside the client package, while dedicated servers need the server package.
- **Server validation**: requests must come from the connected player, match the player dimension, still aim at that container, and stay within 8 blocks; they are rate-limited per player. Only up to 54 non-empty stacks' item ID, variant, count, durability, and a custom container title are returned — no enchantments or full item NBT.
- **Settings screen**: press the `Numpad0` key to open the settings page (numpad 0 key). Mod Settings has a left category sidebar (General, Appearance, Keybindings, Danger Zone) for switching themes, opacity (100%→20%), HUD position (click Adjust, then drag with the left mouse button; Esc saves and exits), four config profiles and reset. Plugin Settings toggles blocks, entities, source mod, pet owner, health, armor, status effects, harvest tool and container preview. The screen supports search, scrolling, Back / Save & Exit, and reuses the real in-game HUD renderer for its live tooltip preview. Configuration is serialized to `mods/jades/config/jades/settings.json` and `profiles/profile0..3.json`.
- **More block info**: brewing progress/fuel, beehive honey level and bee count, note block pitch/instrument, redstone signal/open state/repeater delay/comparator output, jukebox record, lectern book/page, spawner entity, and item frame contents. Each toggle lives in Plugin Settings.
- **Villagers and mounts**: villagers show their profession (all 15 vanilla variants); horses, donkeys, mules and llamas show movement speed and jump strength. Both are toggleable in Plugin Settings.
- **Music discs**: jukeboxes read the item's actual formatted tooltip text (song/title) and show "Now playing" instead of the generic "Music Disc" item name.
- **Tooltip opacity**: Settings → Appearance → Opacity adjusts background, border, text and item icons in 10% steps, applies live and is saved automatically.
- **Localization**: settings UI, tooltip labels, and chat messages follow the game language and support English, 简体中文, 繁體中文（台灣）, 繁體中文（香港）, and 日本語. Language files live in `lang/`.
- **Themes**: Dark, Classic, One Probe, Create, and Slim.
- **Pet and entity details**: tamed animals show their owner, sitting/baby/leashed state, equipped armor pieces, and status effects with level and remaining time.
- **Tool icon and tier**: shows the fastest breaking tool with its required minimum material tier — for example, obsidian shows a diamond pickaxe. Wood, stone, iron, diamond, and netherite tools are supported, along with shears and the mace.
- **Harvest cross**: a red `X` appears only when the held item cannot obtain drops from the block. Grass, dirt, and logs can be harvested by hand, so they never get an `X`; stone gets an `X` when empty-handed, and obsidian gets an `X` with an iron pickaxe but not with a diamond pickaxe.
- **Entity info**: shows the localized name, namespace, and a unified **heart icon + `current/max health`**, such as `10/10`. Health is not displayed as a varying number of hearts.
- **Compact HUD**: near-black translucent background, thin grey border, white pixel text, and an italic blue namespace.
- **Automatic hiding**: hidden while containers, pause, chat input, loading screens, or menus are open, and when there is no target, no valid block, or the target is out of range.
- **Quick toggle**: press **NumPad 1** in game to hide or show the jades HUD. Vanilla HUD and chat stay visible.

## Toggle

The in-game toggle messages follow the selected game language:

| Input | Effect |
| --- | --- |
| Press NumPad `1` | Hide the jades HUD |
| Press NumPad `1` again | Show the jades HUD |

The HUD is visible by default. Only the key-down edge is handled, so holding the key does not flicker the HUD. The shortcut is ignored while a text box has focus.

## Recipe lookup

Press **NumPad 3** while pointing at a block or entity to open that item's recipes in JEI-Bedrock. Jades reads the current HUD target item, opens the recipe screen, and automatically opens your inventory so JEI can draw it. Requires JEI-Bedrock 0.1.0 or 0.1.1; other versions show an unsupported-version message.
![Recipe lookup](screenshot/img5.png)

## Installation

### Client

Extract `dist/jades-client-windows-x64.zip` into the game's `mods` directory. You should get `mods/jades/jades.dll` and `mods/jades/manifest.json`. The client package also contains the local integrated-server bridge, so single-player and LAN-hosted worlds need no separate server install.

### Dedicated server

Extract `dist/jades-server-windows-x64.zip` into the server's `mods` directory. You should get `mods/jades/jades.dll` and `mods/jades/manifest.json`. This package contains only container request validation and snapshot responses; it has no HUD or rendering code.

In multiplayer, players who want to see chest contents need the client package, and dedicated servers need the server package. On a server without the package, chest preview falls back to the normal block card. Use the same mod version on both sides.

## Extension API

Other LeviLamina client mods can dynamically load Jades' C API to append tooltip lines, replace the icon, and expose a provider toggle in Plugin Settings. See the [API documentation](docs/API_en.md).

## Credits

- [**Jade**](https://modrinth.com/mod/jade) — thank you for inspiring this project; the target-information tooltip idea comes from Jade.
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) — Bedrock native mod loader.
