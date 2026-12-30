#include "ui/SettingsScreen.h"

#include "api/JadesProvider.h"
#include "config/Settings.h"
#include "game/ItemStackUtil.h"
#include "i18n/Language.h"
#include "render/HudGraphics.h"
#include "ui/JadesHud.h"
#include "ui/KeyNames.h"
#include "ui/SpringFestival.h"
#include "ui/Theme.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/memory/Hook.h"
#include "ll/api/service/Bedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/GuiData.h"
#include "mc/deps/input/HIDController.h"
#include "mc/deps/input/Keyboard.h"
#include "mc/deps/input/MouseAction.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include <windows.h>
#include <shellapi.h>

#pragma comment(lib, "user32")
#pragma comment(lib, "shell32")

namespace jades::ui {

namespace {

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    [[nodiscard]] bool contains(float px, float py) const noexcept {
        return px >= static_cast<float>(x) && py >= static_cast<float>(y) && px < static_cast<float>(x + w)
            && py < static_cast<float>(y + h);
    }
};

struct HitRegion {
    Rect        rect{};
    std::string action;
};

enum class Page { Home, ModSettings, PluginSettings, Position };

enum class RowKind { Toggle, Cycle, Info, Action, Header, Keybind };

struct UiRow {
    std::string key;
    std::string label;
    RowKind     kind  = RowKind::Toggle;
    std::string value;
    bool        on    = false;
};

/// Action name of the keybinding currently waiting for a key press, or empty.
std::string gBindingAction;

constexpr std::array<std::string_view, 4> kModTabs{"tab.general", "tab.appearance", "tab.keybinds", "tab.danger"};

Page        gPage          = Page::Home;
bool        gOpen          = false;
int         gTab           = 0;
bool        gSearchFocused = false;
std::string gSearch;
int         gScroll        = 0;
int         gMaxScroll     = 0;
float       gMouseX        = 0.0f;
float       gMouseY        = 0.0f;
Rect        gSearchRect{};
Rect        gPreviewRect{};
bool        gPositionDragging = false;
float       gDragOffsetX      = 0.0f;
float       gDragOffsetY      = 0.0f;
int         gScreenW          = 0;
int         gScreenH          = 0;
std::vector<HitRegion> gHits;
ll::event::ListenerPtr gExitListener;
bool                   gHookInstalled = false;

std::string toLower(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

bool matches(std::string_view key, std::string_view label, std::string_view queryLower) {
    if (queryLower.empty()) return true;
    if (toLower(std::string(label)).find(queryLower) != std::string::npos) return true;
    if (toLower(std::string(key)).find(queryLower) != std::string::npos) return true;
    return false;
}

UiRow toggleRow(std::string key, std::string label, bool value) {
    return UiRow{std::move(key), std::move(label), RowKind::Toggle, i18n::tr(value ? "toggle.on" : "toggle.off"), value};
}
UiRow cycleRow(std::string key, std::string label, std::string value) {
    return UiRow{std::move(key), std::move(label), RowKind::Cycle, std::move(value), false};
}
UiRow infoRow(std::string key, std::string label, std::string value) {
    return UiRow{std::move(key), std::move(label), RowKind::Info, std::move(value), false};
}
UiRow keybindRow(std::string key, std::string label, std::string value) {
    return UiRow{std::move(key), std::move(label), RowKind::Keybind, std::move(value), false};
}

int* bindingField(std::string_view action) {
    auto& cfg = config::settings();
    if (action == "openSettings") return &cfg.keyOpenSettings;
    if (action == "toggleHud") return &cfg.keyToggleHud;
    if (action == "openRecipes") return &cfg.keyOpenRecipes;
    if (action == "openUses") return &cfg.keyOpenUses;
    return nullptr;
}
UiRow actionRow(std::string key, std::string label, std::string value) {
    return UiRow{std::move(key), std::move(label), RowKind::Action, std::move(value), false};
}

std::string themeLabel(std::string const& id) { return i18n::tr("theme." + id); }

std::vector<UiRow> buildModRows(int tab) {
    auto const& cfg = config::settingsConst();
    std::vector<UiRow> rows;
    switch (tab) {
    case 0:
        rows.push_back(toggleRow("showBlocks", i18n::tr("row.showBlocks"), cfg.showBlocks));
        rows.push_back(toggleRow("showEntities", i18n::tr("row.showEntities"), cfg.showEntities));
        rows.push_back(toggleRow("showNamespace", i18n::tr("row.showNamespace"), cfg.showNamespace));
        rows.push_back(toggleRow("showId", i18n::tr("row.showId"), cfg.showId));
        rows.push_back(toggleRow("translateModNames", i18n::tr("row.translateModNames"), cfg.translateModNames));
        rows.push_back(cycleRow("profile", i18n::tr("row.profile"), std::to_string(cfg.profile) + " / 3"));
        break;
    case 1: {
        rows.push_back(cycleRow("theme", i18n::tr("row.theme"), themeLabel(cfg.theme)));
        rows.push_back(actionRow("action:position", i18n::tr("row.position"), i18n::tr("action.adjust")));
        int const opacityPct = static_cast<int>(cfg.opacity * 100.0f + 0.5f);
        rows.push_back(cycleRow("opacity", i18n::tr("row.opacity"), std::to_string(opacityPct) + "%"));
        rows.push_back(toggleRow("animateSize", i18n::tr("row.animateSize"), cfg.animateSize));
        break;
    }
    case 2:
        rows.push_back(keybindRow("keybind:openSettings", i18n::tr("row.keyOpen"), keyDisplayName(cfg.keyOpenSettings)));
        rows.push_back(keybindRow("keybind:toggleHud", i18n::tr("row.keyToggle"), keyDisplayName(cfg.keyToggleHud)));
        rows.push_back(keybindRow("keybind:openRecipes", i18n::tr("row.keyRecipe"), keyDisplayName(cfg.keyOpenRecipes)));
        rows.push_back(keybindRow("keybind:openUses", i18n::tr("row.keyUses"), keyDisplayName(cfg.keyOpenUses)));
        break;
    default:
        rows.push_back(actionRow("action:reset", i18n::tr("row.resetProfile"), i18n::tr("action.reset")));
        break;
    }
    return rows;
}

std::vector<UiRow> buildPluginRows() {
    auto const& cfg = config::settingsConst();
    std::vector<UiRow> rows;
    auto add = [&](char const* key, char const* rowKey, bool value) {
        rows.push_back(toggleRow(key, i18n::tr(rowKey), value));
    };
    add("showOwner", "row.showOwner", cfg.showOwner);
    add("showHealth", "row.showHealth", cfg.showHealth);
    add("showArmor", "row.showArmor", cfg.showArmor);
    add("showEffects", "row.showEffects", cfg.showEffects);
    add("showTool", "row.showTool", cfg.showTool);
    add("showContainer", "row.showContainer", cfg.showContainer);
    add("showBrewing", "row.showBrewing", cfg.showBrewing);
    add("showBeehive", "row.showBeehive", cfg.showBeehive);
    add("showNoteBlock", "row.showNoteBlock", cfg.showNoteBlock);
    add("showRedstone", "row.showRedstone", cfg.showRedstone);
    add("showJukebox", "row.showJukebox", cfg.showJukebox);
    add("showLectern", "row.showLectern", cfg.showLectern);
    add("showSpawner", "row.showSpawner", cfg.showSpawner);
    add("showItemFrame", "row.showItemFrame", cfg.showItemFrame);
    add("showVillager", "row.showVillager", cfg.showVillager);
    add("showHorse", "row.showHorse", cfg.showHorse);
    add("showCropGrowth", "row.showCropGrowth", cfg.showCropGrowth);
    add("showBreedCooldown", "row.showBreedCooldown", cfg.showBreedCooldown);
    add("showZombieVillagerCure", "row.showZombieVillagerCure", cfg.showZombieVillagerCure);
    add("showCauldronWater", "row.showCauldronWater", cfg.showCauldronWater);
    add("showComposterLevel", "row.showComposterLevel", cfg.showComposterLevel);
    for (auto const& provider : api::listProviders()) {
        rows.push_back(toggleRow(
            "provider:" + std::to_string(provider.id),
            i18n::format("plugins.thirdParty", {provider.displayName}),
            provider.enabled
        ));
    }
    return rows;
}

void applyRow(std::string_view key) {
    auto& cfg = config::settings();
    if (key.starts_with("provider:")) {
        try { api::toggleProvider(std::stoull(std::string(key.substr(9)))); } catch (...) {}
        return;
    }
    if (key.starts_with("keybind:")) {
        if (bindingField(key.substr(8)) != nullptr) gBindingAction = std::string(key.substr(8));
        return;
    }
    if (key == "showBlocks") cfg.showBlocks = !cfg.showBlocks;
    else if (key == "showEntities") cfg.showEntities = !cfg.showEntities;
    else if (key == "showNamespace") cfg.showNamespace = !cfg.showNamespace;
    else if (key == "showId") cfg.showId = !cfg.showId;
    else if (key == "translateModNames") cfg.translateModNames = !cfg.translateModNames;
    else if (key == "showOwner") cfg.showOwner = !cfg.showOwner;
    else if (key == "showHealth") cfg.showHealth = !cfg.showHealth;
    else if (key == "showArmor") cfg.showArmor = !cfg.showArmor;
    else if (key == "showEffects") cfg.showEffects = !cfg.showEffects;
    else if (key == "showTool") cfg.showTool = !cfg.showTool;
    else if (key == "showContainer") cfg.showContainer = !cfg.showContainer;
    else if (key == "showBrewing") cfg.showBrewing = !cfg.showBrewing;
    else if (key == "showBeehive") cfg.showBeehive = !cfg.showBeehive;
    else if (key == "showNoteBlock") cfg.showNoteBlock = !cfg.showNoteBlock;
    else if (key == "showRedstone") cfg.showRedstone = !cfg.showRedstone;
    else if (key == "showJukebox") cfg.showJukebox = !cfg.showJukebox;
    else if (key == "showLectern") cfg.showLectern = !cfg.showLectern;
    else if (key == "showSpawner") cfg.showSpawner = !cfg.showSpawner;
    else if (key == "showItemFrame") cfg.showItemFrame = !cfg.showItemFrame;
    else if (key == "showVillager") cfg.showVillager = !cfg.showVillager;
    else if (key == "showHorse") cfg.showHorse = !cfg.showHorse;
    else if (key == "showCropGrowth") cfg.showCropGrowth = !cfg.showCropGrowth;
    else if (key == "showBreedCooldown") cfg.showBreedCooldown = !cfg.showBreedCooldown;
    else if (key == "showZombieVillagerCure") cfg.showZombieVillagerCure = !cfg.showZombieVillagerCure;
    else if (key == "showCauldronWater") cfg.showCauldronWater = !cfg.showCauldronWater;
    else if (key == "showComposterLevel") cfg.showComposterLevel = !cfg.showComposterLevel;
    else if (key == "animateSize") cfg.animateSize = !cfg.animateSize;
    else if (key == "theme") cfg.theme = std::string(nextThemeId(cfg.theme));
    else if (key == "opacity") {
        static constexpr int kSteps[] = {100, 90, 80, 70, 60, 50, 40, 30, 20};
        int const pct = static_cast<int>(cfg.opacity * 100.0f + 0.5f);
        int next = 100;
        for (std::size_t i = 0; i < std::size(kSteps); ++i) {
            if (kSteps[i] == pct) { next = kSteps[(i + 1) % std::size(kSteps)]; break; }
        }
        cfg.opacity = static_cast<float>(next) / 100.0f;
    }
    else if (key == "action:position") {
        gPage            = Page::Position;
        gPositionDragging = false;
        return;
    } else if (key == "profile") {
        config::switchProfile((cfg.profile + 1) % 4);
        return;
    } else if (key == "action:reset") {
        config::resetCurrentProfile();
        return;
    } else {
        return;
    }
    config::saveSettings();
}

void drawFilledFrame(render::HudGraphics& g, Rect const& r, uint32_t background, uint32_t border) {
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), background);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + 1), border);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y + r.h - 1), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), border);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + 1), static_cast<float>(r.y + r.h), border);
    g.fill(static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), border);
}

