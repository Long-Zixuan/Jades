#pragma once

class ClientInstance;
class MinecraftUIRenderContext;

#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"

namespace jades::ui {

void installSettingsScreen();
void uninstallSettingsScreen();

[[nodiscard]] bool isSettingsOpen();

/// Opens the modal settings panel from a client command. Returns false when
/// no ClientInstance is available.
bool openSettingsFromCommand();

/// Renders the modal settings panel. Returns without drawing when closed.
void renderSettings(MinecraftUIRenderContext& context, ClientInstance& client);

/// Returns true when the event was consumed by the settings screen.
bool handleSettingsKeyInput(ll::event::input::KeyInputEvent& event);

/// Handles hover/click/wheel while open. Mouse release events are deliberately
/// NOT cancelled (see the implementation comment).
void handleSettingsMouseInput(ll::event::input::MouseInputEvent& event);

} // namespace jades::ui
