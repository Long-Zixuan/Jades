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
    classic.panelBackground = 0xF417121Au;
    classic.borderTop       = 0xFF4E18C6u;
    classic.borderMiddle    = 0xFF3F13A4u;
    classic.borderBottom    = 0xFF2E0B7Au;
    classic.textPrimary     = 0xFFFFFFFFu;
    classic.textNamespace   = 0xFF5454FCu;
    classic.textMuted       = 0xFFB1A8D6u;
    classic.accent          = 0xFF9A72FFu;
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
    oneProbe.panelBackground = 0xF20C5772u;
    oneProbe.borderTop       = 0xFF797EBBu;
    oneProbe.borderMiddle    = 0xFF6C72ADu;
    oneProbe.borderBottom    = 0xFF5A609Au;
    oneProbe.textPrimary     = 0xFFFFFFFFu;
    oneProbe.textNamespace   = 0xFF5454FCu;
    oneProbe.textMuted       = 0xFFBFD8E3u;
    oneProbe.accent          = 0xFF8E96D8u;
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
    create.panelBackground = 0xF20C1008u;
    create.borderTop       = 0xFF555746u;
    create.borderMiddle    = 0xFF3F4234u;
    create.borderBottom    = 0xFF2A2C23u;
    create.textPrimary     = 0xFFFFFFFFu;
    create.textNamespace   = 0xFF5454FCu;
    create.textMuted       = 0xFFAAB09Cu;
    create.accent          = 0xFF9BB58Au;
    create.success         = 0xFF7FE08Au;
    create.warning         = 0xFFFFD166u;
    create.danger          = 0xFFFF7070u;
    create.progressBack    = 0xFF1B2116u;
    create.progressFill    = 0xFF77C98Au;
    create.light           = false;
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

Theme const& springFestivalTheme() {
    static Theme const theme = [] {
        Theme t{};
        t.id              = "spring";
        t.displayName     = "Spring Festival";
        t.panelBackground = 0xF8A3161Bu;
        t.borderTop       = 0xFFFFD45Au;
        t.borderMiddle    = 0xFFFFB83Fu;
        t.borderBottom    = 0xFFC98A24u;
        t.textPrimary     = 0xFFFFF4D8u;
        t.textNamespace   = 0xFFFFD86Au;
        t.textMuted       = 0xFFF2C8A4u;
        t.accent          = 0xFFFFD15Au;
        t.success         = 0xFF9CE49Au;
        t.warning         = 0xFFFFE08Au;
        t.danger          = 0xFFFF8F86u;
        t.progressBack    = 0xFF450E11u;
        t.progressFill    = 0xFFFFD15Au;
        t.light           = false;
        t.shadow          = true;
        t.borderWidth     = 2;
        t.padding         = 4;
        return t;
    }();
    return theme;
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
