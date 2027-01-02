# Jades Extension API

[简体中文](API.md) | **English** | [繁體中文（台灣）](API_zh_TW.md) | [繁體中文（香港）](API_zh_HK.md) | [日本語](API_ja.md) | [README](../README.md)

Other LeviLamina client mods can use the C functions exported by `jades.dll` to **replace the icon** of a Jades block/entity tooltip, **append text lines at the bottom of the card**, and expose their provider in `Numpad0 → Plugin Settings`.

The API style is inspired by the [Jade-Bedrock extension API](https://github.com/ch1-k-mc/Jade-Bedrock/blob/main/docs/API.md). It is Jades' own interface and is not compatible with Jade-Bedrock's exported symbols or data structures.

## Overview

- No link against `jades.lib` is required; the header dynamically resolves the already-loaded `jades.dll`.
- When Jades is not installed, `available()` returns false and callers can safely skip all calls.
- A provider can add text only, replace the icon only, or do both.
- Targets can be filtered by block/entity ID.
- Providers are ordered by `priority`; a smaller value appears earlier.
- Providers automatically appear as a `Third-party: <display name>` row in Plugin Settings and can be toggled at runtime.
- Text is UTF-8. Multi-line text (`\n`) is split into separate lines, and added lines always appear after built-in info lines.

## Integration

Add the `include` directory to your project's header search path:

```lua
add_includedirs("<path to jades>/include")
```

Do not add `add_links("jades")`. If your mod loader supports load dependencies, add this to your `manifest.json`:

```json
{
    "dependencies": [{ "name": "jades" }]
}
```

Then register providers in your mod's `enable()` and unregister them in `disable()`.

## Example

```cpp
#include "jades/JadesApi.h"

#include <vector>

static std::vector<uint64_t> gProviders;

static void goldAppend(jades_context* ctx, void*) {
    auto& api = jadesapi::Api::get();

    // 1) Read the current block/entity ID from the context. The pointer is valid
    // only during this callback; copy it if you need to keep it.
    char const* rawId = api.typeId(ctx);
    if (rawId == nullptr) return;
    std::string id = rawId;

    // 2) Distinguish multiple blocks matched by the same provider.
    if (api.target(ctx) != JADES_TARGET_BLOCK) return;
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

static void goldIcon(jades_context* ctx, void*) {
    jadesapi::Api::get().setIconItem(ctx, "minecraft:gold_ingot");
}

bool MyMod::enable() {
    auto& api = jadesapi::Api::get();
    if (!api.available()) return true;

    jades_provider_desc desc{};
    desc.uid                = "my_mod:gold_block";
    desc.display_name       = "My Mod: Gold Block";
    desc.target             = JADES_TARGET_BLOCK;
    desc.targets            = "minecraft:gold_block,minecraft:raw_gold_block";
    desc.priority           = 0;
    desc.enabled_by_default = 1;
    desc.append             = goldAppend;
    desc.icon               = goldIcon;

    gProviders.push_back(api.registerProvider(desc));
    return true;
}

bool MyMod::disable() {
    auto& api = jadesapi::Api::get();
    for (auto id : gProviders) api.unregisterProvider(id);
    gProviders.clear();
    return true;
}
```

## `jades_provider_desc`

Register with `jadesapi::Api::registerProvider(desc)`. The wrapper fills `struct_size` automatically and returns a non-zero `uint64_t` ID on success, or `0` on failure.

| Field | Type | Description |
| --- | --- | --- |
| `struct_size` | `uint32_t` | Structure size filled by the wrapper and validated by the DLL. When calling the C function manually, set it to `sizeof(jades_provider_desc)`. |
| `uid` | `char const*` | Required, in `namespace:path` form. Unique provider ID; `minecraft`, `jades`, `jade`, `jade_access`, and `debug` are reserved namespaces. Duplicate `uid`s are rejected. |
| `display_name` | `char const*` | Name shown in Plugin Settings. May be empty, in which case `uid` is used. |
| `target` | `int` | `JADES_TARGET_BLOCK` (0) or `JADES_TARGET_ENTITY` (1). |
| `targets` | `char const*` | Comma-separated target ID list, e.g. `minecraft:gold_block,minecraft:iron_ore`. Empty or `nullptr` matches every target of that kind. |
| `priority` | `int` | Controls display order among third-party providers; smaller values appear earlier. Default `0`. |
| `enabled_by_default` | `int` | Non-zero starts enabled; 0 starts disabled. |
| `config_icon` | `char const*` | Reserved item ID for a settings icon. The current settings list does not display icons. |
| `append` | callback | Called on the main thread; add text lines with `addLine`. |
| `icon` | callback | Called on the main thread; replace the tooltip icon with `setIconItem`. |
| `user` | `void*` | Passed back to your callbacks unchanged; can be used to distinguish providers. |

At least one of `append` and `icon` must be provided, otherwise registration fails. If several icon providers match, they are called in `priority` order; the **first provider that successfully sets the icon wins**, later `icon` callbacks are not called, but their `append` callbacks still run.

## Context functions

All calls go through `jadesapi::Api::get()`; `jades_context*` is valid only during the current callback.

| Wrapper method | Exported C function | Description |
| --- | --- | --- |
| `available()` | `jades_api_version` | Checks whether Jades is loaded and the API version is compatible. |
| `registerProvider(desc)` | `jades_register_provider` | Registers a provider and returns an ID; returns 0 on failure. |
| `unregisterProvider(id)` | `jades_unregister_provider` | Unregisters a provider; waits for running callbacks to finish before returning. |
| `target(ctx)` | `jades_ctx_target` | Current target is `JADES_TARGET_BLOCK` or `JADES_TARGET_ENTITY`. |
| `typeId(ctx)` | `jades_ctx_type_id` | Current block/entity ID, e.g. `minecraft:furnace`. |
| `position(ctx, x, y, z)` | `jades_ctx_position` | Block position; for an entity, the block it currently occupies. |
| `addLine(ctx, text)` | `jades_ctx_add_line` | Appends one UTF-8 text line at the bottom of the card. |
| `setIconItem(ctx, itemId)` | `jades_ctx_set_icon_item` | Replaces the tooltip icon with the specified item icon; invalid item IDs are ignored. |
| `setName(ctx, text)` | `jades_ctx_set_name` | Replaces the displayed target name (UTF-8). |

## Behavior and limitations

- The API supports only blocks and entities; there is no fluid target provider.
- Lines appended by third-party providers always appear after Jades' built-in lines; `priority` only orders lines among third-party providers.
- Each line is limited to 256 bytes, and a tooltip keeps at most 64 extra lines; anything beyond that is dropped.
- Text may contain `§` formatting codes (e.g. `§eGold block`); the HUD font renderer interprets them.
- Provider registration lives in memory only; the Plugin Settings toggle works in the current process, and after a restart it returns to `enabled_by_default`.
- `jades_context` and the strings/coordinates it returns are valid only during the callback; do not store raw pointers for later use.
- Do not register or unregister a provider from inside `append`/`icon`: unregister waits for running callbacks to finish and can deadlock.
- The current version has no server-data callback and no `data`/`serverConnected`-style cross-side interface; providers can only read client-accessible target information.
- Replacing the icon affects only the tooltip icon; it does not change the block/entity name, namespace, or default target resolution.
