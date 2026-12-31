#include "game/TargetInfo.h"
#include "game/ItemStackUtil.h"
#include "client/ContainerPreview.h"
#include "client/BreedingPreview.h"
#include "api/JadesProvider.h"
#include "i18n/Language.h"
#include "config/Settings.h"

#include "ll/api/mod/NativeMod.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/world/actor/Actor.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/ActorCategory.h"
#include "mc/deps/shared_types/legacy/actor/ArmorSlot.h"
#include "mc/world/effect/MobEffect.h"
#include "mc/world/effect/MobEffectInstance.h"
#include "mc/world/level/BlockSource.h"
#include "mc/safety/RedactableString.h"
#include "mc/world/level/Level.h"
#include "mc/world/attribute/SharedAttributes.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"
#include "mc/world/level/block/CauldronLiquidType.h"
#include "mc/world/level/block/VanillaStates.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/level/block/actor/BeehiveBlockActor.h"
#include "mc/world/level/block/actor/BrewingStandBlockActor.h"
#include "mc/world/level/block/actor/CauldronBlockActor.h"
#include "mc/world/level/block/actor/ComparatorBlockActor.h"
#include "mc/world/level/block/actor/ItemFrameBlockActor.h"
#include "mc/world/level/block/actor/JukeboxBlockActor.h"
#include "mc/world/level/block/actor/LecternBlockActor.h"
#include "mc/world/level/block/actor/MobSpawnerBlockActor.h"
#include "mc/world/level/block/actor/NoteBlockActor.h"
#include "mc/world/level/BaseMobSpawner.h"
#include "mc/deps/shared_types/v1_26_20/block/NoteBlockInstrument.h"
#include "mc/world/level/material/Material.h"
#include "mc/deps/shared_types/v1_26_20/block/MaterialType.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemInstance.h"
#include "mc/world/phys/HitResult.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


namespace jades {

namespace {

constexpr std::array<std::string_view, 7> kToolNames{
    "tool.pickaxe",
    "tool.axe",
    "tool.shovel",
    "tool.hoe",
    "tool.shears",
    "tool.sword",
    "tool.mace",
};

constexpr size_t toolIndex(ToolIcon icon) noexcept {
    return static_cast<size_t>(icon) - 1;
}

std::string toLowerAscii(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return value;
}

bool isAsciiAlnum(char c) {
    unsigned char const u = static_cast<unsigned char>(c);
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9');
}

bool hasWord(std::string const& haystack, std::string_view word) {
    size_t pos = 0;
    while ((pos = haystack.find(word, pos)) != std::string::npos) {
        bool const leftOk  = pos == 0 || !isAsciiAlnum(haystack[pos - 1]);
        bool const rightOk = pos + word.size() >= haystack.size() || !isAsciiAlnum(haystack[pos + word.size()]);
        if (leftOk && rightOk) {
            return true;
        }
        pos += word.size();
    }
    return false;
}

std::string cleanText(std::string text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        unsigned char const c = static_cast<unsigned char>(text[i]);
        // Bedrock formatting codes are UTF-8 for U+00A7 followed by one
        // selector character. The custom font renderer draws them literally.
        if (c == 0xC2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA7) {
            i += 3;
            continue;
        }
        if (c == '\n' || c == '\r' || c == '\t') {
            out.push_back(' ');
            ++i;
            continue;
        }
        out.push_back(static_cast<char>(c));
        ++i;
    }

    auto const first = out.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }
    auto const last = out.find_last_not_of(' ');
    return out.substr(first, last - first + 1);
}

bool looksLikeTranslationKey(std::string const& text) {
    return text.starts_with("tile.") || text.starts_with("block.") || text.starts_with("item.")
        || text.starts_with("entity.");
}

std::string translateGameKey(std::string const& key) {
    if (key.empty()) {
        return {};
    }
    try {
        auto loc = getI18n().getCurrentLanguage();
        std::string translated = getI18n().get(key, std::vector<std::string>{}, loc);
        if (translated.empty() || translated == key) {
            return {};
        }
        return cleanText(std::move(translated));
    } catch (...) {
        return {};
    }
}

std::string humanizeIdentifier(std::string const& id) {
    std::string value = id;
    if (auto const colon = value.rfind(':'); colon != std::string::npos) {
        value.erase(0, colon + 1);
    }

    std::string out;
    out.reserve(value.size());
    bool startOfWord = true;
    for (char const c : value) {
        bool const separator = c == '_' || c == '-' || c == '.' || c == '/';
        if (separator) {
            if (!out.empty() && out.back() != ' ') {
                out.push_back(' ');
            }
            startOfWord = true;
            continue;
        }
        char const ch = startOfWord && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        out.push_back(ch);
        startOfWord = false;
    }
    return out.empty() ? value : out;
}

std::string namespaceOf(std::string const& id) {
    auto const colon = id.find(':');
    if (colon == std::string::npos || colon == 0) {
        return i18n::tr("common.unknown");
    }
    return id.substr(0, colon);
}

std::optional<ToolIcon> classifyToolText(std::string const& text) {
    std::string const haystack = toLowerAscii(text);

    // Boundaries keep "axe" from matching "pickaxe" and "mace" from matching
    // item names such as "furnace".
    if (hasWord(haystack, "pickaxe")) return ToolIcon::Pickaxe;
    if (hasWord(haystack, "shears")) return ToolIcon::Shears;
    if (hasWord(haystack, "shovel") || hasWord(haystack, "spade")) return ToolIcon::Shovel;
    if (hasWord(haystack, "hoe")) return ToolIcon::Hoe;
    if (hasWord(haystack, "sword")) return ToolIcon::Sword;
    if (hasWord(haystack, "mace")) return ToolIcon::Mace;
    if (hasWord(haystack, "axe")) return ToolIcon::Axe;
    return std::nullopt;
}

