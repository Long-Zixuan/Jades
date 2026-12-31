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

/// Formats and consumes queued host-toggle notices for the local player's chat.
std::vector<std::string> takeServerFeatureNotifications();

void resetServerFeatureState();

} // namespace jades::client
