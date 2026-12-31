#include "ui/JadesHud.h"

#include "game/ItemStackUtil.h"
#include "game/TargetInfo.h"
#include "render/HudGraphics.h"
#include "ui/PixelIcons.h"
#include "ui/EasterEggAvatar.h"
#include "ui/SpringFestival.h"

#include "config/Settings.h"
#include "i18n/Language.h"
#include "ui/Theme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace jades {

namespace {

using ui::Theme;

constexpr uint32_t kPanelBackground = 0xE6141414u;
constexpr uint32_t kBorderTop       = 0xFF2E2E2Fu;
constexpr uint32_t kBorderMiddle    = 0xFF272728u;
constexpr uint32_t kBorderBottom    = 0xFF202021u;
constexpr uint32_t kTextWhite       = 0xFFFFFFFFu;
constexpr uint32_t kTextNamespace   = 0xFF5454FCu;
constexpr uint32_t kTextMuted       = 0xFF8FA1B9u;

// Logical GUI sizes measured from the supplied reference images, which were
// captured at GUI scale 4:
//   block card   284x104 physical px -> 71x26 logical
//   entity card  196x148 physical px -> 49x37 logical
constexpr int kBlockMinWidth = 71;
constexpr int kBlockHeight   = 26;
constexpr int kEntityMinWidth = 49;
constexpr int kEntityHeight   = 37;

constexpr int   kBlockIconX        = 5;
constexpr int   kBlockIconY        = 4;
constexpr int   kBlockTextX        = 24;
constexpr int   kBlockNameY        = 3;
constexpr int   kBlockNamespaceY   = 14;
constexpr float kBlockItemScale    = 1.0f;

constexpr float kIdScaleF         = 0.7f;
constexpr int   kIdLineStep       = 10;
constexpr uint32_t kTextId       = 0xFF9E9E9Eu;

constexpr int   kEntityTextX       = 3;
constexpr int   kEntityNameY       = 3;
constexpr int   kEntityHeartX      = 4;
constexpr int   kEntityHealthY     = 14;
constexpr int   kEntityNamespaceY  = 25;
constexpr int   kEntityAvatarX      = 4;
constexpr int   kEntityAvatarY      = 4;
constexpr int   kEntityAvatarInset  = 21;

constexpr int kContainerChestIconX = 8;
constexpr int kContainerChestIconY = 7;
constexpr int kContainerTextX      = 25;
constexpr int kContainerTitleY     = 3;
constexpr int kContainerGridX      = 27;
constexpr int kContainerGridY      = 14;
constexpr int kContainerSlotStep   = 18;
constexpr int kContainerMaxColumns = 9;

constexpr float kNamespaceScaleF   = 0.75f;
constexpr float kToolCell          = 0.75f;
constexpr float kToolRightMargin   = 3.0f;
constexpr float kToolY             = 2.75f;
constexpr float kCrossDX           = 8.0f;
constexpr float kCrossDY           = 6.0f;

constexpr float kSizeAnimationSeconds = 0.18f;

struct SizeAnimationState {
    bool                               initialized = false;
    float                              fromW       = 0.0f;
    float                              fromH       = 0.0f;
    float                              toW         = 0.0f;
    float                              toH         = 0.0f;
    float                              currentW    = 0.0f;
    float                              currentH    = 0.0f;
    std::chrono::steady_clock::time_point start{};
    std::chrono::steady_clock::time_point lastSeen{};
};

SizeAnimationState gSizeAnimation;

bool gHasLastHudRect = false;
int  gLastHudX        = 0;
int  gLastHudY        = 0;
int  gLastHudW        = 0;
int  gLastHudH        = 0;

std::string displayNamespace(std::string value) {
    auto const& cfg = config::settingsConst();
    if (cfg.translateModNames && !value.empty()) {
        std::string lower;
        std::string compact;
        lower.reserve(value.size());
        compact.reserve(value.size());
        for (char const c : value) {
            char lc = c;
            if (lc >= 'A' && lc <= 'Z') lc = static_cast<char>(lc - 'A' + 'a');
            lower.push_back(lc);
            if (lc != '_' && lc != '-' && lc != ' ') compact.push_back(lc);
        }
        std::string const lowerKey = "mod." + lower;
        std::string const compactKey = "mod." + compact;
        std::string translated = i18n::tr(lowerKey);
        if (translated != lowerKey) return translated;
        if (compactKey != lowerKey) {
            translated = i18n::tr(compactKey);
            if (translated != compactKey) return translated;
        }
    }
    if (!value.empty() && value.front() >= 'a' && value.front() <= 'z') {
        value.front() = static_cast<char>(value.front() - 'a' + 'A');
    }
    return value;
}

std::string fitText(render::HudGraphics& g, std::string const& text, int maxWidth, float scale) {
    if (maxWidth <= 0 || text.empty()) {
        return {};
    }
    if (g.stringWidth(text, scale) <= maxWidth) {
        return text;
    }

    std::string const suffix = "...";
    int const         suffixWidth = g.stringWidth(suffix, scale);
    if (suffixWidth > maxWidth) {
        return {};
    }

    std::string shortened = text;
    while (!shortened.empty() && g.stringWidth(shortened, scale) + suffixWidth > maxWidth) {
        // Pop one complete UTF-8 code point so Chinese names remain valid.
        do {
            shortened.pop_back();
        } while (!shortened.empty() && (static_cast<unsigned char>(shortened.back()) & 0xC0u) == 0x80u);
    }
    return shortened + suffix;
}

/// Theme-driven tooltip frame. Dark/Classic/One Probe/Slim use a near-black
/// body; Create uses a parchment body. Shapes are code-generated rectangles.
void drawReferencePanel(render::HudGraphics& g, int x, int y, int w, int h, Theme const& theme) {
    g.fill(static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + w), static_cast<float>(y + h), theme.panelBackground);