/// Java-style grey stone button with bevel highlight and shadow.
void drawStoneButton(render::HudGraphics& g, Rect const& r, std::string const& text, bool hovered, float scale = 1.0f, uint32_t textColor = 0xFFFFFFFFu, bool italic = false) {
    uint32_t const base = hovered ? 0xFF85858Cu : 0xFF6D6D72u;
    g.fill(static_cast<float>(r.x + 1), static_cast<float>(r.y + 1), static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y + r.h - 1), 0xFF000000u);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), base);
    g.fill(static_cast<float>(r.x + 1), static_cast<float>(r.y + 1), static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y + 2), hovered ? 0xFFC0C0C8u : 0xFFA9A9AFu);
    g.fill(static_cast<float>(r.x + 1), static_cast<float>(r.y + 1), static_cast<float>(r.x + 2), static_cast<float>(r.y + r.h - 1), hovered ? 0xFFC0C0C8u : 0xFFA9A9AFu);
    g.fill(static_cast<float>(r.x + 1), static_cast<float>(r.y + r.h - 2), static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y + r.h - 1), 0xFF4B4B50u);
    g.fill(static_cast<float>(r.x + r.w - 2), static_cast<float>(r.y + 1), static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y + r.h - 1), 0xFF4B4B50u);
    int const textW = g.stringWidth(text, scale);
    int const lineH = static_cast<int>(std::ceil(10.0f * scale));
    std::string const shownText = italic ? std::string("§o") + text : text;
    g.drawString(shownText, r.x + (r.w - textW) / 2, r.y + (r.h - lineH) / 2 + 1, textColor, true, scale);
}

