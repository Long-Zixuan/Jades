#pragma once

#include <string>
#include <vector>

namespace jades::config {

/// Client-side HUD configuration. Persisted under mods/jades/config/jades/.
struct Settings {
    bool showBlocks        = true;
    bool showEntities      = true;
    bool showNamespace     = true;
    bool showId            = false;
    bool translateModNames = true;
    bool showTool          = true;
    bool showContainer     = true;
    bool showOwner         = true;
    bool showHealth        = true;
    bool showArmor         = true;
    bool showEffects       = true;
    bool showBrewing       = true;
    bool showBeehive       = true;
    bool showNoteBlock     = true;
    bool showRedstone      = true;
    bool showJukebox       = true;
    bool showLectern       = true;
    bool showSpawner       = true;
    bool showItemFrame     = true;
    bool showVillager      = true;
    bool showHorse         = true;
    bool showCropGrowth    = true;
    bool showBreedCooldown = true;
    bool showZombieVillagerCure = true;
    bool showCauldronWater = true;
    bool showComposterLevel = true;
    bool animateSize       = true;
    bool enableFluids      = true;

    std::string theme = "dark";
    // positionX is a normalized screen anchor (0.5 = horizontally centered);
    // positionY is the top edge in GUI units. Both are editable by dragging.
    float positionX = 0.5f;
    float positionY = 10.0f;
    float scale     = 1.0f;
    float backgroundOpacity = 0.8f;
    float textOpacity       = 1.0f;
    int   profile           = 0;

    // Virtual key codes (Keyboard enum). Escape (27) is never a valid binding.
    int keyOpenSettings = 96; // Numpad 0
    int keyToggleHud    = 97; // Numpad 1
    int keyOpenRecipes  = 99; // Numpad 3
    int keyOpenUses     = 100; // Numpad 4
};

Settings&         settings();
Settings const&   settingsConst();

void loadSettings();
bool saveSettings();

/// Switches between the four persistent configuration profiles (0-3).
void switchProfile(int index);
void resetCurrentProfile();

} // namespace jades::config
