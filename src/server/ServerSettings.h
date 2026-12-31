#pragma once

#include "net/ServerFeatureProtocol.h"

#include <cstdint>

class Player;

namespace jades::server {

struct ServerSettings {
    bool containerPreview = true;
    bool breedingCooldown = true;
    bool villagerCure     = true;
};

ServerSettings const& serverSettings();
void loadServerSettings();
bool saveServerSettings();

bool serverFeatureEnabled(net::ServerFeature feature);
std::uint8_t currentServerFeatureMask();
bool playerCanManageSettings(Player const& player);

/// Returns true when the value actually changed. A change is persisted and
/// broadcast to all clients (the changers included).
bool setServerFeature(net::ServerFeature feature, bool enabled);

/// Sends the initial full snapshot to one joining player. Disabled features are
/// announced by the receiving client, enabled features are not announced.
void sendServerFeatureState(Player& player);

/// Broadcasts changed feature bits; clients announce both newly disabled and
/// newly enabled features.
void broadcastServerFeatureState(std::uint8_t changedMask);

} // namespace jades::server