bool birthdayAge(int& outAge) {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    if (local.wMonth != 4 || local.wDay != 4) return false;
    outAge = std::max(0, static_cast<int>(local.wYear) - 2004);
    return true;
}

void drawBirthdayButton(render::HudGraphics& g, Rect const& r, bool hovered, int age) {
    drawStoneButton(g, r, "", hovered);
    ItemStack cake{};
    cake.reinit("minecraft:cake", 1, 0);
    clearPickupAnimation(cake);
    bool const hasCake = !cake.isNull() && static_cast<bool>(cake.mItem);
    int const scale = 12;
    int const gap   = hasCake ? 4 : 0;
    std::string const label = ":" + std::to_string(age);
    float const textScale = 0.85f;
    int const textW = g.stringWidth(label, textScale);
    int const contentW = (hasCake ? scale : 0) + gap + textW;
    int const startX = r.x + (r.w - contentW) / 2;
    if (hasCake) g.renderItem(cake, static_cast<float>(startX), static_cast<float>(r.y + (r.h - scale) / 2), 0.75f);
    int const lineH = static_cast<int>(std::ceil(10.0f * textScale));
    g.drawString(label, startX + (hasCake ? scale + gap : 0), r.y + (r.h - lineH) / 2 + 1, 0xFFFFFFFFu, true, textScale);
}