ToolIcon fallbackToolByMaterial(Block const& block) {
    using MaterialType = SharedTypes::v1_26_20::MaterialType;

    switch (block.getMaterial().mType) {
    case MaterialType::Dirt:
        return ToolIcon::Shovel;
    case MaterialType::Wood:
        return ToolIcon::Axe;
    case MaterialType::Metal:
    case MaterialType::Grate:
    case MaterialType::StoneDecoration:
    case MaterialType::Ice:
        return ToolIcon::Pickaxe;
    case MaterialType::Leaves:
        return ToolIcon::Shears;
    default:
        return ToolIcon::None;
    }
}

constexpr std::array<std::array<std::string_view, 5>, 5> kTieredToolItems{{
    {
        "minecraft:wooden_pickaxe",
        "minecraft:stone_pickaxe",
        "minecraft:iron_pickaxe",
        "minecraft:diamond_pickaxe",
        "minecraft:netherite_pickaxe",
    },
    {
        "minecraft:wooden_axe",
        "minecraft:stone_axe",
        "minecraft:iron_axe",
        "minecraft:diamond_axe",
        "minecraft:netherite_axe",
    },
    {
        "minecraft:wooden_shovel",
        "minecraft:stone_shovel",
        "minecraft:iron_shovel",
        "minecraft:diamond_shovel",
        "minecraft:netherite_shovel",
    },
    {
        "minecraft:wooden_hoe",
        "minecraft:stone_hoe",
        "minecraft:iron_hoe",
        "minecraft:diamond_hoe",
        "minecraft:netherite_hoe",
    },
    {
        "minecraft:wooden_sword",
        "minecraft:stone_sword",
        "minecraft:iron_sword",
        "minecraft:diamond_sword",
        "minecraft:netherite_sword",
    },
}};

std::string_view iconItemForTool(ToolIcon icon, int tier) {
    int const clampedTier = std::clamp(tier, 0, 4);
    switch (icon) {
    case ToolIcon::Pickaxe:
        return kTieredToolItems[0][static_cast<size_t>(clampedTier)];
    case ToolIcon::Axe:
        return kTieredToolItems[1][static_cast<size_t>(clampedTier)];
    case ToolIcon::Shovel:
        return kTieredToolItems[2][static_cast<size_t>(clampedTier)];
    case ToolIcon::Hoe:
        return kTieredToolItems[3][static_cast<size_t>(clampedTier)];
    case ToolIcon::Shears:
        return "minecraft:shears";
    case ToolIcon::Sword:
        return kTieredToolItems[4][static_cast<size_t>(clampedTier)];
    case ToolIcon::Mace:
        return "minecraft:mace";
    default:
        return {};
    }
}

int heldToolTier(ItemStack const& stack) {
    if (stack.isNull() || !stack.mItem) {
        return -1;
    }

    // Prefer the stable vanilla item ids so the tier numbers are independent
    // of any SDK enum/level convention.
    std::string const id = toLowerAscii(stack.getTypeName());
    if (id.find("netherite_") != std::string::npos) return 4;
    if (id.find("diamond_") != std::string::npos) return 3;
    if (id.find("iron_") != std::string::npos) return 2;
    if (id.find("stone_") != std::string::npos) return 1;
    if (id.find("wooden_") != std::string::npos || id.find("golden_") != std::string::npos) {
        return 0;
    }

    // Unknown/custom tools stay at the wooden floor. Do not RTTI-cast game
    // objects here: modded items can lack RTTI and MSVC then raises
    // "Access violation - no RTTI data!" inside the render callback.
    return 0;
}

int requiredToolTier(Block const& block) {
    // Bedrock's vanilla block tags encode "X tier or better" requirements.
    // `diamond_tier_destructible` therefore maps to obsidian's diamond pickaxe
    // floor, not to whatever tier the player happens to be holding.
    try {
        if (block.hasTag(HashedString("minecraft:netherite_tier_destructible"))) return 4;
        if (block.hasTag(HashedString("minecraft:diamond_tier_destructible"))) return 3;
        if (block.hasTag(HashedString("minecraft:iron_tier_destructible"))) return 2;
        if (block.hasTag(HashedString("minecraft:stone_tier_destructible"))) return 1;
    } catch (...) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            if (auto mod = ll::mod::NativeMod::current()) {
                mod->getLogger().warn("[jades] block tier tag lookup failed; using fallback");
            }
        }
    }
    return 0;
}

struct ToolProbe {
    ToolIcon         icon;
    std::string_view itemId;
};

// Highest-tier representatives make item-specific speed entries (which may be
// tier-gated) select the maximum speed for each tool family. The icon shown to
// the user is a separate wooden item id from iconItemForTool().
constexpr std::array<ToolProbe, 7> kToolProbes{{
    {ToolIcon::Pickaxe, "minecraft:netherite_pickaxe"},
    {ToolIcon::Axe, "minecraft:netherite_axe"},
    {ToolIcon::Shovel, "minecraft:netherite_shovel"},
    {ToolIcon::Hoe, "minecraft:netherite_hoe"},
    {ToolIcon::Shears, "minecraft:shears"},
    {ToolIcon::Sword, "minecraft:netherite_sword"},
    {ToolIcon::Mace, "minecraft:mace"},
}};

float probeDestroySpeed(Block const& block, std::string_view itemId) {
    if (itemId.empty()) {
        return 0.0f;
    }
    ItemStack stack{};
    stack.reinit(itemId, 1, 0);
    if (stack.isNull()) {
        return 0.0f;
    }
    clearPickupAnimation(stack);
    float const speed = block.getDestroySpeed(stack);
    return std::isfinite(speed) ? speed : 0.0f;
}

struct ToolRequirement {
    std::string label;
    ToolIcon    icon       = ToolIcon::None;
    bool        canHarvest = true;
    int         tier       = 0;
};

