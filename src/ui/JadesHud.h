#pragma once

class ClientInstance;
class MinecraftUIRenderContext;

namespace jades {

struct TargetInfo;

/// Draws the target card in GUI coordinates. Caller has already verified that
/// the client is in gameplay HUD and target.valid() is true.
void renderJadesHud(MinecraftUIRenderContext& context, ClientInstance& client, TargetInfo const& target, bool animate = true);

/// Renders a real in-game style sample card using the current settings/theme.
/// Used by the settings screen as its live preview.
void renderJadesPreview(MinecraftUIRenderContext& context, ClientInstance& client);

} // namespace jades