void openBirthdayLinks() {
    ShellExecuteW(nullptr, L"open", L"https://www.loongly.me/html/clock.html", nullptr, nullptr, SW_SHOWNORMAL);
    ShellExecuteW(nullptr, L"open", L"https://www.loongly.me/html/lain.html", nullptr, nullptr, SW_SHOWNORMAL);
}

void drawSidebarFrame(render::HudGraphics& g, Rect const& r) {
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), 0xCC12131Cu);
    g.fill(static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), 0xFF303347u);
}

char searchCharFromKey(int key) {
    if (key >= 'A' && key <= 'Z') return static_cast<char>(key - 'A' + 'a');
    if (key >= '0' && key <= '9') return static_cast<char>(key);
    if (key == VK_SPACE) return ' ';
    if (key == VK_OEM_MINUS) return '-';
    if (key == VK_OEM_PERIOD) return '.';
    if (key == VK_OEM_2) return '/';
    return 0;
}

void clearSettingsState() {
    gOpen            = false;
    gPage            = Page::Home;
    gTab             = 0;
    gSearchFocused   = false;
    gPositionDragging = false;
    gPreviewRect     = {};
    gBindingAction.clear();
    gSearch.clear();
    gScroll    = 0;
    gMaxScroll = 0;
    gHits.clear();
}

void openSettings(ClientInstance& client) {
    gOpen            = true;
    gPage            = Page::Home;
    gTab             = 0;
    gSearchFocused   = false;
    gPositionDragging = false;
    gPreviewRect     = {};
    gBindingAction.clear();
    gSearch.clear();
    gScroll    = 0;
    gMaxScroll = 0;
    if (client.getMouseGrabbed()) client.releaseMouse();
}

void closeSettings(ClientInstance& client) {
    clearSettingsState();
    if (client.isInWorldAndNotShowingAnyMenuScreens() && !client.getMouseGrabbed()) client.grabMouse();
}

void goHome() {
    gPage             = Page::Home;
    gSearchFocused    = false;
    gPositionDragging = false;
    gPreviewRect      = {};
    gBindingAction.clear();
    gSearch.clear();
    gScroll    = 0;
    gMaxScroll = 0;
}

LL_TYPE_INSTANCE_HOOK(
    JadesSettingsGrabMouseHook,
    ll::memory::HookPriority::Normal,
    ClientInstance,
    &ClientInstance::$grabMouse,
    void
) {
    if (gOpen) return;
    origin();
}

/// The number of actual information rows on the plugin page. Used by the key
/// handler for paging when the terminal has a short logical height.
void performAction(std::string const& action, ClientInstance& client) {
    if (action == "root:mod") {
        gPage = Page::ModSettings;
        gTab  = 0;
        gSearchFocused = false;
        gSearch.clear();
        gScroll = 0;
        return;
    }
    if (action == "root:plugins") {
        gPage = Page::PluginSettings;
        gSearchFocused = false;
        gSearch.clear();
        gScroll = 0;
        return;
    }
    if (action == "root:birthday") {
        openBirthdayLinks();
        return;
    }
    if (action == "root:done" || action == "save_exit") {
        config::saveSettings();
        closeSettings(client);
        return;
    }
    if (action == "back") {
        goHome();
        return;
    }
    if (action.rfind("tab:", 0) == 0) {
        gTab = std::clamp(std::stoi(action.substr(4)), 0, static_cast<int>(kModTabs.size()) - 1);
        gScroll = 0;
        gSearch.clear();
        gSearchFocused = false;
        return;
    }
    if (action.rfind("row:", 0) == 0) {
        applyRow(std::string_view(action).substr(4));
        return;
    }
}

void onLeftDown(ClientInstance& client, float x, float y) {
    if (!gBindingAction.empty()) {
        bool onActiveBinding = false;
        for (auto const& hit : gHits) {
            if (hit.rect.contains(x, y) && hit.action == "row:keybind:" + gBindingAction) {
                onActiveBinding = true;
                break;
            }
        }
        if (onActiveBinding) return;
        // Clicking any other control or button leaves binding mode first. The
        // clicked control then still performs its normal action below.
        gBindingAction.clear();
    }
    if (gPage != Page::Home && gSearchRect.contains(x, y)) {
        gSearchFocused = true;
        return;
    }
    gSearchFocused = false;
    for (auto const& hit : gHits) {
        if (!hit.rect.contains(x, y)) continue;
        performAction(hit.action, client);
        return;
    }
}

