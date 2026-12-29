#pragma once

class ItemStack;

namespace jades::jei {

enum class RecipeLookupResult {
    Ok,
    JeiMissing,
    UnsupportedVersion,
    RuntimeNotReady,
    ItemNotFound,
    NoRecipes,
};

/// Opens JEI-Bedrock's recipe screen ("recipes") or uses screen ("uses") for
/// the given item.
///
/// JEI-Bedrock 0.1.0/0.1.1 do not export a "show recipes" function. This bridge
/// uses the verified in-process runtime layout of those releases and their
/// IRecipeShower virtual interface. It validates the module version and all
/// memory before calling into JEI, and returns a failure result instead of
/// throwing when JEI is absent or a different version is installed.
RecipeLookupResult showRecipes(ItemStack const& stack);
RecipeLookupResult showUses(ItemStack const& stack);

} // namespace jades::jei
