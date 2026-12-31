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

/// True while this server is an actual multiplayer session. Singleplayer
/// integrated worlds leave the server feature switches inactive.
bool serverMultiplayerActive();

/// Recomputes whether the current session is multiplayer. A transition sends
/// only a silent state update to existing players (no chat notices); initial
/// snapshots with disabled-feature notices are sent when a player joins.
bool refreshServerMultiplayerState();

/// Newly joined players are queued until the next server tick. If the world
/// is still singleplayer, the host stays queued until it becomes multiplayer.
void queueServerFeatureInitial(Player& player);
void forgetPendingServerFeatureInitial(Player& player);
void flushPendingServerFeatureInitials();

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
