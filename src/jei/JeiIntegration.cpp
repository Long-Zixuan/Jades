#include "jei/JeiIntegration.h"

#include "mc/world/item/ItemStack.h"

#include <Windows.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace jades::jei {

namespace {

// Supported JEI-Bedrock layouts:
//   0.1.0: module base + 0x2181f0 -> unique_ptr<JeiGuiRuntime> gRuntime
//   0.1.1: module base + 0x218200 -> unique_ptr<JeiGuiRuntime> gRuntime
// In both releases the JeiGuiRuntime layout is unchanged:
//   runtime + 0x10 -> ItemIngredientFactory*
//   runtime + 0x20 -> RecipesGui*
// RecipesGui's second vftable (offset +8) is IRecipeShower; its slot [1] is
// showIngredient(shared_ptr<ITypedIngredient const> const&, RecipeIngredientRole).
struct VersionLayout {
    char const*      version;
    std::uintptr_t   runtimeGlobalRva;
};
constexpr VersionLayout kVersionLayouts[] = {
    {"0.1.0", 0x2181F0},
    {"0.1.1", 0x218200},
};
constexpr std::uintptr_t kMaxModuleSpan       = 0x1000000;
constexpr int            kJeiRecipeInputRole  = 0; // RecipeIngredientRole::INPUT
constexpr int            kJeiRecipeOutputRole = 1; // RecipeIngredientRole::OUTPUT

// Mirror of the prefix of JEI's ItemIngredientFactory. The real class starts
// with a reference (stored as one pointer) followed by this unordered_map.
struct ItemIngredientFactoryMirror {
    void const* mIngredientManager;
    std::unordered_map<std::string, std::shared_ptr<void const>> mByUid;

    std::shared_ptr<void const> findByUid(std::string const& uid) const {
        auto const it = mByUid.find(uid);
        return it == mByUid.end() ? nullptr : it->second;
    }
};

bool readable(void const* address, std::size_t size) {
    if (address == nullptr || size == 0) return false;
    auto const start = reinterpret_cast<std::uintptr_t>(address);
    auto const end   = start + size;
    if (end < start) return false;
    MEMORY_BASIC_INFORMATION info{};
    if (VirtualQuery(address, &info, sizeof(info)) == 0) return false;
    if (info.State != MEM_COMMIT) return false;
    if ((info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0) return false;
    auto const regionEnd = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
    return end <= regionEnd;
}

std::string readVersion(HMODULE module) {
    wchar_t path[32768]{};
    DWORD const length = GetModuleFileNameW(module, path, static_cast<DWORD>(std::size(path)));
    if (length == 0 || length >= std::size(path)) return {};
    auto const manifest = std::filesystem::path(path).parent_path() / "manifest.json";
    std::ifstream in(manifest, std::ios::binary);
    if (!in) return {};
    auto const json = nlohmann::json::parse(in, nullptr, false);
    if (!json.is_object()) return {};
    auto const it = json.find("version");
    return it != json.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

std::vector<std::string> candidateUids(ItemStack const& stack) {
    std::vector<std::string> out;
    std::string const         base = stack.getTypeName();
    if (base.empty()) return out;
    out.push_back(base);
    int const aux = static_cast<int>(stack.getAuxValue());
    if (aux != 0) out.push_back(base + "@" + std::to_string(aux));
    return out;
}

} // namespace

RecipeLookupResult showIngredientWithRole(ItemStack const& stack, int role) {
    if (stack.isNull()) return RecipeLookupResult::ItemNotFound;

    HMODULE const module = GetModuleHandleW(L"JustEnoughItems.dll");
    if (module == nullptr) return RecipeLookupResult::JeiMissing;
    auto const version = reinterpret_cast<int (*)()>(GetProcAddress(module, "jei_api_version"));
    auto const recipeVersion = reinterpret_cast<int (*)()>(GetProcAddress(module, "jei_recipe_api_version"));
    if (version == nullptr || recipeVersion == nullptr) return RecipeLookupResult::JeiMissing;
    if (version() != 1 || recipeVersion() != 1) return RecipeLookupResult::UnsupportedVersion;

    std::string const jeiVersion = readVersion(module);
    std::uintptr_t    runtimeGlobalRva = 0;
    for (auto const& layout : kVersionLayouts) {
        if (jeiVersion == layout.version) {
            runtimeGlobalRva = layout.runtimeGlobalRva;
            break;
        }
    }
    if (runtimeGlobalRva == 0) return RecipeLookupResult::UnsupportedVersion;

    auto const base = reinterpret_cast<std::uint8_t*>(module);
    auto const slot = reinterpret_cast<void**>(base + runtimeGlobalRva);
    void* const runtime = *slot;
    if (runtime == nullptr) return RecipeLookupResult::RuntimeNotReady;
    auto const runtimeAddress = reinterpret_cast<std::uintptr_t>(runtime);
    if (!readable(reinterpret_cast<void const*>(runtimeAddress), 0x28)) {
        return RecipeLookupResult::RuntimeNotReady;
    }

    void* const factory = *reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(runtime) + 0x10);
    void* const recipesGui = *reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(runtime) + 0x20);
    if (factory == nullptr || recipesGui == nullptr) return RecipeLookupResult::RuntimeNotReady;
    if (!readable(factory, sizeof(ItemIngredientFactoryMirror))) return RecipeLookupResult::RuntimeNotReady;
    if (!readable(recipesGui, 0x10)) return RecipeLookupResult::RuntimeNotReady;

    auto const moduleAddress = reinterpret_cast<std::uintptr_t>(module);
    auto const vftable = *reinterpret_cast<std::uintptr_t*>(
        reinterpret_cast<std::uint8_t*>(recipesGui) + 0x8
    );
    if (vftable < moduleAddress || vftable >= moduleAddress + kMaxModuleSpan) {
        return RecipeLookupResult::UnsupportedVersion;
    }
    if (!readable(reinterpret_cast<void const*>(vftable), 3 * sizeof(void*))) {
        return RecipeLookupResult::RuntimeNotReady;
    }
    auto const showIngredient = reinterpret_cast<void*>(
        reinterpret_cast<std::uintptr_t*>(vftable)[1]
    );
    if (showIngredient == nullptr || !readable(showIngredient, 1)) {
        return RecipeLookupResult::RuntimeNotReady;
    }

    auto& ingredientFactory = *reinterpret_cast<ItemIngredientFactoryMirror*>(factory);
    std::shared_ptr<void const> ingredient;
    for (auto const& uid : candidateUids(stack)) {
        ingredient = ingredientFactory.findByUid(uid);
        if (ingredient) break;
    }
    if (!ingredient) return RecipeLookupResult::ItemNotFound;

    using ShowIngredientFn = bool (*)(void*, std::shared_ptr<void const> const*, int);
    auto const showIngredientFn = reinterpret_cast<ShowIngredientFn>(showIngredient);
    auto const shower = reinterpret_cast<std::uint8_t*>(recipesGui) + 0x8;
    bool const shown = showIngredientFn(shower, &ingredient, role);
    return shown ? RecipeLookupResult::Ok : RecipeLookupResult::NoRecipes;
}

RecipeLookupResult showRecipes(ItemStack const& stack) {
    return showIngredientWithRole(stack, kJeiRecipeOutputRole);
}

RecipeLookupResult showUses(ItemStack const& stack) {
    return showIngredientWithRole(stack, kJeiRecipeInputRole);
}

} // namespace jades::jei