    int const bw = std::max(1, theme.borderWidth);
    for (int t = 0; t < bw; ++t) {
        uint32_t const topColor = t == 0 ? theme.borderTop : theme.borderMiddle;
        g.fill(static_cast<float>(x + t), static_cast<float>(y + t), static_cast<float>(x + w - t), static_cast<float>(y + t + 1), topColor);
        g.fill(static_cast<float>(x + t), static_cast<float>(y + h - t - 1), static_cast<float>(x + w - t), static_cast<float>(y + h - t), theme.borderBottom);

        int const topEnd = y + std::max(2, (h * 42) / 100);
        int const midEnd = y + std::max(topEnd - y + 1, (h * 78) / 100);
        auto const drawSide = [&](int sideX) {
            g.fill(static_cast<float>(sideX), static_cast<float>(y + t + 1), static_cast<float>(sideX + 1), static_cast<float>(topEnd), theme.borderTop);
            g.fill(static_cast<float>(sideX), static_cast<float>(topEnd), static_cast<float>(sideX + 1), static_cast<float>(midEnd), theme.borderMiddle);
            g.fill(static_cast<float>(sideX), static_cast<float>(midEnd), static_cast<float>(sideX + 1), static_cast<float>(y + h - t - 1), theme.borderBottom);
        };
        drawSide(x + t);
        drawSide(x + w - t - 1);
    }

    if (theme.id == "spring" && w >= 24 && h >= 20) {
        constexpr uint32_t kGold = 0xFFFFE68Au;
        auto const ornament = [&](int ox, int oy) {
            g.fill(static_cast<float>(ox), static_cast<float>(oy), static_cast<float>(ox + 2), static_cast<float>(oy + 2), kGold);
        };
        ornament(x + 1, y + 1);
        ornament(x + w - 3, y + 1);
        ornament(x + 1, y + h - 3);
        ornament(x + w - 3, y + h - 3);
        if (w >= 56) {
            int const mid = x + w / 2 - 1;
            g.fill(static_cast<float>(mid), static_cast<float>(y + 1), static_cast<float>(mid + 2), static_cast<float>(y + 3), kGold);
        }
    }
}

