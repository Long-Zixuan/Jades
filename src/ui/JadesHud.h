#pragma once

class ClientInstance;
class MinecraftUIRenderContext;

namespace jades {

struct TargetInfo;

/// Draws the target card in GUI coordinates. Caller has already verified that
/// the client is in gameplay HUD and target.valid() is true.
void renderJadesHud(MinecraftUIRenderContext& context, ClientInstance& client, TargetInfo const& target);

} // namespace jades
