#pragma once

#include <cstdint>
#include <memory>
#include <string>

class MinecraftUIRenderContext;
class ClientInstance;
class ItemStack;
class Font;

namespace jades::render {

/// Minimal immediate-mode wrapper for drawing the HUD from AfterUIRenderEvent.
/// The item drawing path follows the working HUD renderer in the local
/// "Sophisticated Backpacks LeviLamina" reference: create a
/// BaseActorRenderContext and call its ItemRenderer::renderGuiItemNew directly.
class HudGraphics {
public:
    static constexpr int kLineHeight = 10;

    HudGraphics(MinecraftUIRenderContext& context, ClientInstance& client);
    ~HudGraphics();

    HudGraphics(HudGraphics const&)            = delete;
    HudGraphics& operator=(HudGraphics const&) = delete;

    [[nodiscard]] int   screenWidth() const noexcept { return mScreenWidth; }
    [[nodiscard]] int   screenHeight() const noexcept { return mScreenHeight; }

    void fill(float x0, float y0, float x1, float y1, uint32_t argb);
    void drawString(
        std::string const& text,
        int                x,
        int                y,
        uint32_t           argb,
        bool               shadow = false,
        float              scale  = 1.0f
    );
    [[nodiscard]] int stringWidth(std::string const& text, float scale = 1.0f);

    /// x/y are the top-left corner in GUI coordinates; scale 1.0 is the
    /// vanilla 16x16 item size.
    void renderItem(ItemStack const& stack, float x, float y, float scale);

    /// Multiplies the alpha of subsequent background fills.
    void setBackgroundAlpha(float alpha);
    /// Multiplies the alpha of subsequent text and foreground item icons.
    void setTextAlpha(float alpha);

    /// Saves the current UI clipping rectangle and intersects it with this
    /// logical GUI rectangle. Call popClip() to restore the saved rectangle.
    void pushClip(int x, int y, int w, int h);
    void popClip();

    void flush();

private:
    Font& getFont();

    MinecraftUIRenderContext& mContext;
    ClientInstance&           mClient;
    int                       mScreenWidth  = 0;
    int                       mScreenHeight = 0;
    float                     mGuiScale     = 1.0f;
    float                     mBackgroundAlpha = 1.0f;
    float                     mTextAlpha       = 1.0f;
    bool                      mTextPending    = false;
    std::shared_ptr<Font>     mFont;

    struct Impl;
    std::unique_ptr<Impl> mImpl;
};

} // namespace jades::render