ToolRequirement toolRequirementOf(Block const& block, ItemStack const* heldItem) {
    auto const& blockType = block.getBlockType();
    auto const  heldKind  = heldItem != nullptr && !heldItem->isNull()
                              ? classifyToolText(heldItem->getTypeName())
                              : std::nullopt;
    int const heldTier = heldItem != nullptr && !heldItem->isNull() ? heldToolTier(*heldItem) : -1;

    // Ask the game's actual block logic instead of decoding ItemDescriptor
    // tags from the mining component. This works for vanilla C++ blocks whose
    // data-driven item_specific_speeds list is empty or not materialized in the
    // client-visible descriptor (stone used to fall through as "?").
    ItemStack const empty{};
    float const     handSpeed = block.getDestroySpeed(empty);
    float           bestSpeed = std::isfinite(handSpeed) ? handSpeed : 0.0f;
    ToolIcon        bestIcon  = ToolIcon::None;

    for (auto const& probe : kToolProbes) {
        float const speed = probeDestroySpeed(block, probe.itemId);
        // A positive speed AND a speed-up over the empty hand identifies the
        // preferred tool. Compare groups explicitly below rather than picking
        // a tool from material guesses.
        if (speed > 0.0f && speed > bestSpeed + 1e-4f) {
            bestSpeed = speed;
            bestIcon  = probe.icon;
        }
    }

    // Fallback only when probing yields nothing. In particular, vanilla stone
    // has no data-driven item-specific-speed entry on some code paths; a block
    // that explicitly requires a correct tool and exposes no tool type falls
    // back to the common pickaxe family instead of rendering "?".
    if (bestIcon == ToolIcon::None) {
        bestIcon = fallbackToolByMaterial(block);
        if (bestIcon == ToolIcon::None && blockType.mRequiresCorrectToolForDrops) {
            bestIcon = ToolIcon::Pickaxe;
        }
    }

    int tierFloor = requiredToolTier(block);
    bool const tieredIcon = bestIcon == ToolIcon::Pickaxe || bestIcon == ToolIcon::Axe
                         || bestIcon == ToolIcon::Shovel || bestIcon == ToolIcon::Hoe
                         || bestIcon == ToolIcon::Sword;
    if (tierFloor == 0 && blockType.mRequiresCorrectToolForDrops && tieredIcon) {
        // Custom blocks may express their harvest level only through mining
        // speeds instead of the vanilla tier tags.
        for (int tier = 0; tier <= 4; ++tier) {
            if (probeDestroySpeed(block, iconItemForTool(bestIcon, tier)) > 0.0f) {
                tierFloor = tier;
                break;
            }
        }
    }

    bool canHarvest = true;
    if (blockType.mRequiresCorrectToolForDrops) {
        // Red X means "cannot obtain drops with the held item", not "slower
        // than the recommended tool". Grass, dirt and wood do not require a
        // correct tool for drops: bare hands are valid, so they never get X.
        float heldSpeed = 0.0f;
        if (heldItem != nullptr && !heldItem->isNull()) {
            heldSpeed = block.getDestroySpeed(*heldItem);
            if (!std::isfinite(heldSpeed)) {
                heldSpeed = 0.0f;
            }
        }
        bool const typeMatches = bestIcon != ToolIcon::None
                                   ? (heldKind && *heldKind == bestIcon)
                                   : (heldSpeed > 0.0f);
        bool const ignoresTier = bestIcon == ToolIcon::None || bestIcon == ToolIcon::Shears
                              || bestIcon == ToolIcon::Mace;
        bool const tierMatches = ignoresTier || heldTier >= tierFloor;
        canHarvest = heldItem != nullptr && !heldItem->isNull() && heldSpeed > 0.0f && typeMatches
                  && tierMatches;
    }

    std::string label = bestIcon != ToolIcon::None
                          ? i18n::tr(kToolNames[toolIndex(bestIcon)])
                          : i18n::tr("tool.any");
    return {std::move(label), bestIcon, canHarvest, tierFloor};
}

std::optional<std::string> thirdPartyLinkedItemId(Block const& block) {
    std::string const blockId = block.getTypeName();
    auto const        colon   = blockId.find(':');
    if (colon == std::string::npos || blockId.substr(0, colon) == "minecraft") {
        return std::nullopt;
    }
    std::string_view const suffix = "_block";
    if (!std::string_view(blockId).ends_with(suffix)) {
        return std::nullopt;
    }
    std::string candidate = blockId;
    candidate.resize(candidate.size() - suffix.size());
    if (candidate.size() <= colon + 1) {
        return std::nullopt;
    }
    return candidate;
}

ItemStack makeBlockIconStack(Block const& block, BlockSource& region, BlockPos const& pos) {
    ItemStack stack{};
    int       auxValue = 0;

    // Bed and data-driven/custom blocks do not always map back to an item via
    // ItemStack::reinit(block). The game's own pick-block conversion resolves
    // the real item id and aux value for those blocks.
    try {
        ItemInstance instance = block.asItemInstance(region, pos, false);
        if (!instance.isNull()) {
            auxValue = instance.getAuxValue();
            std::string itemType = instance.getTypeName();
            if (!itemType.empty()) {
                stack.reinit(itemType, 1, auxValue);
            }
        }
    } catch (std::exception const& error) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            if (auto mod = ll::mod::NativeMod::current()) {
                mod->getLogger().warn("[jades] block item mapping failed for {}: {}", block.getTypeName(), error.what());
            }
        }
    } catch (...) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            if (auto mod = ll::mod::NativeMod::current()) {
                mod->getLogger().warn("[jades] block item mapping failed for {} (unknown exception)", block.getTypeName());
            }
        }
    }
    // Data-driven mod blocks often have a separate inventory item with a
    // different id. For example Sophisticated Backpacks' placed
    // `netherite_backpack_block` corresponds to item `netherite_backpack`.
    // asItemInstance can return the automatic block item instead, which has no
    // item-atlas icon and renders as an untinted/white silhouette in the HUD.
    // Prefer the real linked item when the conventional `_block` suffix exists.
    if (auto linkedId = thirdPartyLinkedItemId(block)) {
        ItemStack linked{};
        linked.reinit(*linkedId, 1, auxValue);
        if (!linked.isNull() && linked.mItem) {
            stack = std::move(linked);
        }
    }

    if (stack.isNull()) {
        stack.reinit(block.getTypeName(), 1, 0);
    }
    if (stack.isNull()) {
        stack.reinit(block, 1);
    }
    clearPickupAnimation(stack);
    return stack;
}

