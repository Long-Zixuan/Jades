#include "config/Settings.h"

#include "ll/api/mod/NativeMod.h"

#include "mc/deps/input/Keyboard.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

namespace jades::config {

namespace {

namespace fs = std::filesystem;

Settings gSettings;

fs::path configDir() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) {
        return fs::path("config") / "jades";
    }
    return fs::path(mod->getModDir()) / "config" / "jades";
}

fs::path activeFile() { return configDir() / "settings.json"; }

fs::path profileFile(int index) {
    return configDir() / "profiles" / ("profile" + std::to_string(std::clamp(index, 0, 3)) + ".json");
}

std::string readFile(fs::path const& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

bool writeFile(fs::path const& path, std::string const& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out);
}

template <class T>
void readValue(nlohmann::json const& j, char const* key, T& out) {
    auto const it = j.find(key);
    if (it != j.end()) {
        try {
            out = it->get<T>();
        } catch (...) {
        }
    }
}

nlohmann::json toJson(Settings const& s) {
    nlohmann::json j;
    j["version"]             = 1;
    j["profile"]             = s.profile;
    j["showBlocks"]          = s.showBlocks;
    j["showEntities"]        = s.showEntities;
    j["showNamespace"]       = s.showNamespace;
    j["showId"]              = s.showId;
    j["translateModNames"]   = s.translateModNames;
    j["showTool"]            = s.showTool;
    j["showContainer"]       = s.showContainer;
    j["showOwner"]           = s.showOwner;
    j["showHealth"]          = s.showHealth;
    j["showArmor"]           = s.showArmor;
    j["showEffects"]         = s.showEffects;
    j["showBrewing"]         = s.showBrewing;
    j["showBeehive"]         = s.showBeehive;
    j["showNoteBlock"]       = s.showNoteBlock;
    j["showRedstone"]        = s.showRedstone;
    j["showJukebox"]         = s.showJukebox;
    j["showLectern"]         = s.showLectern;
    j["showSpawner"]         = s.showSpawner;
    j["showItemFrame"]       = s.showItemFrame;
    j["showVillager"]        = s.showVillager;
    j["showHorse"]           = s.showHorse;
    j["showCropGrowth"]      = s.showCropGrowth;
    j["showBreedCooldown"]   = s.showBreedCooldown;
    j["showZombieVillagerCure"] = s.showZombieVillagerCure;
    j["showCauldronWater"]    = s.showCauldronWater;
    j["showComposterLevel"]   = s.showComposterLevel;
    j["animateSize"]         = s.animateSize;
    j["enableFluids"]        = s.enableFluids;
    j["theme"]               = s.theme;
    j["positionX"]           = s.positionX;
    j["positionY"]           = s.positionY;
    j["scale"]               = s.scale;
    j["backgroundOpacity"]   = s.backgroundOpacity;
    j["textOpacity"]         = s.textOpacity;
    j["keyOpenSettings"]    = s.keyOpenSettings;
    j["keyToggleHud"]       = s.keyToggleHud;
    j["keyOpenRecipes"]     = s.keyOpenRecipes;
    j["keyOpenUses"]        = s.keyOpenUses;
    return j;
}