template <class T>
std::vector<UiRow> filterRows(std::vector<UiRow> const& source, T query) {
    if (query.empty()) return source;
    std::vector<UiRow> out;
    for (auto const& row : source) {
        if (matches(row.key, row.label, query)) out.push_back(row);
    }
    return out;
}

void drawSearchBox(render::HudGraphics& g, Rect const& r, std::string const& placeholder) {
    drawFilledFrame(g, r, 0xFF0B0C12u, gSearchFocused ? 0xFF8D9AFFu : 0xFF40445Au);
    std::string text = gSearch.empty() ? placeholder : gSearch;
    if (gSearchFocused) text.push_back('_');
    g.drawString(text, r.x + 4, r.y + 2, gSearch.empty() && !gSearchFocused ? 0xFF707894u : 0xFFF0F2FFu, false, 0.8f);
}

} // namespace

bool isSettingsOpen() { return gOpen; }

bool openSettingsFromCommand() {
    auto client = ll::service::getClientInstance();
    if (!client) return false;
    openSettings(*client);
    return true;
}

void installSettingsScreen() {
    clearSettingsState();
    if (!gExitListener) {
        gExitListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientExitLevelEvent>(
            [](ll::event::ClientExitLevelEvent&) { clearSettingsState(); }
        );
    }
    if (!gHookInstalled) {
        JadesSettingsGrabMouseHook::hook();
        gHookInstalled = true;
    }
}

void uninstallSettingsScreen() {
    if (gOpen) {
        if (auto client = ll::service::getClientInstance(); client) closeSettings(*client);
        else clearSettingsState();
    }
    if (gExitListener) {
        ll::event::EventBus::getInstance().removeListener<ll::event::ClientExitLevelEvent>(gExitListener);
        gExitListener.reset();
    }
    if (gHookInstalled) {
        JadesSettingsGrabMouseHook::unhook();
        gHookInstalled = false;
    }
}

bool handleSettingsKeyInput(ll::event::input::KeyInputEvent& event) {
    auto client = ll::service::getClientInstance();
    if (!gOpen) {
        if (!event.isDown() || event.keyCode() != config::settingsConst().keyOpenSettings
            || event.controller().mTextboxIsFocused) {
            return false;
        }
        if (!client || !client->isInWorldAndNotShowingAnyMenuScreens()) return false;
        openSettings(*client);
        event.cancel();
        return true;
    }

    int const key = event.keyCode();
    if (!gBindingAction.empty()) {
        event.cancel();
        if (event.isDown()) {
            if (key == Keyboard::Escape) {
                gBindingAction.clear();
            } else if (key > 0 && key < Keyboard::Count) {
                if (auto* field = bindingField(gBindingAction)) {
                    *field = key;
                    config::saveSettings();
                }
                gBindingAction.clear();
            }
        }
        return true;
    }
    if (gPage == Page::Position) {
        event.cancel();
        if (event.isDown()) {
            if (key == Keyboard::Escape) {
                config::saveSettings();
                gPositionDragging = false;
                gPage             = Page::ModSettings;
                gTab              = 1;
            } else if (key == config::settingsConst().keyOpenSettings) {
                config::saveSettings();
                gPositionDragging = false;
                if (client) closeSettings(*client);
            }
        }
        return true;
    }
    if (event.isDown()) {
        if (key == config::settingsConst().keyOpenSettings) {
            event.cancel();
            if (client) closeSettings(*client);
            return true;
        }
        if (key == Keyboard::Escape) {
            event.cancel();
            if (gSearchFocused) {
                gSearchFocused = false;
            } else if (gPage != Page::Home) {
                goHome();
            } else if (client) {
                closeSettings(*client);
            }
            return true;
        }
        if (gPage != Page::Home) {
            if (gSearchFocused) {
                if (key == Keyboard::Backspace) {
                    if (!gSearch.empty()) gSearch.pop_back();
                } else if (gSearch.size() < 40) {
                    if (char const c = searchCharFromKey(key); c != 0) gSearch.push_back(c);
                }
                gScroll = 0;
            } else if (key == VK_UP) {
                gScroll = std::max(0, gScroll - 1);
            } else if (key == VK_DOWN) {
                gScroll = std::min(gMaxScroll, gScroll + 1);
            }
        }
    }
    event.cancel();
    return true;
}