// Container inventory snapshots are produced exclusively by the server bridge
// and received through net/ContainerProtocol.h. The client never reads a
// server Level, server Dimension, or server Container here.

std::string localizedBlockName(Block const& block, ItemStack const& iconStack, bool hasIcon) {
    std::string name;
    if (hasIcon) {
        name = cleanText(iconStack.getHoverName());
        if (name.empty() || looksLikeTranslationKey(name)) {
            std::string const translated = translateGameKey(name);
            if (!translated.empty()) {
                name = translated;
            }
        }
    }
    if (name.empty() || looksLikeTranslationKey(name)) {
        name = translateGameKey(block.getDescriptionId());
    }
    if (name.empty() || looksLikeTranslationKey(name)) {
        name = humanizeIdentifier(block.getTypeName());
    }
    return name;
}

std::string localizedActorName(Actor const& actor, std::string const& typeName) {
    // A name tag replaces the species name entirely. Bedrock returns an empty
    // tag for unnamed entities, so a non-empty cleaned tag is the custom name.
    if (std::string customName = cleanText(actor.getNameTag()); !customName.empty()) {
        return customName;
    }

    std::string name = cleanText(actor.getEntityLocNameString());
    if (name.empty() || looksLikeTranslationKey(name)) {
        name = translateGameKey(name);
    }
    if (name.empty() || looksLikeTranslationKey(name)) {
        std::string shortName = typeName;
        if (auto const colon = shortName.find(':'); colon != std::string::npos) {
            shortName.erase(0, colon + 1);
        }
        name = translateGameKey("entity." + shortName + ".name");
    }
    if (name.empty() || looksLikeTranslationKey(name)) {
        name = cleanText(actor.getNameTag());
    }
    if (name.empty() || looksLikeTranslationKey(name)) {
        name = humanizeIdentifier(typeName);
    }
    return name;
}


bool isAvatarEasterEggTarget(Actor const& actor, std::string const& typeName) {
    if (typeName == "minecraft:player" || actor.isPlayer()) {
        try {
            if (auto const* player = static_cast<Player const*>(&actor)) {
                std::string actualName = cleanText(player->mName.get());
                if (!actualName.empty()) return actualName == "LagingWarior";
            }
        } catch (...) {
        }
        return cleanText(actor.getNameTag()) == "LagingWarior";
    }
    if (typeName == "minecraft:villager" || typeName == "minecraft:villager_v2") {
        return cleanText(actor.getNameTag()) == "LoongLy";
    }
    return false;
}

std::string romanEffectLevel(int amplifier) {
    static constexpr std::array<std::string_view, 10> kRoman{
        "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X",
    };
    int const level = std::clamp(amplifier + 1, 1, static_cast<int>(kRoman.size()));
    return std::string(kRoman[static_cast<std::size_t>(level - 1)]);
}

std::string effectDisplayName(std::uint32_t effectId) {
    std::string name;
    try {
        name = cleanText(MobEffect::getNameById(effectId));
    } catch (...) {
        return i18n::format("effect.unknown", {std::to_string(effectId)});
    }
    if (name.empty()) {
        return i18n::format("effect.unknown", {std::to_string(effectId)});
    }
    if (looksLikeTranslationKey(name)) {
        std::string translated = translateGameKey(name);
        if (!translated.empty()) {
            return translated;
        }
    }
    std::string lower = toLowerAscii(name);
    // getNameById may return an identifier such as "speed" or "minecraft:speed".
    for (std::string const& prefix : {"potion.", "effect.", "minecraft:"}) {
        if (lower.starts_with(prefix)) {
            lower.erase(0, prefix.size());
            break;
        }
    }
    for (std::string const& key : {std::string("potion.") + lower, std::string("effect.") + lower}) {
        std::string translated = translateGameKey(key);
        if (!translated.empty()) {
            return translated;
        }
    }
    return name;
}

std::string formatEffectDuration(int ticks) {
    if (ticks < 0) {
        return "∞";
    }
    int seconds = ticks / 20;
    int const minutes = seconds / 60;
    seconds %= 60;
    char buffer[32]{};
    if (minutes > 0) {
        std::snprintf(buffer, sizeof(buffer), "%d:%02d", minutes, seconds);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%d:%02d", 0, seconds);
    }
    return buffer;
}


std::string discTitleFromType(std::string id) {
    if (auto colon = id.find(':'); colon != std::string::npos) id.erase(0, colon + 1);
    for (std::string const& prefix : {"music_disc_", "record_", "music_disc.", "record."}) {
        if (id.starts_with(prefix)) {
            id.erase(0, prefix.size());
            break;
        }
    }
    return humanizeIdentifier(id);
}

std::string getMusicDiscTitle(ItemStack const& record, BlockSource& region) {
    std::string generic = cleanText(record.getHoverName());
    std::string chosen;
    try {
        if (record.mItem) {
            Bedrock::Safety::RedactableString hover{std::string{}};
            record.mItem->appendFormattedHovertext(record, region.getLevel(), hover, false);
            std::string raw = hover.mUnredactedString;
            std::string part;
            auto consider = [&](std::string const& text) {
                std::string const line = cleanText(text);
                if (line.empty()) return;
                if (line == generic) return;
                if (!chosen.empty()) chosen += " · ";
                chosen += line;
            };
            for (size_t i = 0; i < raw.size(); ++i) {
                char const c = raw[i];
                if (c == '\n') { consider(part); part.clear(); }
                else if (c != '\r') part.push_back(c);
            }
            consider(part);
        }
    } catch (...) {
    }
    if (chosen.empty()) chosen = discTitleFromType(record.getTypeName());
    return chosen;
}