bool fromJson(nlohmann::json const& j, Settings& s) {
    if (!j.is_object()) {
        return false;
    }
    Settings next{};
    readValue(j, "profile", next.profile);
    readValue(j, "showBlocks", next.showBlocks);
    readValue(j, "showEntities", next.showEntities);
    readValue(j, "showNamespace", next.showNamespace);
    readValue(j, "showId", next.showId);
    readValue(j, "translateModNames", next.translateModNames);
    readValue(j, "showTool", next.showTool);
    readValue(j, "showContainer", next.showContainer);
    readValue(j, "showOwner", next.showOwner);
    readValue(j, "showHealth", next.showHealth);
    readValue(j, "showArmor", next.showArmor);
    readValue(j, "showEffects", next.showEffects);
    readValue(j, "showBrewing", next.showBrewing);
    readValue(j, "showBeehive", next.showBeehive);
    readValue(j, "showNoteBlock", next.showNoteBlock);
    readValue(j, "showRedstone", next.showRedstone);
    readValue(j, "showJukebox", next.showJukebox);
    readValue(j, "showLectern", next.showLectern);
    readValue(j, "showSpawner", next.showSpawner);
    readValue(j, "showItemFrame", next.showItemFrame);
    readValue(j, "showVillager", next.showVillager);
    readValue(j, "showHorse", next.showHorse);
    readValue(j, "showCropGrowth", next.showCropGrowth);
    readValue(j, "showBreedCooldown", next.showBreedCooldown);
    readValue(j, "showZombieVillagerCure", next.showZombieVillagerCure);
    readValue(j, "showCauldronWater", next.showCauldronWater);
    readValue(j, "showComposterLevel", next.showComposterLevel);
    readValue(j, "animateSize", next.animateSize);
    readValue(j, "enableFluids", next.enableFluids);
    readValue(j, "theme", next.theme);
    bool const hasPositionX = j.contains("positionX");
    bool const hasPositionY = j.contains("positionY");
    readValue(j, "positionX", next.positionX);
    readValue(j, "positionY", next.positionY);
    readValue(j, "scale", next.scale);
    readValue(j, "backgroundOpacity", next.backgroundOpacity);
    readValue(j, "textOpacity", next.textOpacity);
    readValue(j, "keyOpenSettings", next.keyOpenSettings);
    readValue(j, "keyToggleHud", next.keyToggleHud);
    readValue(j, "keyOpenRecipes", next.keyOpenRecipes);
    readValue(j, "keyOpenUses", next.keyOpenUses);
    next.profile = std::clamp(next.profile, 0, 3);
    if (!hasPositionX && !hasPositionY) {
        // Migrate the previous center/left/right alignment setting.
        std::string legacyPosition = "center";
        if (j.contains("position") && j["position"].is_string()) {
            try { legacyPosition = j["position"].get<std::string>(); } catch (...) {}
        }
        if (legacyPosition == "left") next.positionX = 0.0f;
        else if (legacyPosition == "right") next.positionX = 1.0f;
    }
    if (!std::isfinite(next.positionX)) next.positionX = 0.5f;
    if (!std::isfinite(next.positionY)) next.positionY = 10.0f;
    next.positionX = std::clamp(next.positionX, 0.0f, 1.0f);
    next.positionY = std::clamp(next.positionY, 0.0f, 10000.0f);
    next.scale     = std::clamp(next.scale, 0.55f, 1.6f);
    if (!std::isfinite(next.backgroundOpacity)) next.backgroundOpacity = 0.8f;
    if (!std::isfinite(next.textOpacity)) next.textOpacity = 1.0f;
    next.backgroundOpacity = std::clamp(next.backgroundOpacity, 0.2f, 1.0f);
    next.textOpacity       = std::clamp(next.textOpacity, 0.2f, 1.0f);
    auto validKey = [](int key) { return key > 0 && key < Keyboard::Count && key != Keyboard::Escape; };
    if (!validKey(next.keyOpenSettings)) next.keyOpenSettings = 96;
    if (!validKey(next.keyToggleHud)) next.keyToggleHud = 97;
    if (!validKey(next.keyOpenRecipes)) next.keyOpenRecipes = 99;
    if (!validKey(next.keyOpenUses)) next.keyOpenUses = 100;
    s            = next;
    return true;
}

} // namespace

Settings& settings() { return gSettings; }
Settings const& settingsConst() { return gSettings; }

void loadSettings() {
    Settings loaded{};
    auto const text = readFile(activeFile());
    if (!text.empty()) {
        auto parsed = nlohmann::json::parse(text, nullptr, false);
        if (!parsed.is_discarded()) {
            fromJson(parsed, loaded);
        }
    }
    loaded.profile = std::clamp(loaded.profile, 0, 3);
    gSettings      = loaded;
}

bool saveSettings() {
    try {
        auto const text = toJson(gSettings).dump(2);
        bool ok = writeFile(activeFile(), text);
        ok      = writeFile(profileFile(gSettings.profile), text) && ok;
        return ok;
    } catch (...) {
        return false;
    }
}

void switchProfile(int index) {
    index = std::clamp(index, 0, 3);
    if (index == gSettings.profile) {
        return;
    }
    saveSettings();
    int const previous = gSettings.profile;
    (void)previous;

    Settings next{};
    next.profile = index;
    auto const text = readFile(profileFile(index));
    if (!text.empty()) {
        auto parsed = nlohmann::json::parse(text, nullptr, false);
        if (!parsed.is_discarded()) {
            fromJson(parsed, next);
            next.profile = index;
        }
    }
    gSettings = next;
    saveSettings();
}

void resetCurrentProfile() {
    int const profile = gSettings.profile;
    gSettings         = Settings{};
    gSettings.profile = profile;
    saveSettings();
}

} // namespace jades::config
