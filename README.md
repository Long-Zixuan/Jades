![LS](https://cdn.modrinth.com/data/5vV6tCDu/images/0ab34a46d9814be15d35213f5963814f865ed50d.png)
![Platform](https://img.shields.io/badge/platform-Bedrock%20%7C%20Windows%20x64-blue)
![Loader](https://img.shields.io/badge/loader-LeviLamina%2026.60-green)

# jades

**English** | [中文](README_zh.md)

**jades** is a client-side target-information HUD mod for Minecraft Bedrock Edition. Point at a block or an entity to show a compact info card at the top of the screen.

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
- **Settings screen**: press `Numpad0` to open a Java Jade-style home screen with **Mod Settings / Plugin Settings / Done**. Mod Settings has a left category sidebar (General, Appearance, Keybindings, Danger Zone) for switching themes, opacity (100%→20%), HUD horizontal alignment (center/left/right, always at the top), four config profiles and reset. Plugin Settings toggles blocks, entities, source mod, pet owner, health, armor, status effects, harvest tool and container preview. The screen supports search, scrolling, Back / Save & Exit, and reuses the real in-game HUD renderer for its live tooltip preview. Configuration is serialized to `mods/jades/config/jades/settings.json` and `profiles/profile0..3.json`.
- **More block info**: brewing progress/fuel, beehive honey level and bee count, note block pitch/instrument, redstone signal/open state/repeater delay/comparator output, jukebox record, lectern book/page, spawner entity, and item frame contents. Each toggle lives in Plugin Settings.
- **Villagers and mounts**: villagers show their profession (all 15 vanilla variants); horses, donkeys, mules and llamas show movement speed and jump strength. Both are toggleable in Plugin Settings.
- **Music discs**: jukeboxes read the item's actual formatted tooltip text (song/title) and show "Now playing" instead of the generic "Music Disc" item name.
- **Tooltip opacity**: Settings → Appearance → Opacity adjusts background, border, text and item icons in 10% steps, applies live and is saved automatically.
- **Themes**: Dark, Classic, One Probe, Create, and Slim are built in and drawn entirely in code; no third-party art assets are copied.
- **Pet and entity details**: tamed animals show their owner, sitting/baby/leashed state, equipped armor pieces, and status effects with level and remaining time.
- **Tool icon and tier**: shows the fastest breaking tool with its required minimum material tier — for example, obsidian shows a diamond pickaxe. Wood, stone, iron, diamond, and netherite tools are supported, along with shears and the mace.
- **Harvest cross**: a red `X` appears only when the held item cannot obtain drops from the block. Grass, dirt, and logs can be harvested by hand, so they never get an `X`; stone gets an `X` when empty-handed, and obsidian gets an `X` with an iron pickaxe but not with a diamond pickaxe.
- **Entity info**: shows the localized name, namespace, and a unified **heart icon + `current/max health`**, such as `10/10`. Health is not displayed as a varying number of hearts.
- **Compact HUD**: near-black translucent background, thin grey border, white pixel text, and an italic blue namespace.
- **Automatic hiding**: hidden while containers, pause, chat input, loading screens, or menus are open, and when there is no target, no valid block, or the target is out of range.
- **Quick toggle**: press **NumPad 1** in game to hide or show the jades HUD. Vanilla HUD and chat stay visible.

## Toggle

The in-game toggle messages are currently Chinese:

| Input | Effect |
| --- | --- |
| Press NumPad `1` | Hide the jades HUD |
| Press NumPad `1` again | Show the jades HUD |

The HUD is visible by default. Only the key-down edge is handled, so holding the key does not flicker the HUD. The shortcut is ignored while a text box has focus.

## Installation

### Client

Extract `dist/jades-client-windows-x64.zip` into the game's `mods` directory. You should get `mods/jades/jades.dll` and `mods/jades/manifest.json`. The client package also contains the local integrated-server bridge, so single-player and LAN-hosted worlds need no separate server install.

### Dedicated server

Extract `dist/jades-server-windows-x64.zip` into the server's `mods` directory. You should get `mods/jades/jades.dll` and `mods/jades/manifest.json`. This package contains only container request validation and snapshot responses; it has no HUD or rendering code.

In multiplayer, players who want to see chest contents need the client package, and dedicated servers need the server package. On a server without the package, chest preview falls back to the normal block card. Use the same mod version on both sides.

## Extension API

Other LeviLamina client mods can dynamically load the C API exported by `jades.dll` to **append text lines at the bottom** of a block/entity tooltip, **replace its main icon**, and show their provider in `Numpad0 → Plugin Settings`. The style follows the [Jade-Bedrock API](https://github.com/ch1-k-mc/Jade-Bedrock/blob/main/docs/API.md), but it is a separate ABI and is not compatible with Jade-Bedrock symbols or structs. Full Chinese reference: [docs/API.md](docs/API.md).

### Integration

Public header: [include/jades/JadesApi.h](include/jades/JadesApi.h). No `jades.lib` is needed: `jadesapi::Api` resolves the exports at runtime with `GetModuleHandleW(L"jades.dll")` and `GetProcAddress`. If Jades is absent or incompatible, `available()` returns `false` and callers can skip safely.

```lua
-- xmake.lua: only add the include path
add_includedirs("<path to jades>/include")
```

If your loader supports load-order dependencies, add this to your mod `manifest.json`:

```json
{ "dependencies": [{ "name": "jades" }] }
```

### Example

```cpp
#include "jades/JadesApi.h"

std::vector<uint64_t> gProviders;

void appendGold(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // Read the current block/entity ID from the context; the pointer is valid
    // only during this callback, so copy it if it must outlive the callback.
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // Distinguish the blocks matched by this provider.
    if (id == "minecraft:gold_block") {
        api.addLine(ctx, "Gold block");
    } else if (id == "minecraft:raw_gold_block") {
        api.addLine(ctx, "Raw gold block");
    } else {
        return;
    }

    int x = 0, y = 0, z = 0;
    api.position(ctx, x, y, z);
    api.addLine(ctx, "at " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z));
}

void iconGold(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc d{};
    d.uid                = "my_mod:gold_block";
    d.display_name       = "My Mod: Gold Block";
    d.target             = JADES_TARGET_BLOCK;              // or JADES_TARGET_ENTITY
    d.targets            = "minecraft:gold_block,minecraft:raw_gold_block"; // empty/NULL = all
    d.priority           = 0;                               // smaller = earlier
    d.enabled_by_default = 1;
    d.append             = appendGold;
    d.icon               = iconGold;
    gProviders.push_back(api.registerProvider(d));
    return true;
}

bool MyMod::disable() {
    auto& api = jadesapi::Api::get();
    for (auto id : gProviders) api.unregisterProvider(id);
    gProviders.clear();
    return true;
}
```

### `jades_provider_desc`

| Field | Meaning |
| --- | --- |
| `uid` | Required `namespace:path`. Unique provider ID; `minecraft`, `jades`, `jade`, `jade_access`, `debug` are reserved namespaces. Duplicate UIDs are rejected. |
| `display_name` | Name shown in Plugin Settings; falls back to `uid`. |
| `target` | `JADES_TARGET_BLOCK` (0) or `JADES_TARGET_ENTITY` (1). |
| `targets` | Comma-separated block/entity IDs; empty or `NULL` matches every target of that kind. |
| `priority` | Ordering offset among third-party providers; smaller is earlier. |
| `enabled_by_default` | Non-zero to start enabled; the settings page shows a `Third-party: <name>` toggle. |
| `config_icon` | Reserved item ID for a settings icon; not displayed in the current version. |
| `append` | Main-thread callback; add lines with `addLine`. |
| `icon` | Main-thread callback; replace the icon with `setIconItem`. |
| `user` | User pointer passed back to your callbacks. |

At least one of `append` and `icon` is required, otherwise registration returns 0. If several icon providers match, they are called in `priority` order and the **first successful icon wins**.

### Context functions (wrapped by `jadesapi::Api`)

| Method | Exported symbol | Purpose |
| --- | --- | --- |
| `available()` | `jades_api_version` | Check that Jades is loaded and the API version is compatible. |
| `registerProvider(desc)` | `jades_register_provider` | Register a provider; returns a non-zero ID on success. |
| `unregisterProvider(id)` | `jades_unregister_provider` | Unregister; waits for active callbacks to finish. |
| `target(ctx)` | `jades_ctx_target` | Current target kind. |
| `typeId(ctx)` | `jades_ctx_type_id` | Current block/entity ID, e.g. `minecraft:furnace`. |
| `position(ctx, x, y, z)` | `jades_ctx_position` | Block position (for an entity, the block it occupies). |
| `addLine(ctx, text)` | `jades_ctx_add_line` | Append a UTF-8 line at the bottom; supports `\n` splitting and `§` formatting codes. |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | Replace the tooltip icon; invalid item IDs are ignored. |

### Rules and limitations

- Block and entity targets only; there are no fluid providers or server-data callbacks.
- Third-party lines always come after built-in lines; `priority` only orders third-party providers.
- A line is capped at 256 bytes and a tooltip keeps at most 64 extra lines.
- `jades_context` and returned strings are valid only for the current callback; do not store raw pointers.
- Do not register or unregister a provider from inside `append`/`icon`: unregistering waits for running callbacks and can deadlock.
- Provider toggles are runtime-only and reset to `enabled_by_default` after a restart.
- Replacing the icon does not change the target name, namespace, or built-in provider data.

## Credits

- [**Jade**](https://modrinth.com/mod/jade) — thank you for inspiring this project; the target-information tooltip idea comes from Jade.
- [**LeviLamina**](https://github.com/LiteLDev/LeviLamina) — Bedrock native mod loader.