void appendEntityExtras(TargetInfo& info, Actor& actor) {
    auto const& cfg = config::settingsConst();

    try {
        if (cfg.showOwner && actor.isTame()) {
            if (Player* owner = actor.getPlayerOwner()) {
                std::string name = cleanText(owner->getNameTag());
                if (name.empty()) {
                    name = cleanText(owner->getRealName());
                }
                if (!name.empty()) {
                    info.ownerName = name;
                    info.extraLines.push_back(InfoLine{i18n::format("hud.owner", {name})});
                }
            } else if (Mob* owner = actor.getOwner()) {
                std::string name = cleanText(owner->getNameTag());
                if (name.empty()) {
                    name = localizedActorName(*owner, owner->getTypeName());
                }
                if (!name.empty()) {
                    info.ownerName = name;
                    info.extraLines.push_back(InfoLine{i18n::format("hud.owner", {name})});
                }
            }
            if (info.ownerName.empty()) {
                info.extraLines.push_back(InfoLine{i18n::tr("hud.tamed")});
            }
            if (actor.isSitting()) {
                info.extraLines.push_back(InfoLine{i18n::tr("hud.sitting")});
            }
        }
        if (actor.isBaby()) {
            info.extraLines.push_back(InfoLine{i18n::tr("hud.baby")});
        }
        if (actor.isLeashed()) {
            info.extraLines.push_back(InfoLine{i18n::tr("hud.leashed")});
        }
    } catch (...) {
    }

    if (!actor.hasCategory(ActorCategory::Mob)) {
        return;
    }

    try {
        if (cfg.showArmor) {
            int pieces = 0;
            for (auto slot : {
                     SharedTypes::Legacy::ArmorSlot::Head,
                     SharedTypes::Legacy::ArmorSlot::Torso,
                     SharedTypes::Legacy::ArmorSlot::Legs,
                     SharedTypes::Legacy::ArmorSlot::Feet,
                 }) {
                auto const& armor = actor.getArmor(slot);
                if (!armor.isNull() && armor.mItem) {
                    ++pieces;
                }
            }
            if (pieces > 0) {
                info.extraLines.push_back(InfoLine{i18n::format("hud.armorPieces", {std::to_string(pieces)})});
            }
        }
        if (cfg.showEffects && actor.hasAnyEffects()) {
            auto const& effects = actor.getAllEffects();
            int shown = 0;
            for (auto const& effect : effects) {
                if (shown >= 5) break;
                std::string line = effectDisplayName(effect.mId) + " " + romanEffectLevel(effect.mAmplifier);
                int const ticks = effect.mDuration.get().mValue;
                if (ticks >= 0) {
                    line += "  " + formatEffectDuration(ticks);
                }
                info.extraLines.push_back(InfoLine{std::move(line)});
                ++shown;
            }
            if (effects.size() > static_cast<std::size_t>(shown)) {
                info.extraLines.push_back(InfoLine{i18n::format("hud.moreEffects", {std::to_string(effects.size() - shown)})});
            }
        }
    } catch (...) {
    }

    try {
        if (cfg.showVillager && (info.typeId == "minecraft:villager" || info.typeId == "minecraft:villager_v2")) {
            static constexpr std::array<std::string_view, 15> kProfessions{
                "profession.0", "profession.1", "profession.2", "profession.3", "profession.4",
                "profession.5", "profession.6", "profession.7", "profession.8", "profession.9",
                "profession.10", "profession.11", "profession.12", "profession.13", "profession.14",
            };
            int const variant = actor.getVariant();
            std::string profession = (variant >= 0 && variant < static_cast<int>(kProfessions.size()))
                                       ? i18n::tr(kProfessions[static_cast<size_t>(variant)])
                                       : i18n::tr("profession.unknown");
            info.extraLines.push_back(InfoLine{i18n::format("hud.villagerProfession", {profession})});
        }
        if (cfg.showHorse
            && (info.typeId.find("horse") != std::string::npos || info.typeId.find("donkey") != std::string::npos
                || info.typeId.find("mule") != std::string::npos || info.typeId.find("llama") != std::string::npos)) {
            auto speedRef = actor.getAttribute(SharedAttributes::MOVEMENT_SPEED());
            if (auto const* speed = speedRef.mPtr) {
                char buf[32]{};
                std::snprintf(buf, sizeof(buf), "%.2f", static_cast<float>(speed->mCurrentValue));
                info.extraLines.push_back(InfoLine{i18n::format("hud.movementSpeed", {buf})});
            }
            auto jumpRef = actor.getAttribute(SharedAttributes::JUMP_STRENGTH());
            if (auto const* jump = jumpRef.mPtr) {
                char buf[32]{};
                std::snprintf(buf, sizeof(buf), "%.2f", static_cast<float>(jump->mCurrentValue));
                info.extraLines.push_back(InfoLine{i18n::format("hud.jumpStrength", {buf})});
            }
        }
    } catch (...) {
    }
}


std::string noteInstrumentName(SharedTypes::v1_26_20::NoteBlockInstrument instrument) {
    static constexpr std::array<std::string_view, 27> kKeys{
        "instrument.0", "instrument.1", "instrument.2", "instrument.3", "instrument.4", "instrument.5",
        "instrument.6", "instrument.7", "instrument.8", "instrument.9", "instrument.10", "instrument.11",
        "instrument.12", "instrument.13", "instrument.14", "instrument.15", "instrument.16", "instrument.17",
        "instrument.18", "instrument.19", "instrument.20", "instrument.21", "instrument.22", "instrument.23",
        "instrument.24", "instrument.25", "instrument.26",
    };
    auto const index = static_cast<std::size_t>(instrument);
    return i18n::tr(index < kKeys.size() ? kKeys[index] : kKeys.back());
}

