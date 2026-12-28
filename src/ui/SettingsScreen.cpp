#include "ui/SettingsScreen.h"

#include "config/Settings.h"
#include "render/HudGraphics.h"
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

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include <windows.h>

#pragma comment(lib, "user32")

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

enum class HitKind { Row, Search, Reset, Close };

struct HitRegion {
    Rect               rect{};
    HitKind            kind = HitKind::Row;
    std::string        key;
};

struct RowDef {
    std::string_view key;
    std::string_view label;
};

constexpr std::array<RowDef, 11> kRows{{
    {"theme", "主题 Theme"},
    {"position", "位置 Position"},
    {"profile", "配置档案 Profile"},
    {"showNamespace", "命名空间 Namespace"},
    {"showTool", "工具图标 Tool icon"},
    {"showContainer", "容器内容 Container"},
    {"showOwner", "宠物主人 Pet owner"},
    {"showHealth", "生命 Health"},
    {"showArmor", "护甲 Armor"},
    {"showEffects", "状态效果 Effects"},
    {"showDetailsOnShift", "按住 Shift 显示详情"},
}};

bool  gOpen          = false;
bool  gSearchFocused = false;
std::string gSearch;
int   gScroll         = 0;
int   gMaxScroll      = 0;
float gMouseX         = 0.0f;
float gMouseY         = 0.0f;
Rect  gSearchRect{};
Rect  gResetRect{};
Rect  gCloseRect{};
std::vector<HitRegion> gHits;
ll::event::ListenerPtr gExitListener;
bool                   gHookInstalled = false;

std::string toLower(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

void refreshSettings(bool save = true) {
    if (save) {
        config::saveSettings();
    }
}

std::string rowValue(std::string_view key) {
    auto const& cfg = config::settingsConst();
    if (key == "theme") return std::string(themeById(cfg.theme).displayName);
    if (key == "position") return config::positionLabel(cfg.position);
    if (key == "profile") return std::to_string(cfg.profile) + " / 3";
    if (key == "showNamespace") return cfg.showNamespace ? "开" : "关";
    if (key == "showTool") return cfg.showTool ? "开" : "关";
    if (key == "showContainer") return cfg.showContainer ? "开" : "关";
    if (key == "showOwner") return cfg.showOwner ? "开" : "关";
    if (key == "showHealth") return cfg.showHealth ? "开" : "关";
    if (key == "showArmor") return cfg.showArmor ? "开" : "关";
    if (key == "showEffects") return cfg.showEffects ? "开" : "关";
    if (key == "showDetailsOnShift") return cfg.showDetailsOnShift ? "开" : "关";
    return {};
}

void activateRow(std::string_view key) {
    auto& cfg = config::settings();
    if (key == "theme") {
        cfg.theme = std::string(nextThemeId(cfg.theme));
    } else if (key == "position") {
        auto const& names = config::positionNames();
        auto it = std::find(names.begin(), names.end(), cfg.position);
        std::size_t index = it == names.end() ? 0 : static_cast<std::size_t>(it - names.begin());
        cfg.position = names[(index + 1) % names.size()];
    } else if (key == "profile") {
        config::switchProfile((cfg.profile + 1) % 4);
        return;
    } else if (key == "showNamespace") cfg.showNamespace = !cfg.showNamespace;
    else if (key == "showTool") cfg.showTool = !cfg.showTool;
    else if (key == "showContainer") cfg.showContainer = !cfg.showContainer;
    else if (key == "showOwner") cfg.showOwner = !cfg.showOwner;
    else if (key == "showHealth") cfg.showHealth = !cfg.showHealth;
    else if (key == "showArmor") cfg.showArmor = !cfg.showArmor;
    else if (key == "showEffects") cfg.showEffects = !cfg.showEffects;
    else if (key == "showDetailsOnShift") cfg.showDetailsOnShift = !cfg.showDetailsOnShift;
    refreshSettings();
}

std::vector<RowDef> filteredRows() {
    std::vector<RowDef> rows;
    std::string const query = toLower(gSearch);
    for (auto const& row : kRows) {
        if (query.empty()) {
            rows.push_back(row);
            continue;
        }
        if (toLower(std::string(row.label)).find(query) != std::string::npos
            || toLower(std::string(row.key)).find(query) != std::string::npos) {
            rows.push_back(row);
        }
    }
    return rows;
}

int findInt(std::vector<std::string> const& list, std::string const& value) {
    auto it = std::find(list.begin(), list.end(), value);
    return it == list.end() ? 0 : static_cast<int>(it - list.begin());
}

void drawFilledFrame(render::HudGraphics& g, Rect const& r, uint32_t background, uint32_t border) {
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), background);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + 1), border);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y + r.h - 1), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), border);
    g.fill(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.x + 1), static_cast<float>(r.y + r.h), border);
    g.fill(static_cast<float>(r.x + r.w - 1), static_cast<float>(r.y), static_cast<float>(r.x + r.w), static_cast<float>(r.y + r.h), border);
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
    gOpen          = false;
    gSearchFocused = false;
    gSearch.clear();
    gScroll    = 0;
    gMaxScroll = 0;
    gHits.clear();
}