bool toolVisible(TargetInfo const& target) {
    return config::settingsConst().showTool && target.toolIcon != ToolIcon::None && !target.toolStack.isNull();
}

constexpr float kExtraScale = 0.8f;
constexpr int   kExtraStep  = 10;

int extraLinesHeight(TargetInfo const& target) {
    return target.extraLines.empty() ? 0 : static_cast<int>(target.extraLines.size()) * kExtraStep + 1;
}

int extraLinesWidth(render::HudGraphics& g, TargetInfo const& target) {
    int widest = 0;
    for (auto const& line : target.extraLines) {
        int width = g.stringWidth(line.text, kExtraScale);
        if (line.hasIcon && !line.icon.isNull()) {
            width += 10;
        }
        widest = std::max(widest, width);
    }
    return widest;
}

void drawExtraLines(render::HudGraphics& g, int x, int y, int w, TargetInfo const& target, Theme const& theme) {
    int cy = y;
    for (auto const& line : target.extraLines) {
        int tx = x + 5;
        if (line.hasIcon && !line.icon.isNull()) {
            g.renderItem(line.icon, static_cast<float>(x + 4), static_cast<float>(cy - 1), 0.5f);
            tx = x + 14;
        }
        std::string const shown = fitText(g, line.text, w - (tx - x) - 4, kExtraScale);
        g.drawString(shown, tx, cy, theme.textPrimary, theme.shadow, kExtraScale);
        cy += kExtraStep;
    }
}

bool idLineVisible(TargetInfo const& target) {
    return config::settingsConst().showId && !target.typeId.empty();
}

int blockBaseHeight(TargetInfo const& target) {
    auto const& cfg = config::settingsConst();
    return kBlockHeight + ((idLineVisible(target) && cfg.showNamespace) ? kIdLineStep : 0);
}

int entityBaseHeight(TargetInfo const& target) {
    auto const& cfg = config::settingsConst();
    return kEntityHeight + ((idLineVisible(target) && cfg.showNamespace) ? kIdLineStep : 0);
}

int blockCardWidth(render::HudGraphics& g, TargetInfo const& target) {
    bool const hasToolIcon = toolVisible(target);
    auto const& cfg        = config::settingsConst();

    int const nameW = g.stringWidth(target.name, 1.0f);
    int const nsW   = cfg.showNamespace ? g.stringWidth(displayNamespace(target.modNamespace), kNamespaceScaleF) : 0;
    int const idW   = idLineVisible(target) ? g.stringWidth(target.typeId, kIdScaleF) : 0;
    int const extraW = extraLinesWidth(g, target);

    int const desired = std::max({
        kBlockMinWidth,
        kBlockTextX + nameW + (hasToolIcon ? 5 : 4) + (hasToolIcon ? 15 : 0),
        cfg.showNamespace ? kBlockTextX + nsW + 4 : 0,
        idW > 0 ? kBlockTextX + idW + 4 : 0,
        extraW > 0 ? extraW + 10 : 0,
    });
    int const maxW = std::max(kBlockMinWidth, g.screenWidth() - 16);
    return std::min(desired, maxW);
}

void drawEasterEggAvatar(render::HudGraphics& g, int x, int y) {
    int const size = ui::kEasterEggAvatarSize;
    for (int row = 0; row < size; ++row) {
        int start = 0;
        while (start < size) {
            std::uint32_t const color = ui::kEasterEggAvatarPixels[static_cast<std::size_t>(row * size + start)];
            int end = start + 1;
            while (end < size
                   && ui::kEasterEggAvatarPixels[static_cast<std::size_t>(row * size + end)] == color) {
                ++end;
            }
            if ((color >> 24) != 0) {
                g.fill(
                    static_cast<float>(x + start),
                    static_cast<float>(y + row),
                    static_cast<float>(x + end),
                    static_cast<float>(y + row + 1),
                    color
                );
            }
            start = end;
        }
    }
}

