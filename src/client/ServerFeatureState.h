#pragma once

#include "net/ServerFeatureProtocol.h"

#include <string>
#include <vector>

namespace jades::client {

void enableServerFeatureState();
void disableServerFeatureState();

/// The server-authoritative switches as currently mirrored on this client.
/// Before the first state packet, all features are allowed to request; the
/// server still rejects anything it has disabled.
bool serverFeatureEnabled(net::ServerFeature feature);

/// True while the server says this is a real multiplayer session. In
/// singleplayer the server-side switches neither gate requests nor show a UI.
bool multiplayerServerFeaturesActive();

/// Effective request permission: always true outside multiplayer; otherwise
/// follows the server-authoritative mask.
bool serverFeatureAllowed(net::ServerFeature feature);

/// True when the server last told this client that the local player may edit
/// the multiplayer (server-side) feature switches.
bool canManageServerFeatures();

/// Formats and consumes queued host-toggle notices for the local player's chat.
std::vector<std::string> takeServerFeatureNotifications();

void resetServerFeatureState();

} // namespace jades::client