void handleSettingsMouseInput(ll::event::input::MouseInputEvent& event) {
    if (!gOpen) return;
    auto client = ll::service::getClientInstance();
    if (!client) return;

    int const action = static_cast<int>(event.actionButtonId());
    float const scale = client->getGuiData()->mInvGuiScale;
    float const x = static_cast<float>(event.x()) * scale;
    float const y = static_cast<float>(event.y()) * scale;
    gMouseX = x;
    gMouseY = y;

    if (gPage == Page::Position) {
        if (action == MouseAction::ActionMove) {
            if (gPositionDragging && gPreviewRect.w > 0 && gPreviewRect.h > 0) {
                int const maxX = std::max(0, gScreenW - gPreviewRect.w);
                int const maxY = std::max(0, gScreenH - gPreviewRect.h);
                int const nx   = std::clamp(
                    static_cast<int>(std::lround(x - gDragOffsetX)),
                    0,
                    maxX
                );
                int const ny   = std::clamp(
                    static_cast<int>(std::lround(y - gDragOffsetY)),
                    0,
                    maxY
                );
                auto& cfg = config::settings();
                cfg.positionX = (static_cast<float>(nx) + static_cast<float>(gPreviewRect.w) * 0.5f)
                              / static_cast<float>(std::max(1, gScreenW));
                cfg.positionY = static_cast<float>(ny);
            }
            return;
        }
        if (action == MouseAction::ActionLeft) {
            if (event.buttonData() == MouseAction::DataDown) {
                event.cancel();
                if (gPreviewRect.w > 0 && gPreviewRect.h > 0 && gPreviewRect.contains(x, y)) {
                    gPositionDragging = true;
                    gDragOffsetX      = x - static_cast<float>(gPreviewRect.x);
                    gDragOffsetY      = y - static_cast<float>(gPreviewRect.y);
                }
            } else if (event.buttonData() == MouseAction::DataUp) {
                gPositionDragging = false;
            }
            return;
        }
        if (action == MouseAction::ActionWheel) {
            event.cancel();
        }
        return;
    }

    if (action == MouseAction::ActionMove) return;
    if (action == MouseAction::ActionWheel) {
        event.cancel();
        int const wheel = static_cast<int>(event.buttonData());
        gScroll = std::clamp(gScroll + (wheel >= 0 ? -1 : 1), 0, gMaxScroll);
        return;
    }
    if (action == MouseAction::ActionLeft) {
        if (event.buttonData() == MouseAction::DataDown) {
            // Consume only the press; releases are left to the game so held
            // button state cannot stick (reference: Uncrafting Table UI).
            event.cancel();
            onLeftDown(*client, x, y);
        }
        return;
    }
    if (action == MouseAction::ActionRight) {
        if (event.buttonData() == MouseAction::DataDown) event.cancel();
        // Right release: DO NOT cancel.
    }
}