int entityCardWidth(render::HudGraphics& g, TargetInfo const& target) {
    auto const& cfg = config::settingsConst();
    std::string const healthText =
        std::to_string(std::max(0, target.health)) + "/" + std::to_string(std::max(0, target.maxHealth));
    bool const hasAvatar = target.hasAvatarIcon;
    int const  textX     = kEntityTextX + (hasAvatar ? kEntityAvatarInset : 0);
    int const  heartX    = kEntityHeartX + (hasAvatar ? kEntityAvatarInset : 0);
    int const  minWidth  = hasAvatar ? kBlockMinWidth : kEntityMinWidth;
    int const healthW = cfg.showHealth ? g.stringWidth(healthText, 1.0f) : 0;
    int const nameW   = g.stringWidth(target.name, 1.0f);
    int const nsW     = cfg.showNamespace ? g.stringWidth(displayNamespace(target.modNamespace), kNamespaceScaleF) : 0;
    int const idW     = idLineVisible(target) ? g.stringWidth(target.typeId, kIdScaleF) : 0;
    int const extraW  = extraLinesWidth(g, target);

    int const healthEnd = heartX + 9 + 3 + healthW;
    int const desired = std::max({
        minWidth,
        cfg.showHealth ? healthEnd + 4 : 0,
        textX + nameW + 4,
        cfg.showNamespace ? textX + nsW + 4 : 0,
        idW > 0 ? textX + idW + 4 : 0,
        extraW > 0 ? extraW + 10 : 0,
    });
    int const maxW = std::max(minWidth, g.screenWidth() - 16);
    return std::min(desired, maxW);
}

struct ContainerLayout {
    int width      = 0;
    int height     = 0;
    int rows       = 1;
    int columns    = 1;
    int idY        = 0;
    int namespaceY = 0;
};

ContainerLayout containerLayout(render::HudGraphics& g, TargetInfo const& target) {
    int const count = static_cast<int>(target.containerEntries.size());
    int const cols  = std::clamp(count, 1, kContainerMaxColumns);
    int const rows  = std::max(1, (count + kContainerMaxColumns - 1) / kContainerMaxColumns);
    bool const hasToolIcon = toolVisible(target);
    auto const& cfg = config::settingsConst();

    int const nameW   = g.stringWidth(target.name, 1.0f);
    int const nsW     = cfg.showNamespace ? g.stringWidth(displayNamespace(target.modNamespace), kNamespaceScaleF) : 0;
    int const idW     = idLineVisible(target) ? g.stringWidth(target.typeId, kIdScaleF) : 0;
    int const gridW   = kContainerGridX + cols * kContainerSlotStep + 4;
    int const headerW = kContainerTextX + nameW + (hasToolIcon ? 20 : 4);
    int const footerW = cfg.showNamespace ? kContainerTextX + nsW + 4 : 0;
    int const idLineW = idW > 0 ? kContainerTextX + idW + 4 : 0;
    int const extraW  = extraLinesWidth(g, target);
    int const maxW    = std::max(kBlockMinWidth, g.screenWidth() - 16);
    int const width   = std::min(maxW, std::max({kBlockMinWidth, gridW, headerW, footerW, idLineW, extraW > 0 ? extraW + 10 : 0}));
    int const idY     = kContainerGridY + rows * kContainerSlotStep + 2;
    int const nsY     = idY + ((idLineVisible(target) && cfg.showNamespace) ? kIdLineStep : 0);
    int const height  = nsY + 12;

    return {width, height, rows, cols, idY, nsY};
}