void openSettings(ClientInstance& client) {
    gOpen          = true;
    gSearchFocused = false;
    gSearch.clear();
    gScroll   = 0;
    gMaxScroll = 0;
    if (client.getMouseGrabbed()) {
        client.releaseMouse();
    }
}

void closeSettings(ClientInstance& client) {
    clearSettingsState();
    if (client.isInWorldAndNotShowingAnyMenuScreens() && !client.getMouseGrabbed()) {
        client.grabMouse();
    }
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

void onLeftDown(ClientInstance& client, float x, float y) {
    if (gSearchRect.contains(x, y)) {
        gSearchFocused = true;
        return;
    }
    gSearchFocused = false;
    for (auto const& hit : gHits) {
        if (!hit.rect.contains(x, y)) continue;
        switch (hit.kind) {
        case HitKind::Row:
            activateRow(hit.key);
            return;
        case HitKind::Reset:
            config::resetCurrentProfile();
            gScroll = 0;
            return;
        case HitKind::Close:
            closeSettings(client);
            return;
        case HitKind::Search:
            gSearchFocused = true;
            return;
        }
    }
}

} // namespace

bool isSettingsOpen() { return gOpen; }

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
        if (auto client = ll::service::getClientInstance(); client) {
            closeSettings(*client);
        } else {
            clearSettingsState();
        }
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
        if (!event.isDown() || event.keyCode() != Keyboard::Numpad0 || event.controller().mTextboxIsFocused) {
            return false;
        }
        if (!client || !client->isInWorldAndNotShowingAnyMenuScreens()) {
            return false;
        }
        openSettings(*client);
        event.cancel();
        return true;
    }

    int const key = event.keyCode();
    if (event.isDown()) {
        if (key == Keyboard::Escape || key == Keyboard::Numpad0) {
            event.cancel();
            if (client) closeSettings(*client);
            return true;
        }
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
    // Cancel every key event while the modal is open (including key-up, so
    // held movement keys cannot keep moving the player behind the panel).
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

    if (action == MouseAction::ActionMove) {
        return;
    }
    if (action == MouseAction::ActionWheel) {
        event.cancel();
        int const wheel = static_cast<int>(event.buttonData());
        gScroll = std::clamp(gScroll + (wheel >= 0 ? -1 : 1), 0, gMaxScroll);
        return;
    }
    if (action == MouseAction::ActionLeft) {
        if (event.buttonData() == MouseAction::DataDown) {
            // Consume only the press; the release is intentionally left to the
            // game so input state is released normally (same pattern as the
            // Uncrafting Table reference).
            event.cancel();
            onLeftDown(*client, x, y);
        }
        // Left button release: DO NOT cancel.
        return;
    }
    if (action == MouseAction::ActionRight) {
        if (event.buttonData() == MouseAction::DataDown) {
            event.cancel();
        }
        // Right button release: DO NOT cancel.
    }
}