std::string localizedDyeItemName(ItemStack const& stack) {
    std::string name = cleanText(stack.getHoverName());
    if (name.empty() || looksLikeTranslationKey(name)) {
        std::string const translated = translateGameKey(name);
        if (!translated.empty()) name = translated;
    }
    return name;
}

std::string cauldronDyeNames(BlockSource& region, BlockPos const& pos) {
    auto* raw = region.getBlockEntity(pos);
    if (raw == nullptr || raw->getType() != BlockActorType::Cauldron) return {};
    auto* cauldron = static_cast<CauldronBlockActor*>(raw);

    std::vector<std::string> names;
    for (int i = 0; i < 10; ++i) {
        ItemStack const& item = cauldron->mItems[i];
        if (item.isNull() || !item.mItem) continue;
        std::string const type = item.getTypeName();
        if (!type.ends_with("_dye")) continue;
        std::string const name = localizedDyeItemName(item);
        if (name.empty()) continue;
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    }

    // After a dye is mixed into water, Bedrock consumes the dye slot and keeps
    // only CustomColor. Match that color to the nearest of the 16 dye items so
    // a dyed cauldron still shows a useful localized dye name.
    if (names.empty() && cauldron->mHasCustomColor && cauldron->mPotionId < 0) {
        struct DyeDefinition {
            char const*   id;
            std::uint32_t rgb;
        };
        static constexpr std::array<DyeDefinition, 16> kDyes{{
            {"minecraft:black_dye",      0x1D1D21u},
            {"minecraft:red_dye",        0xB02E26u},
            {"minecraft:green_dye",      0x5E7C16u},
            {"minecraft:brown_dye",      0x835432u},
            {"minecraft:blue_dye",       0x3C44AAu},
            {"minecraft:purple_dye",     0x8932B8u},
            {"minecraft:cyan_dye",       0x169C9Cu},
            {"minecraft:light_gray_dye", 0x9D9D97u},
            {"minecraft:gray_dye",       0x474F52u},
            {"minecraft:pink_dye",       0xF38BAAu},
            {"minecraft:lime_dye",       0x80C71Fu},
            {"minecraft:yellow_dye",     0xFED83Du},
            {"minecraft:light_blue_dye", 0x3AB3DAu},
            {"minecraft:magenta_dye",    0xC74EBDu},
            {"minecraft:orange_dye",     0xF9801Du},
            {"minecraft:white_dye",      0xF0F0F0u},
        }};
        auto const rgb = static_cast<std::uint32_t>(cauldron->mCustomColor) & 0x00FFFFFFu;
        int const r = static_cast<int>((rgb >> 16) & 0xFFu);
        int const g = static_cast<int>((rgb >> 8) & 0xFFu);
        int const b = static_cast<int>(rgb & 0xFFu);
        DyeDefinition const* best = nullptr;
        int bestDistance = std::numeric_limits<int>::max();
        for (auto const& dye : kDyes) {
            int const dr = r - static_cast<int>((dye.rgb >> 16) & 0xFFu);
            int const dg = g - static_cast<int>((dye.rgb >> 8) & 0xFFu);
            int const db = b - static_cast<int>(dye.rgb & 0xFFu);
            int const distance = dr * dr + dg * dg + db * db;
            if (distance < bestDistance) {
                bestDistance = distance;
                best = &dye;
            }
        }
        if (best != nullptr) {
            ItemStack dye{};
            dye.reinit(best->id, 1, 0);
            if (!dye.isNull() && dye.mItem) {
                std::string const name = localizedDyeItemName(dye);
                if (!name.empty()) names.push_back(name);
            }
        }
    }

    std::string out;
    for (auto const& name : names) {
        if (!out.empty()) out += i18n::tr("hud.dyeSeparator");
        out += name;
    }
    return out;
}