void drawBlockCard(render::HudGraphics& g, int x, int y, int w, int h, TargetInfo const& target, Theme const& theme) {
    bool const hasToolIcon = toolVisible(target);
    auto const& cfg        = config::settingsConst();
    std::string const nsText = displayNamespace(target.modNamespace);

    drawReferencePanel(g, x, y, w, h, theme);

    float const toolX = static_cast<float>(x + w) - kToolRightMargin - 16.0f * kToolCell;
    float const toolY = static_cast<float>(y) + kToolY;
    if (hasToolIcon) {
        g.renderItem(target.toolStack, toolX, toolY, kToolCell);
    }
    if (target.hasItemIcon) {
        g.renderItem(target.iconStack, static_cast<float>(x + kBlockIconX), static_cast<float>(y + kBlockIconY), kBlockItemScale);
    }
    if (hasToolIcon && !target.canHarvest) {
        ui::drawUnavailableCross(g, toolX + kCrossDX, toolY + kCrossDY, 1.0f);
    }

    int const nameMaxW = w - kBlockTextX - (hasToolIcon ? 20 : 4);
    int const nsMaxW   = w - kBlockTextX - 4;
    std::string const shownName = fitText(g, target.name, nameMaxW, 1.0f);
    std::string const formattedNs = std::string("\xC2\xA7o") + fitText(g, nsText, nsMaxW, kNamespaceScaleF);

    g.drawString(shownName, x + kBlockTextX, y + kBlockNameY, theme.textPrimary, theme.shadow, 1.0f);
    bool const showIdLine = idLineVisible(target);
    if (showIdLine) {
        g.drawString(
            fitText(g, target.typeId, w - kBlockTextX - 4, kIdScaleF),
            x + kBlockTextX,
            y + kBlockNamespaceY,
            kTextId,
            theme.shadow,
            kIdScaleF
        );
    }
    if (cfg.showNamespace) {
        int const nsY = kBlockNamespaceY + ((showIdLine && cfg.showNamespace) ? kIdLineStep : 0);
        g.drawString(formattedNs, x + kBlockTextX, y + nsY, theme.textNamespace, theme.shadow, kNamespaceScaleF);
    }
    if (!target.hasItemIcon) {
        g.drawString("?", x + kBlockIconX + 4, y + kBlockIconY + 6, theme.textPrimary, theme.shadow, 1.0f);
    }
    if (!target.extraLines.empty()) {
        drawExtraLines(g, x, y + blockBaseHeight(target) + 1, w, target, theme);
    }
}

void drawEntityCard(render::HudGraphics& g, int x, int y, int w, int h, TargetInfo const& target, Theme const& theme) {
    auto const& cfg = config::settingsConst();
    std::string const healthText =
        std::to_string(std::max(0, target.health)) + "/" + std::to_string(std::max(0, target.maxHealth));
    std::string const nsText = displayNamespace(target.modNamespace);

    drawReferencePanel(g, x, y, w, h, theme);

    bool const hasAvatar = target.hasAvatarIcon;
    int const  textX     = kEntityTextX + (hasAvatar ? kEntityAvatarInset : 0);
    int const  heartX    = kEntityHeartX + (hasAvatar ? kEntityAvatarInset : 0);
    if (hasAvatar) {
        drawEasterEggAvatar(g, x + kEntityAvatarX, y + kEntityAvatarY);
    }
    if (cfg.showHealth) {
        ui::drawHeart(g, static_cast<float>(x + heartX), static_cast<float>(y + kEntityHealthY), 1.0f);
    }

    std::string const shownName = fitText(g, target.name, w - textX - 4, 1.0f);
    std::string const shownNs   = fitText(g, nsText, w - textX - 4, kNamespaceScaleF);
    std::string const shownHealth = fitText(g, healthText, std::max(0, w - (heartX + 12) - 3), 1.0f);
    std::string const formattedNs = std::string("\xC2\xA7o") + shownNs;

    g.drawString(shownName, x + textX, y + kEntityNameY, theme.textPrimary, theme.shadow, 1.0f);
    if (cfg.showHealth) {
        g.drawString(shownHealth, x + heartX + 9 + 3, y + kEntityHealthY, theme.textPrimary, theme.shadow, 1.0f);
    }
    bool const showIdLine = idLineVisible(target);
    if (showIdLine) {
        g.drawString(
            fitText(g, target.typeId, w - textX - 4, kIdScaleF),
            x + textX,
            y + kEntityNamespaceY,
            kTextId,
            theme.shadow,
            kIdScaleF
        );
    }
    if (cfg.showNamespace) {
        int const nsY = kEntityNamespaceY + ((showIdLine && cfg.showNamespace) ? kIdLineStep : 0);
        g.drawString(formattedNs, x + textX, y + nsY, theme.textNamespace, theme.shadow, kNamespaceScaleF);
    }
    if (!target.extraLines.empty()) {
        drawExtraLines(g, x, y + entityBaseHeight(target) + 1, w, target, theme);
    }
}

