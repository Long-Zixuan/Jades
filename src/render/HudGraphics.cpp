#include "render/HudGraphics.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/FontHandle.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/ScreenSizeData.h"
#include "mc/client/gui/TextAlignment.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/renderer/BaseActorRenderContext.h"
#include "mc/client/renderer/actor/ItemRenderer.h"
#include "mc/client/renderer/screen/MinecraftUIRenderContext.h"
#include "mc/deps/core/math/Color.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace jades::render {

namespace {

mce::Color toColor(uint32_t argb) {
    float const a = static_cast<float>((argb >> 24) & 0xFFu) / 255.0f;
    float const r = static_cast<float>((argb >> 16) & 0xFFu) / 255.0f;
    float const g = static_cast<float>((argb >> 8) & 0xFFu) / 255.0f;
    float const b = static_cast<float>(argb & 0xFFu) / 255.0f;
    return mce::Color(r, g, b, a);
}

float alphaOf(uint32_t argb) {
    return static_cast<float>((argb >> 24) & 0xFFu) / 255.0f;
}

} // namespace

struct HudGraphics::Impl {
    // The render context owns GPU resources and is deliberately created only
    // while an item icon is drawn in this frame.
    std::optional<BaseActorRenderContext> actorContext;
};

HudGraphics::HudGraphics(MinecraftUIRenderContext& context, ClientInstance& client)
: mContext(context),
  mClient(client),
  mImpl(std::make_unique<Impl>()) {
    auto guiData = mClient.getGuiData();
    mGuiScale = guiData->mGuiScale;
    auto const& uiSize = guiData->mScreenSizeData.get().clientUIScreenSize.get();
    mScreenWidth       = static_cast<int>(uiSize.x);
    mScreenHeight      = static_cast<int>(uiSize.y);
}

HudGraphics::~HudGraphics() {
    flush();
    mImpl.reset();
}

Font& HudGraphics::getFont() {
    if (!mFont) {
        FontHandle handle = mClient.getFontHandle();
        mFont             = handle.mDefaultFont;
    }
    return *mFont;
}

void HudGraphics::flush() {
    if (!mTextPending) {
        return;
    }
    mTextPending = false;
    mContext.flushText(0.0f, std::nullopt);
}

void HudGraphics::setBackgroundAlpha(float alpha) { mBackgroundAlpha = std::clamp(alpha, 0.0f, 1.0f); }

void HudGraphics::setTextAlpha(float alpha) { mTextAlpha = std::clamp(alpha, 0.0f, 1.0f); }

void HudGraphics::pushClip(int x, int y, int w, int h) {
    flush();
    mContext.saveCurrentClippingRectangle();
    RectangleArea const rect{
        static_cast<float>(x),
        static_cast<float>(x + std::max(1, w)),
        static_cast<float>(y),
        static_cast<float>(y + std::max(1, h)),
    };
    mContext.setClippingRectangle(rect);
}

void HudGraphics::popClip() {
    flush();
    mContext.restoreSavedClippingRectangle();
}

void HudGraphics::fill(float x0, float y0, float x1, float y1, uint32_t argb) {
    if (x1 <= x0 || y1 <= y0) {
        return;
    }

    flush();
    RectangleArea const rect{x0, x1, y0, y1};
    uint32_t const alphaBits = static_cast<uint32_t>(std::clamp(alphaOf(argb) * mBackgroundAlpha, 0.0f, 1.0f) * 255.0f) << 24;
    uint32_t const shaded = (argb & 0x00FFFFFFu) | alphaBits;
    mContext.fillRectangle(rect, toColor(shaded), alphaOf(shaded));
}

void HudGraphics::drawString(
    std::string const& text,
    int                x,
    int                y,
    uint32_t           argb,
    bool               shadow,
    float              scale
) {
    if (text.empty()) {
        return;
    }

    int const lineHeight = std::max(1, static_cast<int>(std::ceil(kLineHeight * scale)));
    RectangleArea const rect{
        static_cast<float>(x),
        static_cast<float>(mScreenWidth),
        static_cast<float>(y),
        static_cast<float>(y + lineHeight),
    };
    TextMeasureData const measure{scale, 0.0f, shadow, false, false, ui::TextAlignment::Left};
    CaretMeasureData const caret{0, false};
    uint32_t const alphaBits = static_cast<uint32_t>(std::clamp(alphaOf(argb) * mTextAlpha, 0.0f, 1.0f) * 255.0f) << 24;
    uint32_t const shaded = (argb & 0x00FFFFFFu) | alphaBits;
    mContext.drawText(
        getFont(),
        rect,
        std::string(text),
        toColor(shaded),
        alphaOf(shaded),
        ui::TextAlignment::Left,
        measure,
        caret
    );
    mTextPending = true;
}

int HudGraphics::stringWidth(std::string const& text, float scale) {
    if (text.empty()) {
        return 0;
    }
    return mContext.getLineLength(getFont(), text, scale, false);
}

void HudGraphics::renderItem(ItemStack const& stack, float x, float y, float scale) {
    if (stack.isNull() || !stack.mItem) {
        return;
    }

    flush();
    if (!mImpl->actorContext) {
        mImpl->actorContext.emplace(mContext.mScreenContext, mClient, mClient.getMinecraftGame());
    }

    auto& renderContext = *mImpl->actorContext;
    // Use the renderer owned by the actor context rather than
    // ClientInstance::getItemRenderer(). This is the exact flat-GUI item path
    // that the Sophisticated Backpacks HUD relies on for un-stretched icons.
    renderContext.mItemRenderer.renderGuiItemNew(
        renderContext,
        stack,
        0,
        x,
        y,
        false,
        mTextAlpha,
        1.0f,
        scale,
        0
    );
}

} // namespace jades::render