void renderSettings(MinecraftUIRenderContext& context, ClientInstance& client) {
    if (!gOpen) return;

    render::HudGraphics g(context, client);
    int const sw = g.screenWidth();
    int const sh = g.screenHeight();
    if (sw < 160 || sh < 120) return;
    gScreenW = sw;
    gScreenH = sh;

    gHits.clear();

    if (gPage == Page::Position) {
        // The world is the background here: draw no dim layer and no settings
        // chrome, only the real HUD card and the bottom instruction line.
        gPreviewRect = {};
        renderJadesPreview(context, client);
        int px = 0, py = 0, pw = 0, ph = 0;
        if (getLastJadesHudRect(px, py, pw, ph)) {
            gPreviewRect = Rect{px, py, pw, ph};
        }
        std::string const hint = i18n::tr("position.hint");
        float             hintScale = 0.85f;
        int               hintW     = g.stringWidth(hint, hintScale);
        if (hintW > sw - 16 && hintW > 0) {
            hintScale *= static_cast<float>(sw - 16) / static_cast<float>(hintW);
            hintW = g.stringWidth(hint, hintScale);
        }
        int const hintX = (sw - hintW) / 2;
        int const hintY = sh - 20;
        int const hintH = std::max(1, static_cast<int>(std::ceil(10.0f * hintScale)));
        int const padX  = 5;
        int const padY  = 3;
        g.fill(
            static_cast<float>(std::max(0, hintX - padX)),
            static_cast<float>(std::max(0, hintY - padY)),
            static_cast<float>(std::min(sw, hintX + hintW + padX)),
            static_cast<float>(std::min(sh, hintY + hintH + padY)),
            0xE6000000u
        );
        g.drawString(hint, hintX, hintY, 0xFFFFFFFFu, true, hintScale);
        g.flush();
        return;
    }

    // Dim the world and show the real in-game tooltip preview on subpages.
    g.fill(0.0f, 0.0f, static_cast<float>(sw), static_cast<float>(sh), gPage == Page::Home ? 0x99000000u : 0xA0080A12u);

    if (gPage == Page::Home) {
        int const titleScale = 2;
        std::string const title = i18n::tr("brand.name");
        int const titleW = g.stringWidth(title, 2.0f);
        g.drawString(title, (sw - titleW) / 2, sh / 3 - 20, 0xFFFFFFFFu, true, 2.0f);
        std::string const subtitle = i18n::tr("home.subtitle");
        int const subtitleW = g.stringWidth(subtitle, 0.85f);
        g.drawString(subtitle, (sw - subtitleW) / 2, sh / 3 + 4, 0xFFB7B7B7u, true, 0.85f);

        int const bw = std::min(132, (sw - 32) / 2 - 3);
        int const bh = 18;
        int const gap = 6;
        int const by = sh / 2 - 10;
        Rect const modBtn{sw / 2 - bw - 3, by, bw, bh};
        Rect const pluginBtn{sw / 2 + 3, by, bw, bh};
        Rect const doneBtn{sw / 2 - bw / 2, by + bh + 8, bw, bh};
        drawStoneButton(g, modBtn, i18n::tr("button.modSettings"), modBtn.contains(gMouseX, gMouseY));
        drawStoneButton(g, pluginBtn, i18n::tr("button.pluginSettings"), pluginBtn.contains(gMouseX, gMouseY));
        drawStoneButton(g, doneBtn, i18n::tr("button.done"), doneBtn.contains(gMouseX, gMouseY));
        gHits.push_back(HitRegion{modBtn, "root:mod"});
        gHits.push_back(HitRegion{pluginBtn, "root:plugins"});
        gHits.push_back(HitRegion{doneBtn, "root:done"});

        bool birthdayShown = false;
        int  birthdayYears = 0;
        if (birthdayAge(birthdayYears)) {
            int const eggW = std::min(160, sw - 16);
            int const eggY = std::max(sh - 28, by + bh + 8 + bh + 6);
            if (eggY + bh <= sh) {
                Rect const birthdayBtn{sw / 2 - eggW / 2, eggY, eggW, bh};
                drawBirthdayButton(g, birthdayBtn, birthdayBtn.contains(gMouseX, gMouseY), birthdayYears);
                gHits.push_back(HitRegion{birthdayBtn, "root:birthday"});
                birthdayShown = true;
            }
        }
        if (ui::isSpringFestivalSeason()) {
            std::string const greeting = i18n::tr("home.springGreeting");
            int const greetingW = g.stringWidth(greeting, 1.0f);
            int const greetingY = birthdayShown ? sh - 46 : sh - 22;
            g.drawString(greeting, (sw - greetingW) / 2, greetingY, 0xFFFFD15Au, true, 1.0f);
        }
        g.flush();
        return;
    }

    // REAL preview: same renderer, theme, alignment and card as the in-game HUD.
    renderJadesPreview(context, client);

    int const top = 46;
    int const footerY = sh - 23;
    bool const isMod = gPage == Page::ModSettings;

    // Bottom-right buttons.
    int const btnH = 16;
    int const saveW = 92;
    Rect const saveBtn{sw - saveW - 8, footerY, saveW, btnH};
    Rect const backBtn{sw - saveW - 8 - 62 - 4, footerY, 62, btnH};
    drawStoneButton(g, backBtn, i18n::tr("button.back"), backBtn.contains(gMouseX, gMouseY), 0.85f);
    drawStoneButton(g, saveBtn, i18n::tr("button.saveExit"), saveBtn.contains(gMouseX, gMouseY), 0.8f);
    gHits.push_back(HitRegion{backBtn, "back"});
    gHits.push_back(HitRegion{saveBtn, "save_exit"});

    std::vector<UiRow> allRows = isMod ? buildModRows(gTab) : buildPluginRows();
    std::string const query = toLower(gSearch);
    std::vector<UiRow> rows;
    for (auto const& row : allRows) {
        if (matches(row.key, row.label, query)) rows.push_back(row);
    }

    Rect mainArea{};
    if (isMod) {
        Rect const sidebar{6, top, 116, sh - top - 28};
        drawSidebarFrame(g, sidebar);

        gSearchRect = Rect{sidebar.x + 5, sidebar.y + 5, sidebar.w - 10, 13};
        drawSearchBox(g, gSearchRect, i18n::tr("settings.search"));
        gHits.push_back(HitRegion{gSearchRect, "search"});

        int const tabY = gSearchRect.y + 17;
        for (int i = 0; i < static_cast<int>(kModTabs.size()); ++i) {
            Rect const tabRect{sidebar.x + 4, tabY + i * 15, sidebar.w - 8, 14};
            bool const selected = i == gTab;
            if (selected) {
                g.fill(static_cast<float>(tabRect.x), static_cast<float>(tabRect.y), static_cast<float>(tabRect.x + tabRect.w), static_cast<float>(tabRect.y + tabRect.h), 0xFF2C3148u);
                g.fill(static_cast<float>(tabRect.x), static_cast<float>(tabRect.y), static_cast<float>(tabRect.x + 2), static_cast<float>(tabRect.y + tabRect.h), 0xFF9BA8FFu);
            } else if (tabRect.contains(gMouseX, gMouseY)) {
                g.fill(static_cast<float>(tabRect.x), static_cast<float>(tabRect.y), static_cast<float>(tabRect.x + tabRect.w), static_cast<float>(tabRect.y + tabRect.h), 0xFF1F2233u);
            }
            g.drawString(i18n::tr(kModTabs[static_cast<std::size_t>(i)]), tabRect.x + 7, tabRect.y + 2, selected ? 0xFFFFFFFFu : 0xFFC7C9D8u, false, 0.85f);
            gHits.push_back(HitRegion{tabRect, "tab:" + std::to_string(i)});
        }
        mainArea = Rect{sidebar.x + sidebar.w + 8, top, sw - (sidebar.x + sidebar.w + 8) - 8, sh - top - 28};
        g.drawString(i18n::tr(kModTabs[static_cast<std::size_t>(gTab)]), mainArea.x + 6, mainArea.y + 1, 0xFFAEB5D8u, false, 0.9f);
    } else {
        mainArea = Rect{12, top, sw - 24, sh - top - 28};
        g.drawString(i18n::tr("settings.pluginsTitle"), mainArea.x + 4, mainArea.y + 1, 0xFFAEB5D8u, false, 0.9f);
        gSearchRect = Rect{mainArea.x + mainArea.w - 140, mainArea.y, 136, 13};
        drawSearchBox(g, gSearchRect, i18n::tr("settings.search"));
        gHits.push_back(HitRegion{gSearchRect, "search"});
    }

    int const listY = mainArea.y + 18;
    int const listBottom = footerY - 3;
    int const rowH = 15;
    int const maxRows = std::max(1, (listBottom - listY) / rowH);
    gMaxScroll = std::max(0, static_cast<int>(rows.size()) - maxRows);
    gScroll = std::clamp(gScroll, 0, gMaxScroll);

    int const controlW = std::min(120, std::max(72, mainArea.w / 3));
    int visible = 0;
    for (int i = gScroll; i < static_cast<int>(rows.size()) && visible < maxRows; ++i, ++visible) {
        UiRow const& row = rows[static_cast<std::size_t>(i)];
        Rect const rr{mainArea.x, listY + visible * rowH, mainArea.w, rowH - 2};
        if (row.kind != RowKind::Info && rr.contains(gMouseX, gMouseY)) {
            g.fill(static_cast<float>(rr.x), static_cast<float>(rr.y), static_cast<float>(rr.x + rr.w), static_cast<float>(rr.y + rr.h), 0xFF1C1E2Au);
        }
        g.drawString(row.label, rr.x + 8, rr.y + 2, 0xFFE2E4F2u, true, 0.85f);

        if (row.kind == RowKind::Info) {
            int const vw = g.stringWidth(row.value, 0.85f);
            g.drawString(row.value, rr.x + rr.w - vw - 8, rr.y + 2, 0xFF9AA1C5u, false, 0.85f);
            continue;
        }
        Rect const ctrl{rr.x + rr.w - controlW - 4, rr.y, controlW, rr.h};
        bool const hovered = ctrl.contains(gMouseX, gMouseY);
        uint32_t textColor = 0xFFFFFFFFu;
        std::string text = row.value;
        bool const bindingHere = row.kind == RowKind::Keybind && row.key == "keybind:" + gBindingAction;
        if (row.kind == RowKind::Toggle) textColor = row.on ? 0xFF8CFFA3u : 0xFFFF8E8Eu;
        drawStoneButton(g, ctrl, text, hovered, 0.8f, textColor, bindingHere);
        gHits.push_back(HitRegion{ctrl, "row:" + row.key});
    }

    if (rows.empty()) {
        g.drawString(i18n::tr("settings.noMatches"), mainArea.x + 8, listY + 3, 0xFF9AA1C5u, false, 0.85f);
    }

    if (gMaxScroll > 0) {
        int const trackY = listY;
        int const trackH = maxRows * rowH - 2;
        int const thumbH = std::max(6, trackH * maxRows / static_cast<int>(rows.size()));
        int const thumbY = trackY + (trackH - thumbH) * gScroll / std::max(1, gMaxScroll);
        g.fill(static_cast<float>(mainArea.x + mainArea.w - 3), static_cast<float>(trackY), static_cast<float>(mainArea.x + mainArea.w - 1), static_cast<float>(trackY + trackH), 0xFF2A2E40u);
        g.fill(static_cast<float>(mainArea.x + mainArea.w - 3), static_cast<float>(thumbY), static_cast<float>(mainArea.x + mainArea.w - 1), static_cast<float>(thumbY + thumbH), 0xFF8D9AFFu);
    }

    g.flush();
}

} // namespace jades::ui