void drawContainerCard(
    render::HudGraphics& g,
    int                  x,
    int                  y,
    int                  h,
    ContainerLayout const& layout,
    TargetInfo const&    target,
    Theme const&         theme
) {
    bool const hasToolIcon = toolVisible(target);
    auto const& cfg        = config::settingsConst();
    std::string const nsText = displayNamespace(target.modNamespace);

    drawReferencePanel(g, x, y, layout.width, h, theme);

    float const toolX = static_cast<float>(x + layout.width) - kToolRightMargin - 16.0f * kToolCell;
    float const toolY = static_cast<float>(y) + kToolY;
    if (hasToolIcon) {
        g.renderItem(target.toolStack, toolX, toolY, kToolCell);
    }
    if (target.hasItemIcon) {
        g.renderItem(target.iconStack, static_cast<float>(x + kContainerChestIconX), static_cast<float>(y + kContainerChestIconY), 0.75f);
    }

    int const count = static_cast<int>(target.containerEntries.size());
    for (int i = 0; i < count; ++i) {
        int const slotX = x + kContainerGridX + (i % kContainerMaxColumns) * kContainerSlotStep;
        int const slotY = y + kContainerGridY + (i / kContainerMaxColumns) * kContainerSlotStep;
        g.renderItem(target.containerEntries[static_cast<std::size_t>(i)].stack, static_cast<float>(slotX), static_cast<float>(slotY), 1.0f);
    }

    for (int i = 0; i < count; ++i) {
        auto const& entry = target.containerEntries[static_cast<std::size_t>(i)];
        if (entry.maxDamage <= 0) continue;
        int const slotX = x + kContainerGridX + (i % kContainerMaxColumns) * kContainerSlotStep;
        int const slotY = y + kContainerGridY + (i / kContainerMaxColumns) * kContainerSlotStep;
        int const barX  = slotX + 2;
        int const barY  = slotY + 14;
        float ratio = 1.0f - static_cast<float>(entry.damage) / static_cast<float>(entry.maxDamage);
        ratio = std::clamp(ratio, 0.0f, 1.0f);
        uint32_t const color = ratio > 0.5f ? theme.success : (ratio > 0.25f ? theme.warning : theme.danger);
        g.fill(static_cast<float>(barX), static_cast<float>(barY), static_cast<float>(barX + 13), static_cast<float>(barY + 2), theme.progressBack);
        int const fillWidth = static_cast<int>(std::lround(13.0f * ratio));
        if (fillWidth > 0) {
            g.fill(static_cast<float>(barX), static_cast<float>(barY), static_cast<float>(barX + fillWidth), static_cast<float>(barY + 1), color);
        }
    }

    if (hasToolIcon && !target.canHarvest) {
        ui::drawUnavailableCross(g, toolX + kCrossDX, toolY + kCrossDY, 1.0f);
    }

    int const titleMaxW = layout.width - kContainerTextX - (hasToolIcon ? 20 : 4);
    std::string const shownTitle = fitText(g, target.name, titleMaxW, 1.0f);
    std::string const shownNs = fitText(g, nsText, layout.width - kContainerTextX - 4, kNamespaceScaleF);
    std::string const formattedNs = std::string("\xC2\xA7o") + shownNs;
    g.drawString(shownTitle, x + kContainerTextX, y + kContainerTitleY, theme.textPrimary, theme.shadow, 1.0f);
    if (idLineVisible(target)) {
        g.drawString(
            fitText(g, target.typeId, layout.width - kContainerTextX - 4, kIdScaleF),
            x + kContainerTextX,
            y + layout.idY,
            kTextId,
            theme.shadow,
            kIdScaleF
        );
    }
    if (cfg.showNamespace) {
        g.drawString(formattedNs, x + kContainerTextX, y + layout.namespaceY, theme.textNamespace, theme.shadow, kNamespaceScaleF);
    }
    if (count == 0) {
        g.drawString(i18n::tr("hud.empty"), x + kContainerGridX, y + kContainerGridY + 3, theme.textMuted, theme.shadow, 0.75f);
    }
    for (int i = 0; i < count; ++i) {
        int const stackCount = static_cast<int>(target.containerEntries[static_cast<std::size_t>(i)].stack.mCount);
        if (stackCount <= 1) continue;
        int const slotX = x + kContainerGridX + (i % kContainerMaxColumns) * kContainerSlotStep;
        int const slotY = y + kContainerGridY + (i / kContainerMaxColumns) * kContainerSlotStep;
        std::string const countText = std::to_string(stackCount);
        int const countW = g.stringWidth(countText, 0.5f);
        g.drawString(countText, slotX + 15 - countW, slotY + 12, theme.textPrimary, theme.shadow, 0.5f);
    }
    if (!target.extraLines.empty()) {
        drawExtraLines(g, x, y + layout.height + 1, layout.width, target, theme);
    }
}

} // namespace

