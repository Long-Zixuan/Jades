#pragma once

namespace jades::render {
class HudGraphics;
}

namespace jades::ui {

/// 9x9 pixel heart matching the reference sheet: red fill, dark-red shading,
/// black outline and a single upper-left highlight. `cell` is in GUI pixels.
void drawHeart(render::HudGraphics& g, float x, float y, float cell = 1.0f);

/// Red pixel X with a dark-red drop shadow. It is drawn only when the held
/// item cannot harvest the targeted block (not merely because it is slower).
void drawUnavailableCross(render::HudGraphics& g, float x, float y, float cell = 1.0f);

} // namespace jades::ui
