#include "ui/JadesHud.h"

#include "game/TargetInfo.h"
#include "render/HudGraphics.h"
#include "ui/PixelIcons.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace jades {

namespace {

constexpr uint32_t kPanelBackground = 0xE6141414u;
constexpr uint32_t kBorderTop       = 0xFF2E2E2Fu;
constexpr uint32_t kBorderMiddle    = 0xFF272728u;
constexpr uint32_t kBorderBottom    = 0xFF202021u;
constexpr uint32_t kTextWhite       = 0xFFFFFFFFu;
constexpr uint32_t kTextNamespace   = 0xFF5454FCu;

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

constexpr int   kEntityTextX       = 3;
constexpr int   kEntityNameY       = 3;
constexpr int   kEntityHeartX      = 4;
constexpr int   kEntityHealthY     = 14;
constexpr int   kEntityNamespaceY  = 25;

constexpr float kNamespaceScaleF   = 0.75f;
constexpr float kToolCell          = 0.75f;
constexpr float kToolRightMargin   = 3.0f;
constexpr float kToolY             = 2.75f;
constexpr float kCrossDX           = 8.0f;
constexpr float kCrossDY           = 6.0f;

std::string displayNamespace(std::string value) {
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

/// 1 logical-pixel reference border with lighter top/upper sides and darker
/// bottom/lower sides, matching the near-black tooltip in the reference image.
void drawReferencePanel(render::HudGraphics& g, int x, int y, int w, int h) {
    g.fill(static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + w), static_cast<float>(y + h), kPanelBackground);

    g.fill(static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + w), static_cast<float>(y + 1), kBorderTop);
    g.fill(static_cast<float>(x), static_cast<float>(y + h - 1), static_cast<float>(x + w), static_cast<float>(y + h), kBorderBottom);

    int const topEnd = y + std::max(2, (h * 42) / 100);
    int const midEnd = y + std::max(topEnd - y + 1, (h * 78) / 100);

    auto const drawSide = [&](int sideX) {
        g.fill(static_cast<float>(sideX), static_cast<float>(y + 1), static_cast<float>(sideX + 1), static_cast<float>(topEnd), kBorderTop);
        g.fill(static_cast<float>(sideX), static_cast<float>(topEnd), static_cast<float>(sideX + 1), static_cast<float>(midEnd), kBorderMiddle);
        g.fill(static_cast<float>(sideX), static_cast<float>(midEnd), static_cast<float>(sideX + 1), static_cast<float>(y + h - 1), kBorderBottom);
    };
    drawSide(x);
    drawSide(x + w - 1);
}

int blockCardWidth(render::HudGraphics& g, TargetInfo const& target) {
    bool const hasToolIcon = target.toolIcon != ToolIcon::None && !target.toolStack.isNull();

    int const nameW = g.stringWidth(target.name, 1.0f);
    std::string const nsText = displayNamespace(target.modNamespace);
    int const nsW = g.stringWidth(nsText, kNamespaceScaleF);

    // With an icon the right 15 logical px are reserved for the 12 px sprite and
    // its 3 px margin. Reference: 24 + 25-char-name + gap + 15 -> min 71.
    int const desired = std::max({
        kBlockMinWidth,
        kBlockTextX + nameW + (hasToolIcon ? 5 : 4) + (hasToolIcon ? 15 : 0),
        kBlockTextX + nsW + 4,
    });
    int const maxW = std::max(kBlockMinWidth, g.screenWidth() - 16);
    return std::min(desired, maxW);
}

int entityCardWidth(render::HudGraphics& g, TargetInfo const& target) {
    std::string const healthText =
        std::to_string(std::max(0, target.health)) + "/" + std::to_string(std::max(0, target.maxHealth));
    std::string const nsText = displayNamespace(target.modNamespace);

    int const healthW = g.stringWidth(healthText, 1.0f);
    int const nameW   = g.stringWidth(target.name, 1.0f);
    int const nsW     = g.stringWidth(nsText, kNamespaceScaleF);

    // Reference geometry: heart starts at x+4 (9x9 sprite), namespace at x+3.
    // A single pixel heart followed by "current/max" is the unified health
    // format requested for this mod; the card grows only if the number is long.
    int const healthEnd = kEntityHeartX + 9 + 3 + healthW;
    int const desired = std::max({
        kEntityMinWidth,
        healthEnd + 4,
        kEntityTextX + nameW + 4,
        kEntityTextX + nsW + 4,
    });
    int const maxW = std::max(kEntityMinWidth, g.screenWidth() - 16);
    return std::min(desired, maxW);
}