void renderJadesHud(
    MinecraftUIRenderContext& context,
    ClientInstance&           client,
    TargetInfo const&         target,
    bool                      animate
) {
    if (!target.valid()) {
        return;
    }

    render::HudGraphics g(context, client);
    int const screenW = g.screenWidth();
    int const screenH = g.screenHeight();
    if (screenW < 160 || screenH < 100) {
        return;
    }

    auto const& cfg   = config::settingsConst();
    auto const& theme = (cfg.theme == "dark" && ui::isSpringFestivalSeason()) ? ui::springFestivalTheme() : ui::themeById(cfg.theme);
    g.setBackgroundAlpha(cfg.backgroundOpacity);
    g.setTextAlpha(cfg.textOpacity);

    bool const isBlock = target.kind == TargetKind::Block;
    bool const useContainer = isBlock && cfg.showContainer && target.hasContainer && screenW >= 220;
    int const extraH = extraLinesHeight(target);
    ContainerLayout container;
    int desiredW = 0;
    int desiredH = 0;
    if (useContainer) {
        container = containerLayout(g, target);
        desiredW  = container.width;
        desiredH  = container.height + extraH;
    } else if (isBlock) {
        desiredW = blockCardWidth(g, target);
        desiredH = blockBaseHeight(target) + extraH;
    } else {
        desiredW = entityCardWidth(g, target);
        desiredH = entityBaseHeight(target) + extraH;
    }

    int drawW = desiredW;
    int drawH = desiredH;
    bool clipped = false;
    if (animate && cfg.animateSize) {
        auto const now = std::chrono::steady_clock::now();
        bool const stale = !gSizeAnimation.initialized
                        || std::chrono::duration_cast<std::chrono::milliseconds>(
                               now - gSizeAnimation.lastSeen
                           ).count() > 400;
        if (stale) {
            gSizeAnimation.initialized = true;
            gSizeAnimation.fromW       = static_cast<float>(desiredW);
            gSizeAnimation.fromH       = static_cast<float>(desiredH);
            gSizeAnimation.toW         = static_cast<float>(desiredW);
            gSizeAnimation.toH         = static_cast<float>(desiredH);
            gSizeAnimation.currentW    = static_cast<float>(desiredW);
            gSizeAnimation.currentH    = static_cast<float>(desiredH);
            gSizeAnimation.start       = now;
        } else if (gSizeAnimation.toW != static_cast<float>(desiredW)
                   || gSizeAnimation.toH != static_cast<float>(desiredH)) {
            gSizeAnimation.fromW    = gSizeAnimation.currentW;
            gSizeAnimation.fromH    = gSizeAnimation.currentH;
            gSizeAnimation.toW      = static_cast<float>(desiredW);
            gSizeAnimation.toH      = static_cast<float>(desiredH);
            gSizeAnimation.start    = now;
        }
        gSizeAnimation.lastSeen = now;
        float const elapsed = std::chrono::duration<float>(now - gSizeAnimation.start).count();
        float const t       = std::clamp(elapsed / kSizeAnimationSeconds, 0.0f, 1.0f);
        gSizeAnimation.currentW = gSizeAnimation.fromW + (gSizeAnimation.toW - gSizeAnimation.fromW) * t;
        gSizeAnimation.currentH = gSizeAnimation.fromH + (gSizeAnimation.toH - gSizeAnimation.fromH) * t;
        drawW = std::max(1, static_cast<int>(std::lround(gSizeAnimation.currentW)));
        drawH = std::max(1, static_cast<int>(std::lround(gSizeAnimation.currentH)));
        clipped = drawW != desiredW || drawH != desiredH;
    } else {
        gSizeAnimation.initialized = false;
        gSizeAnimation.currentW    = static_cast<float>(desiredW);
        gSizeAnimation.currentH    = static_cast<float>(desiredH);
    }

    // Default position is the original top-centered placement: the center
    // anchor is 0.5 and the top edge is 10 GUI units. Dragging updates both.
    int x = static_cast<int>(
        std::floor(cfg.positionX * static_cast<float>(screenW) - static_cast<float>(drawW) * 0.5f)
    );
    int y = static_cast<int>(std::lround(cfg.positionY));
    x = std::clamp(x, 0, std::max(0, screenW - drawW));
    y = std::clamp(y, 0, std::max(0, screenH - drawH));

    gHasLastHudRect = true;
    gLastHudX        = x;
    gLastHudY        = y;
    gLastHudW        = drawW;
    gLastHudH        = drawH;

    if (clipped) {
        g.pushClip(x, y, drawW, drawH);
    }
    if (useContainer) {
        ContainerLayout animated = container;
        animated.width           = drawW;
        drawContainerCard(g, x, y, drawH, animated, target, theme);
    } else if (isBlock) {
        drawBlockCard(g, x, y, drawW, drawH, target, theme);
    } else {
        drawEntityCard(g, x, y, drawW, drawH, target, theme);
    }
    if (clipped) {
        g.popClip();
    }
    g.flush();
}

