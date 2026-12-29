#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mc/world/item/ItemStack.h"

class ClientInstance;

namespace jades {

enum class TargetKind {
    None,
    Block,
    Entity,
};

enum class ToolIcon : uint8_t {
    None,
    Pickaxe,
    Axe,
    Shovel,
    Hoe,
    Shears,
    Sword,
    Mace,
};

struct ContainerEntry {
    ItemStack stack{};
    int       damage    = 0;
    int       maxDamage = 0;
};

/// One extra information row rendered under the base card (owner, armor,
/// status effects, ...). Optional icon is a small item sprite.
struct InfoLine {
    std::string text;
    ItemStack   icon{};
    bool        hasIcon = false;
};

/// A frame-local, owning snapshot of everything the HUD needs for one target.
/// Nothing in this structure outlives the UI callback that produced it.
struct TargetInfo {
    TargetKind  kind         = TargetKind::None;
    std::string name;
    std::string typeId;
    std::string modNamespace;
    int         posX = 0;
    int         posY = 0;
    int         posZ = 0;
    std::string tool;

    ToolIcon  toolIcon  = ToolIcon::None;
    int       toolTier  = 0;
    ItemStack toolStack{};
    bool      canHarvest = true;

    bool      hasItemIcon = false;
    bool      hasAvatarIcon = false;
    ItemStack iconStack{};

    bool                       hasContainer = false;
    std::vector<ContainerEntry> containerEntries;
    bool                       containerTruncated = false;

    int health    = 0;
    int maxHealth = 0;

    std::string          ownerName;
    std::vector<InfoLine> extraLines;

    [[nodiscard]] bool valid() const noexcept { return kind != TargetKind::None; }
};

/// True only for the normal in-world HUD while no menu, container, pause,
/// chat or other blocking screen is on top.
[[nodiscard]] bool isGameplayHud(ClientInstance const& client, std::string const& renderingScreen);

/// Reads the latest client ray hit. Returns an invalid TargetInfo for no hit,
/// a non-gameplay screen, an air block, or a dead/despawned entity.
[[nodiscard]] TargetInfo queryTarget(ClientInstance& client);

} // namespace jades