void drawBlockCard(render::HudGraphics& g, int x, int y, int w, TargetInfo const& target) {
    bool const hasToolIcon = target.toolIcon != ToolIcon::None && !target.toolStack.isNull();
    std::string const nsText = displayNamespace(target.modNamespace);

    drawReferencePanel(g, x, y, w, kBlockHeight);

    float const toolX = static_cast<float>(x + w) - kToolRightMargin - 16.0f * kToolCell;
    float const toolY = static_cast<float>(y) + kToolY;
    if (hasToolIcon) {
        // The reference uses the actual wooden pickaxe item sprite at 0.75x.
        // Render real wooden tools for every category via the game renderer.
        g.renderItem(target.toolStack, toolX, toolY, kToolCell);
    }

    if (target.hasItemIcon) {
        // Scale 1.0 gives the 16x16 block icon (64 physical px at GUI scale 4)
        // exactly as in the reference. Pickup animation state is cleared when
        // TargetInfo is built so renderGuiItemNew cannot stretch the icon.
        g.renderItem(target.iconStack, x + kBlockIconX, y + kBlockIconY, kBlockItemScale);
    }

    if (hasToolIcon && !target.canHarvest) {
        // Only an actual harvest failure gets the red X. A slower-but-valid
        // tool (or bare hands on grass/dirt/wood) never gets this marker.
        ui::drawUnavailableCross(g, toolX + kCrossDX, toolY + kCrossDY, 1.0f);
    }

    int const nameMaxW = w - kBlockTextX - (hasToolIcon ? 20 : 4);
    int const nsMaxW   = w - kBlockTextX - 4;
    std::string const shownName = fitText(g, target.name, nameMaxW, 1.0f);
    std::string const shownNs   = fitText(g, nsText, nsMaxW, kNamespaceScaleF);
    std::string const formattedNs = std::string("\xC2\xA7o") + shownNs;

    g.drawString(shownName, x + kBlockTextX, y + kBlockNameY, kTextWhite, true, 1.0f);
    g.drawString(formattedNs, x + kBlockTextX, y + kBlockNamespaceY, kTextNamespace, true, kNamespaceScaleF);

    if (!target.hasItemIcon) {
        g.drawString("?", x + kBlockIconX + 4, y + kBlockIconY + 6, kTextWhite, true, 1.0f);
    }
}

void drawEntityCard(render::HudGraphics& g, int x, int y, int w, TargetInfo const& target) {
    std::string const healthText =
        std::to_string(std::max(0, target.health)) + "/" + std::to_string(std::max(0, target.maxHealth));
    std::string const nsText = displayNamespace(target.modNamespace);

    drawReferencePanel(g, x, y, w, kEntityHeight);

    ui::drawHeart(g, static_cast<float>(x + kEntityHeartX), static_cast<float>(y + kEntityHealthY), 1.0f);

    std::string const shownName     = fitText(g, target.name, w - kEntityTextX - 4, 1.0f);
    std::string const shownNs       = fitText(g, nsText, w - kEntityTextX - 4, kNamespaceScaleF);
    std::string const shownHealth   = fitText(g, healthText, std::max(0, w - (kEntityHeartX + 12) - 3), 1.0f);
    std::string const formattedNs   = std::string("\xC2\xA7o") + shownNs;

    g.drawString(shownName, x + kEntityTextX, y + kEntityNameY, kTextWhite, true, 1.0f);
    g.drawString(
        shownHealth,
        x + kEntityHeartX + 9 + 3,
        y + kEntityHealthY,
        kTextWhite,
        true,
        1.0f
    );
    g.drawString(formattedNs, x + kEntityTextX, y + kEntityNamespaceY, kTextNamespace, true, kNamespaceScaleF);
}

} // namespace

void renderJadesHud(MinecraftUIRenderContext& context, ClientInstance& client, TargetInfo const& target) {
    if (!target.valid()) {
        return;
    }

    render::HudGraphics g(context, client);
    int const           screenW = g.screenWidth();
    int const           screenH = g.screenHeight();
    if (screenW < 160 || screenH < 100) {
        return;
    }

    bool const isBlock = target.kind == TargetKind::Block;
    int const  h       = isBlock ? kBlockHeight : kEntityHeight;
    int        y       = 10;
    if (y + h > screenH - 6) {
        y = std::max(4, screenH - h - 6);
    }

    if (isBlock) {
        int const w = blockCardWidth(g, target);
        int const x = (screenW - w) / 2;
        drawBlockCard(g, x, y, w, target);
    } else {
        int const w = entityCardWidth(g, target);
        int const x = (screenW - w) / 2;
        drawEntityCard(g, x, y, w, target);
    }
    g.flush();
}

} // namespace jades