bool getLastJadesHudRect(int& x, int& y, int& width, int& height) {
    if (!gHasLastHudRect) return false;
    x      = gLastHudX;
    y      = gLastHudY;
    width  = gLastHudW;
    height = gLastHudH;
    return true;
}

void renderJadesPreview(MinecraftUIRenderContext& context, ClientInstance& client) {
    TargetInfo sample{};
    sample.kind         = TargetKind::Block;
    sample.typeId       = "minecraft:grass_block";
    sample.name         = i18n::tr("preview.blockName");
    sample.modNamespace = "minecraft";

    sample.iconStack.reinit("minecraft:grass_block", 1, 0);
    if (sample.iconStack.isNull() || !sample.iconStack.mItem) {
        sample.iconStack.reinit("minecraft:stone", 1, 0);
    }
    clearPickupAnimation(sample.iconStack);
    sample.hasItemIcon = !sample.iconStack.isNull() && static_cast<bool>(sample.iconStack.mItem);

    sample.tool     = i18n::tr("preview.toolName");
    sample.toolIcon = ToolIcon::Shovel;
    sample.toolTier = 0;
    sample.toolStack.reinit("minecraft:wooden_shovel", 1, 0);
    clearPickupAnimation(sample.toolStack);
    sample.canHarvest = true;
    renderJadesHud(context, client, sample, false);
}

} // namespace jades
