#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jades::ui {

/// A self-contained colour/style palette for the HUD. All themes are drawn from
/// code; no third-party art assets are copied.
struct Theme {
    std::string_view id;
    std::string_view displayName;

    uint32_t panelBackground = 0xE6141414u;
    uint32_t borderTop       = 0xFF2E2E2Fu;
    uint32_t borderMiddle    = 0xFF272728u;
    uint32_t borderBottom    = 0xFF202021u;

    uint32_t textPrimary   = 0xFFFFFFFFu;
    uint32_t textNamespace = 0xFF5454FCu;
    uint32_t textMuted     = 0xFF8FA1B9u;
    uint32_t accent        = 0xFF7E8CE0u;
    uint32_t success       = 0xFF55FF55u;
    uint32_t warning       = 0xFFFFC107u;
    uint32_t danger        = 0xFFFF5555u;

    uint32_t progressBack = 0xFF000000u;
    uint32_t progressFill = 0xFF0CFF00u;

    bool light       = false;
    bool shadow      = true;
    int  borderWidth = 1;
    int  padding     = 3;
};

std::vector<Theme> const& themes();
Theme const&              themeById(std::string_view id);
/// Seasonal override used only while the selected theme is the default dark
/// theme; it is intentionally not part of themes() or the theme picker.
Theme const&              springFestivalTheme();
std::string_view          nextThemeId(std::string_view id);
std::string_view          previousThemeId(std::string_view id);

} // namespace jades::ui