void renderSettings(MinecraftUIRenderContext& context, ClientInstance& client) {
    if (!gOpen) return;

    render::HudGraphics g(context, client);
    int const sw = g.screenWidth();
    int const sh = g.screenHeight();
    if (sw < 160 || sh < 120) return;

    auto const& cfg = config::settingsConst();
    auto const& preview = themeById(cfg.theme);

    int const pw = std::min(340, sw - 16);
    int const ph = std::min(252, sh - 10);
    int const px = (sw - pw) / 2;
    int const py = std::max(4, (sh - ph) / 2);

    // Modal panel (fixed dark chrome so the selected tooltip theme stays legible).
    g.fill(static_cast<float>(px), static_cast<float>(py), static_cast<float>(px + pw), static_cast<float>(py + ph), 0xF7191B24u);
    g.fill(static_cast<float>(px), static_cast<float>(py), static_cast<float>(px + pw), static_cast<float>(py + 1), 0xFF7D86C8u);
    g.fill(static_cast<float>(px), static_cast<float>(py + ph - 1), static_cast<float>(px + pw), static_cast<float>(py + ph), 0xFF34384Du);
    g.fill(static_cast<float>(px), static_cast<float>(py), static_cast<float>(px + 1), static_cast<float>(py + ph), 0xFF7D86C8u);
    g.fill(static_cast<float>(px + pw - 1), static_cast<float>(py), static_cast<float>(px + pw), static_cast<float>(py + ph), 0xFF34384Du);

    g.drawString("Jades 设置", px + 12, py + 7, 0xFFFFFFFFu, true, 1.0f);
    std::string const hint = "Numpad0 开关 · ESC 关闭";
    int const hintW = g.stringWidth(hint, 0.7f);
    g.drawString(hint, px + pw - hintW - 12, py + 9, 0xFF9AA2C4u, true, 0.7f);

    // Live palette preview of the currently selected tooltip theme.
    Rect const previewRect{px + 12, py + 20, pw - 24, 26};
    drawFilledFrame(g, previewRect, preview.panelBackground, preview.borderTop);
    g.drawString("预览 Preview", previewRect.x + 8, previewRect.y + 6, preview.textPrimary, preview.shadow, 1.0f);
    std::string const themeName(preview.displayName);
    int const themeW = g.stringWidth(themeName, 0.85f);
    g.drawString(themeName, previewRect.x + previewRect.w - themeW - 8, previewRect.y + 8, preview.textNamespace, preview.shadow, 0.85f);
    // small progress / accent swatch
    g.fill(static_cast<float>(previewRect.x + 8), static_cast<float>(previewRect.y + 19), static_cast<float>(previewRect.x + 78), static_cast<float>(previewRect.y + 21), preview.progressBack);
    g.fill(static_cast<float>(previewRect.x + 8), static_cast<float>(previewRect.y + 19), static_cast<float>(previewRect.x + 54), static_cast<float>(previewRect.y + 20), preview.progressFill);

    gSearchRect = Rect{px + 12, py + 51, pw - 24, 12};
    drawFilledFrame(g, gSearchRect, 0xFF101219u, gSearchFocused ? 0xFF8D9AFFu : 0xFF3A4058u);
    std::string searchText = gSearch.empty() ? std::string("搜索设置 (字母/数字)...") : gSearch;
    if (gSearchFocused) searchText.push_back('_');
    g.drawString(searchText, gSearchRect.x + 4, gSearchRect.y + 1, gSearch.empty() && !gSearchFocused ? 0xFF707894u : 0xFFF0F2FFu, false, 0.8f);

    auto rows = filteredRows();
    int const listY = py + 68;
    int const footerH = 18;
    int const listBottom = py + ph - footerH - 2;
    int const rowH = 12;
    int const maxRows = std::max(1, (listBottom - listY) / rowH);
    gMaxScroll = std::max(0, static_cast<int>(rows.size()) - maxRows);
    gScroll = std::clamp(gScroll, 0, gMaxScroll);

    gHits.clear();
    gHits.push_back(HitRegion{gSearchRect, HitKind::Search, {}});

    int visible = 0;
    for (int i = gScroll; i < static_cast<int>(rows.size()) && visible < maxRows; ++i, ++visible) {
        auto const& row = rows[static_cast<std::size_t>(i)];
        Rect const rr{px + 8, listY + visible * rowH, pw - 16, rowH - 1};
        if (rr.contains(gMouseX, gMouseY)) {
            g.fill(static_cast<float>(rr.x), static_cast<float>(rr.y), static_cast<float>(rr.x + rr.w), static_cast<float>(rr.y + rr.h), 0xFF272B3Au);
        }
        bool const isCycle = row.key == "theme" || row.key == "position" || row.key == "profile";
        bool const on = rowValue(row.key) == "开";
        g.drawString(std::string(row.label), rr.x + 6, rr.y + 1, 0xFFDDE2FFu, false, 0.85f);
        std::string const value = rowValue(row.key);
        int const valueW = g.stringWidth(value, 0.85f);
        uint32_t const valueColor = isCycle ? 0xFFB8C4FFu : (on ? 0xFF8CFFA3u : 0xFFFF8E8Eu);
        g.drawString(value, rr.x + rr.w - valueW - 6, rr.y + 1, valueColor, false, 0.85f);
        gHits.push_back(HitRegion{rr, HitKind::Row, std::string(row.key)});
    }
    if (rows.empty()) {
        g.drawString("没有匹配的设置项", px + 16, listY + 3, 0xFF9AA2C4u, false, 0.85f);
    }

    if (gMaxScroll > 0) {
        int const trackH = maxRows * rowH - 2;
        int const thumbH = std::max(6, trackH * maxRows / static_cast<int>(rows.size()));
        int const thumbY = listY + (trackH - thumbH) * gScroll / std::max(1, gMaxScroll);
        g.fill(static_cast<float>(px + pw - 7), static_cast<float>(listY), static_cast<float>(px + pw - 5), static_cast<float>(listY + trackH), 0xFF2A2E40u);
        g.fill(static_cast<float>(px + pw - 7), static_cast<float>(thumbY), static_cast<float>(px + pw - 5), static_cast<float>(thumbY + thumbH), 0xFF8D9AFFu);
    }

    // Footer buttons.
    int const buttonY = py + ph - 17;
    gResetRect = Rect{px + 12, buttonY, 79, 12};
    gCloseRect = Rect{px + pw - 12 - 48, buttonY, 48, 12};
    drawFilledFrame(g, gResetRect, 0xFF2A2E40u, 0xFF586080u);
    drawFilledFrame(g, gCloseRect, 0xFF2A2E40u, 0xFF586080u);
    g.drawString("重置 Reset", gResetRect.x + 5, gResetRect.y + 1, 0xFFDDE2FFu, false, 0.75f);
    int const closeW = g.stringWidth("关闭 Close", 0.75f);
    g.drawString("关闭 Close", gCloseRect.x + (gCloseRect.w - closeW) / 2, gCloseRect.y + 1, 0xFFDDE2FFu, false, 0.75f);
    gHits.push_back(HitRegion{gResetRect, HitKind::Reset, {}});
    gHits.push_back(HitRegion{gCloseRect, HitKind::Close, {}});

    g.flush();
}

} // namespace jades::ui
