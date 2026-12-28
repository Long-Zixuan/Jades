#include "ui/Theme.h"

namespace jades::ui {

namespace {

std::vector<Theme> buildThemes() {
    std::vector<Theme> list;

    Theme dark{};
    dark.id              = "dark";
    dark.displayName     = "Dark";
    dark.panelBackground = 0xE6141414u;
    dark.borderTop       = 0xFF2E2E2Fu;
    dark.borderMiddle    = 0xFF272728u;
    dark.borderBottom    = 0xFF202021u;
    dark.textPrimary     = 0xFFFFFFFFu;
    dark.textNamespace   = 0xFF5454FCu;
    dark.textMuted       = 0xFF8FA1B9u;
    dark.accent          = 0xFF7E8CE0u;
    dark.progressBack    = 0xFF000000u;
    dark.progressFill    = 0xFF0CFF00u;
    dark.light           = false;
    dark.shadow          = true;
    dark.borderWidth     = 1;
    dark.padding         = 3;
    list.push_back(dark);

    Theme classic{};
    classic.id              = "classic";
    classic.displayName     = "Classic";
    classic.panelBackground = 0xF0100010u;
    classic.borderTop       = 0xFF7A2BE0u;
    classic.borderMiddle    = 0xFF5000A0u;
    classic.borderBottom    = 0xFF3A0070u;
    classic.textPrimary     = 0xFFFFFFFFu;
    classic.textNamespace   = 0xFFB49CFFu;
    classic.textMuted       = 0xFFA99BC0u;
    classic.accent          = 0xFFC060FFu;
    classic.success         = 0xFF55FF55u;
    classic.warning         = 0xFFFFD24Au;
    classic.danger          = 0xFFFF6565u;
    classic.progressBack    = 0xFF000000u;
    classic.progressFill    = 0xFF66FF66u;
    classic.light           = false;
    classic.shadow          = true;
    classic.borderWidth     = 2;
    classic.padding         = 4;
    list.push_back(classic);

    Theme oneProbe{};
    oneProbe.id              = "oneprobe";
    oneProbe.displayName     = "One Probe";
    oneProbe.panelBackground = 0xE0101410u;
    oneProbe.borderTop       = 0xFF4FCB62u;
    oneProbe.borderMiddle    = 0xFF2C8F3Cu;
    oneProbe.borderBottom    = 0xFF1B5E28u;
    oneProbe.textPrimary     = 0xFFF5FFF5u;
    oneProbe.textNamespace   = 0xFF9FE0BFu;
    oneProbe.textMuted       = 0xFFA8C7B2u;
    oneProbe.accent          = 0xFF66FF88u;
    oneProbe.success         = 0xFF55FF55u;
    oneProbe.warning         = 0xFFFFE066u;
    oneProbe.danger          = 0xFFFF6B6Bu;
    oneProbe.progressBack    = 0xFF0A1A0Cu;
    oneProbe.progressFill    = 0xFF41D65Au;
    oneProbe.light           = false;
    oneProbe.shadow          = true;
    oneProbe.borderWidth     = 2;
    oneProbe.padding         = 4;
    list.push_back(oneProbe);

    Theme create{};
    create.id              = "create";
    create.displayName     = "Create";
    create.panelBackground = 0xF2F3E6CCu;
    create.borderTop       = 0xFF7D633Au;
    create.borderMiddle    = 0xFF5C4728u;
    create.borderBottom    = 0xFF3D2E17u;
    create.textPrimary     = 0xFF2B2118u;
    create.textNamespace   = 0xFF1D5C68u;
    create.textMuted       = 0xFF6E5C47u;
    create.accent          = 0xFF9C5A2Cu;
    create.success         = 0xFF1E7A2Eu;
    create.warning         = 0xFF9C6A00u;
    create.danger          = 0xFF9C1E1Eu;
    create.progressBack    = 0xFF3A2C1Eu;
    create.progressFill    = 0xFF3E9C48u;
    create.light           = true;
    create.shadow          = true;
    create.borderWidth     = 2;
    create.padding         = 4;
    list.push_back(create);

    Theme slim{};
    slim.id              = "slim";
    slim.displayName     = "Slim";
    slim.panelBackground = 0xD0101010u;
    slim.borderTop       = 0xFF3B3F48u;
    slim.borderMiddle    = 0xFF2C3038u;
    slim.borderBottom    = 0xFF202328u;
    slim.textPrimary     = 0xFFF0F2F5u;
    slim.textNamespace   = 0xFF7EA6FFu;
    slim.textMuted       = 0xFF93A0B5u;
    slim.accent          = 0xFF8FA1B9u;
    slim.success         = 0xFF55FF55u;
    slim.warning         = 0xFFFFC107u;
    slim.danger          = 0xFFFF5555u;
    slim.progressBack    = 0xFF000000u;
    slim.progressFill    = 0xFF6CDBFFu;
    slim.light           = false;
    slim.shadow          = false;
    slim.borderWidth     = 1;
    slim.padding         = 2;
    list.push_back(slim);

    return list;
}

} // namespace

std::vector<Theme> const& themes() {
    static std::vector<Theme> const list = buildThemes();
    return list;
}

Theme const& themeById(std::string_view id) {
    for (auto const& theme : themes()) {
        if (theme.id == id) {
            return theme;
        }
    }
    return themes().front();
}

std::string_view nextThemeId(std::string_view id) {
    auto const& list = themes();
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].id == id) {
            return list[(i + 1) % list.size()].id;
        }
    }
    return list.front().id;
}

std::string_view previousThemeId(std::string_view id) {
    auto const& list = themes();
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].id == id) {
            return list[(i + list.size() - 1) % list.size()].id;
        }
    }
    return list.front().id;
}

} // namespace jades::ui