void appendBlockExtras(TargetInfo& info, BlockSource& region, BlockPos const& pos, Block const& block) {
    auto const& cfg = config::settingsConst();
    auto const& id = info.typeId;

    try {
        if (cfg.showRedstone) {
            if (auto signal = block.getState<int>(VanillaStates::RedstoneSignal()); signal && *signal > 0) {
                info.extraLines.push_back(InfoLine{i18n::format("hud.redstoneSignal", {std::to_string(*signal)})});
            }
            if (auto open = block.getState<bool>(VanillaStates::OpenBit())) {
                info.extraLines.push_back(InfoLine{i18n::format("hud.openState", {i18n::tr(*open ? "hud.yes" : "hud.no")})});
            }
            if (auto delay = block.getState<int>(VanillaStates::RepeaterDelay())) {
                info.extraLines.push_back(InfoLine{i18n::format("hud.repeaterDelay", {std::to_string(*delay)})});
            }
        }
        if (cfg.showBeehive && (id.find("beehive") != std::string::npos || id.find("bee_nest") != std::string::npos)) {
            int honey = 0;
            if (auto level = block.getState<int>(VanillaStates::BeehiveHoneyLevel())) honey = *level;
            info.extraLines.push_back(InfoLine{i18n::format("hud.honeyLevel", {std::to_string(honey)})});
        }
        if (cfg.showCauldronWater && id.find("cauldron") != std::string::npos) {
            CauldronLiquidType liquidType = CauldronLiquidType::Water;
            if (auto liquid = block.getState<CauldronLiquidType>(VanillaStates::CauldronLiquid())) {
                liquidType = *liquid;
            }
            if (liquidType == CauldronLiquidType::Water) {
                if (auto fill = block.getState<int>(VanillaStates::FillLevel())) {
                    int const level = std::clamp(*fill, 0, 6);
                    if (level == 0) {
                        info.extraLines.push_back(InfoLine{i18n::tr("hud.cauldronEmpty")});
                    } else {
                        std::string line = i18n::format("hud.cauldronWater", {std::to_string(level)});
                        std::string const dye = cauldronDyeNames(region, pos);
                        if (!dye.empty()) {
                            line += i18n::format("hud.cauldronDye", {dye});
                        }
                        info.extraLines.push_back(InfoLine{std::move(line)});
                    }
                }
            } else if (liquidType == CauldronLiquidType::Lava) {
                info.extraLines.push_back(InfoLine{i18n::tr("hud.cauldronLava")});
            } else if (liquidType == CauldronLiquidType::PowderSnow) {
                info.extraLines.push_back(InfoLine{i18n::tr("hud.cauldronPowderSnow")});
            }
        }
        if (cfg.showComposterLevel && id == "minecraft:composter") {
            BlockState const* state = block.getBlockType().getBlockState(HashedString("composter_fill_level"));
            if (state == nullptr) {
                state = block.getBlockType().getBlockState(HashedString("minecraft:composter_fill_level"));
            }
            if (state != nullptr) {
                if (auto fill = block.getState<int>(*state)) {
                    int const level = std::clamp(*fill, 0, 8);
                    info.extraLines.push_back(
                        InfoLine{i18n::format("hud.composterLevel", {std::to_string(level)})}
                    );
                }
            }
        }
        if (cfg.showCropGrowth) {
            struct CropRule {
                std::string_view id;
                bool             usesGrowthState;
                int              maxStage;
            };
            static constexpr std::array<CropRule, 11> kCrops{{
                {"minecraft:wheat", true, 7},
                {"minecraft:carrots", true, 7},
                {"minecraft:potatoes", true, 7},
                {"minecraft:beetroot", true, 7},
                {"minecraft:melon_stem", true, 7},
                {"minecraft:pumpkin_stem", true, 7},
                {"minecraft:torchflower_crop", true, 7},
                {"minecraft:pitcher_crop", true, 4},
                {"minecraft:sweet_berry_bush", true, 3},
                {"minecraft:nether_wart", false, 3},
                {"minecraft:cocoa", false, 2},
            }};
            for (auto const& crop : kCrops) {
                if (id != crop.id) continue;
                std::optional<int> const stage = crop.usesGrowthState
                                                     ? block.getState<int>(VanillaStates::Growth())
                                                     : block.getState<int>(VanillaStates::Age());
                if (!stage) break;
                float const ratio = std::clamp(
                    static_cast<float>(*stage) / static_cast<float>(std::max(1, crop.maxStage)),
                    0.0f,
                    1.0f
                );
                std::string const value = ratio >= 1.0f
                                              ? i18n::tr("hud.cropMature")
                                              : std::to_string(static_cast<int>(std::lround(ratio * 100.0f))) + "%";
                info.extraLines.push_back(InfoLine{i18n::format("hud.cropGrowth", {value})});
                break;
            }
        }
    } catch (...) {
    }

    BlockActor* rawActor = region.getBlockEntity(pos);
    if (rawActor == nullptr) return;

    try {
        switch (rawActor->getType()) {
        case BlockActorType::BrewingStand: {
            if (!cfg.showBrewing) break;
            auto* stand = static_cast<BrewingStandBlockActor*>(rawActor);
            int const brewTime = stand->mBrewTime;
            int const fuel = stand->mFuelAmount;
            if (brewTime > 0) {
                int const pct = std::clamp((400 - std::clamp(brewTime, 0, 400)) * 100 / 400, 0, 100);
                info.extraLines.push_back(InfoLine{i18n::format("hud.brewingProgress", {std::to_string(pct)})});
            } else {
                info.extraLines.push_back(InfoLine{i18n::tr("hud.brewingIdle")});
            }
            if (fuel > 0) info.extraLines.push_back(InfoLine{i18n::format("hud.fuel", {std::to_string(fuel)})});
            break;
        }
        case BlockActorType::Beehive: {
            if (!cfg.showBeehive) break;
            auto* hive = static_cast<BeehiveBlockActor*>(rawActor);
            info.extraLines.push_back(InfoLine{i18n::format("hud.bees", {std::to_string(hive->mOccupants.get().size())})});
            break;
        }
        case BlockActorType::Music: {
            if (!cfg.showNoteBlock) break;
            auto* note = static_cast<NoteBlockActor*>(rawActor);
            int const value = static_cast<int>(note->mNote);
            std::string line = i18n::format("hud.note", {std::to_string(value)});
            if (auto instrument = NoteBlockActor::getInstrument(region, pos)) {
                line += " · " + noteInstrumentName(*instrument);
            }
            info.extraLines.push_back(InfoLine{std::move(line)});
            break;
        }
        case BlockActorType::Jukebox: {
            if (!cfg.showJukebox) break;
            auto* jukebox = static_cast<JukeboxBlockActor*>(rawActor);
            ItemStack const& record = jukebox->mRecord.get();
            if (!record.isNull() && record.mItem) {
                InfoLine line{};
                line.text = i18n::format("hud.nowPlaying", {getMusicDiscTitle(record, region)});
                line.icon = record;
                clearPickupAnimation(line.icon);
                line.hasIcon = true;
                info.extraLines.push_back(std::move(line));
            }
            break;
        }
        case BlockActorType::Lectern: {
            if (!cfg.showLectern) break;
            auto* lectern = static_cast<LecternBlockActor*>(rawActor);
            ItemStack const& book = lectern->mBook.get();
            if (!book.isNull() && book.mItem) {
                InfoLine line{};
                line.text = i18n::format("hud.book", {cleanText(book.getHoverName())});
                line.icon = book;
                clearPickupAnimation(line.icon);
                line.hasIcon = true;
                info.extraLines.push_back(std::move(line));
                int const total = lectern->mTotalPages;
                if (total > 0) {
                    info.extraLines.push_back(InfoLine{i18n::format(
                        "hud.page",
                        {std::to_string(std::clamp(lectern->mPage + 1, 1, total)), std::to_string(total)}
                    )});
                }
            }
            break;
        }
        case BlockActorType::MobSpawner: {
            if (!cfg.showSpawner) break;
            auto* spawner = static_cast<MobSpawnerBlockActor*>(rawActor);
            auto const& base = spawner->mSpawner.get();
            if (base) {
                std::string entityId = base->mActorDefId.get().mFullName.get();
                if (entityId.empty()) entityId = base->mActorDefId.get().mIdentifier.get();
                if (!entityId.empty()) {
                    info.extraLines.push_back(InfoLine{i18n::format("hud.spawner", {humanizeIdentifier(entityId)})});
                }
            }
            break;
        }
        case BlockActorType::ItemFrame:
        case BlockActorType::GlowItemFrame: {
            if (!cfg.showItemFrame) break;
            auto* frame = static_cast<ItemFrameBlockActor*>(rawActor);
            auto const& instance = frame->mItem.get();
            if (!instance.isNull()) {
                std::string const name = cleanText(instance.getHoverName());
                int const count = static_cast<int>(instance.mCount);
                InfoLine line{};
                line.text = i18n::format("hud.itemFrame", {name.empty() ? humanizeIdentifier(instance.getTypeName()) : name});
                if (count > 1) line.text += " x" + std::to_string(count);
                ItemStack icon{};
                icon.reinit(instance.getTypeName(), 1, instance.getAuxValue());
                if (!icon.isNull() && icon.mItem) {
                    clearPickupAnimation(icon);
                    line.icon = icon;
                    line.hasIcon = true;
                }
                info.extraLines.push_back(std::move(line));
            }
            break;
        }
        case BlockActorType::Comparator: {
            if (!cfg.showRedstone) break;
            auto* comparator = static_cast<ComparatorBlockActor*>(rawActor);
            info.extraLines.push_back(InfoLine{i18n::format("hud.comparatorOutput", {std::to_string(comparator->mOutput)})});
            break;
        }
        default:
            break;
        }
    } catch (...) {
    }
}

} // namespace

bool isGameplayHud(ClientInstance const& client, std::string const& renderingScreen) {
    auto const isHudLike = [](std::string const& name) {
        if (name.empty()) {
            return true;
        }
        return toLowerAscii(name).find("hud") != std::string::npos;
    };

    if (!client.isInWorldAndNotShowingAnyMenuScreens()) {
        return false;
    }
    // Check the callback's screen, the scene stack top, and the client's
    // current input screen. Any mismatch means another UI is open or opening.
    return isHudLike(renderingScreen) && isHudLike(client.getTopScreenName()) && isHudLike(client.getScreenName());
}

TargetInfo queryTarget(ClientInstance& client) {
    TargetInfo info;

    if (!client.isInWorldAndNotShowingAnyMenuScreens()) {
        return info;
    }
    LocalPlayer* player  = client.getLocalPlayer();
    BlockSource* region  = client.getRegion();
    if (player == nullptr || region == nullptr) {
        return info;
    }

    HitResult const& hit = client.getLatestHitResult();
    if (hit.mType == HitResultType::Tile) {
        Block const& block = region->getBlock(hit.mBlock);
        if (block.isAir()) {
            return info;
        }

        std::string id = block.getTypeName();
        if (id.empty()) {
            return info;
        }

        info.kind         = TargetKind::Block;
        info.typeId       = id;
        info.posX         = hit.mBlock.x;
        info.posY         = hit.mBlock.y;
        info.posZ         = hit.mBlock.z;
        info.iconStack    = makeBlockIconStack(block, *region, hit.mBlock);
        // A fresh icon stack has never been picked up. Clear the pickup-pop
        // animation state explicitly: renderGuiItemNew reads the pickup time
        // to scale/squeeze the icon, and an inherited/default timestamp makes
        // block icons render distorted instead of as a clean 16x16 cube.
        info.hasItemIcon = !info.iconStack.isNull() && static_cast<bool>(info.iconStack.mItem);
        info.modNamespace = namespaceOf(info.hasItemIcon ? info.iconStack.getTypeName() : id);
        info.name        = localizedBlockName(block, info.iconStack, info.hasItemIcon);
        ToolRequirement const requirement = toolRequirementOf(block, &player->getCarriedItem());
        info.tool      = requirement.label;
        info.toolIcon  = requirement.icon;
        info.toolTier  = requirement.tier;
        info.canHarvest = requirement.canHarvest;
        if (info.toolIcon != ToolIcon::None) {
            info.toolStack.reinit(iconItemForTool(info.toolIcon, info.toolTier), 1, 0);
            clearPickupAnimation(info.toolStack);
            if (info.toolStack.isNull()) {
                info.toolIcon = ToolIcon::None;
            }
        }
        client::fillContainerPreview(info, *region, static_cast<int>(player->getDimensionId()), hit.mBlock);
        appendBlockExtras(info, *region, hit.mBlock, block);
        api::applyProviders(info);
        return info;
    }

    if (hit.mType == HitResultType::Entity) {
        Actor* actor = hit.getEntity();
        if (actor == nullptr || !actor->isAlive()) {
            return info;
        }

        std::string id = actor->getTypeName();
        if (id.empty()) {
            return info;
        }

        info.kind         = TargetKind::Entity;
        info.typeId       = id;
        info.posX         = static_cast<int>(std::floor(actor->getPosition().x));
        info.posY         = static_cast<int>(std::floor(actor->getPosition().y));
        info.posZ         = static_cast<int>(std::floor(actor->getPosition().z));
        info.modNamespace = namespaceOf(id);
        info.name         = localizedActorName(*actor, id);
        info.hasAvatarIcon = isAvatarEasterEggTarget(*actor, id);
        info.health       = actor->getHealth();
        info.maxHealth    = actor->getMaxHealth();
        appendEntityExtras(info, *actor);
        client::fillBreedingPreview(info, *actor);
        api::applyProviders(info);
        return info;
    }

    // EntityOutOfRange and NoHit both hide the overlay.
    return info;
}

} // namespace jades
