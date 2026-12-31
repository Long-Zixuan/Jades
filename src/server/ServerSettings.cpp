#include "server/ServerSettings.h"

#include "ll/api/mod/NativeMod.h"
#include "ll/api/service/Bedrock.h"

#include "mc/legacy/ActorUniqueID.h"
#include "mc/server/ServerInstance.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace jades::server {

namespace {

namespace fs = std::filesystem;

ServerSettings gServerSettings;
bool           gMultiplayerActive = false;
std::vector<ActorUniqueID> gPendingInitialPlayers;

fs::path serverSettingsFile() {
    auto mod = ll::mod::NativeMod::current();
    if (!mod) return fs::path("config") / "jades" / "server_settings.json";
    return fs::path(mod->getModDir()) / "config" / "jades" / "server_settings.json";
}

void readBool(nlohmann::json const& j, char const* key, bool& out) {
    auto const it = j.find(key);
    if (it == j.end()) return;
    try {
        if (it->is_boolean()) out = it->get<bool>();
    } catch (...) {
    }
}

std::uint8_t bitFor(net::ServerFeature feature) { return net::serverFeatureBit(feature); }

char const* serverFeatureName(net::ServerFeature feature) {
    switch (feature) {
    case net::ServerFeature::ContainerPreview: return "容器内容预览";
    case net::ServerFeature::BreedingCooldown: return "动物繁殖冷却时间显示";
    case net::ServerFeature::VillagerCure: return "僵尸村民恢复时间显示";
    }
    return "";
}

void announceFeature(Player& player, net::ServerFeature feature, bool enabled) {
    auto const name = serverFeatureName(feature);
    if (name[0] == '\0') return;
    try {
        std::string message = "§b[jades] §f";
        message += name;
        message += enabled ? "功能已经被管理员开启" : "功能已经被管理员关闭";
        player.sendMessage(message);
    } catch (...) {
    }
}

} // namespace

ServerSettings const& serverSettings() { return gServerSettings; }

bool serverMultiplayerActive() { return gMultiplayerActive; }

bool playerCanManageSettings(Player const& player) {
    return player.isOperator() || player.mIsHostingPlayer;
}

bool serverFeatureEnabled(net::ServerFeature feature) {
    switch (feature) {
    case net::ServerFeature::ContainerPreview: return gServerSettings.containerPreview;
    case net::ServerFeature::BreedingCooldown: return gServerSettings.breedingCooldown;
    case net::ServerFeature::VillagerCure: return gServerSettings.villagerCure;
    }
    return false;
}

std::uint8_t currentServerFeatureMask() {
    std::uint8_t mask = 0;
    if (gServerSettings.containerPreview) mask |= bitFor(net::ServerFeature::ContainerPreview);
    if (gServerSettings.breedingCooldown) mask |= bitFor(net::ServerFeature::BreedingCooldown);
    if (gServerSettings.villagerCure) mask |= bitFor(net::ServerFeature::VillagerCure);
    return mask;
}

void loadServerSettings() {
    gServerSettings = ServerSettings{};
    gMultiplayerActive = false;
    gPendingInitialPlayers.clear();
    auto const path = serverSettingsFile();
    std::ifstream in(path, std::ios::binary);
    if (in) {
        try {
            nlohmann::json j;
            in >> j;
            if (j.is_object()) {
                readBool(j, "containerPreview", gServerSettings.containerPreview);
                readBool(j, "breedingCooldown", gServerSettings.breedingCooldown);
                readBool(j, "villagerCure", gServerSettings.villagerCure);
            }
        } catch (...) {
            gServerSettings = ServerSettings{};
        }
    }
}

bool saveServerSettings() {
    auto const path = serverSettingsFile();
    nlohmann::json j;
    j["version"]          = 1;
    j["containerPreview"] = gServerSettings.containerPreview;
    j["breedingCooldown"] = gServerSettings.breedingCooldown;
    j["villagerCure"]     = gServerSettings.villagerCure;

    try {
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << j.dump(2) << '\n';
        return static_cast<bool>(out);
    } catch (...) {
        return false;
    }
}

bool setServerFeature(net::ServerFeature feature, bool enabled) {
    bool* field = nullptr;
    switch (feature) {
    case net::ServerFeature::ContainerPreview: field = &gServerSettings.containerPreview; break;
    case net::ServerFeature::BreedingCooldown: field = &gServerSettings.breedingCooldown; break;
    case net::ServerFeature::VillagerCure: field = &gServerSettings.villagerCure; break;
    default: return false;
    }
    if (*field == enabled) return false;
    *field = enabled;
    saveServerSettings();
    broadcastServerFeatureState(bitFor(feature));
    return true;
}

void sendServerFeatureState(Player& player) {
    net::ServerFeatureStatePacket packet;
    packet.mask        = currentServerFeatureMask();
    packet.changedMask = 0;
    packet.initial     = true;
    packet.canManage   = playerCanManageSettings(player);
    packet.active      = gMultiplayerActive;
    try {
        packet.sendTo(player);
    } catch (...) {
    }

    // Initial snapshots are accompanied by server-side vanilla chat so the
    // joining player sees disabled features even without the client mod.
    auto const mask = packet.mask;
    for (unsigned i = 0; i < net::kServerFeatureCount; ++i) {
        auto const feature = static_cast<net::ServerFeature>(i);
        if ((mask & net::serverFeatureBit(feature)) == 0) {
            announceFeature(player, feature, false);
        }
    }
}

namespace {

void sendSilentStateToAllPlayers() {
    if (auto level = ll::service::getLevel()) {
        net::ServerFeatureStatePacket packet;
        packet.mask        = currentServerFeatureMask();
        packet.changedMask = 0;
        packet.initial     = false;
        packet.active      = true;
        for (Actor* actor : level->getRuntimeActorList()) {
            if (actor == nullptr || !actor->isPlayer()) continue;
            auto* player = static_cast<Player*>(actor);
            packet.canManage = playerCanManageSettings(*player);
            try {
                packet.sendTo(*player);
            } catch (...) {
            }
        }
    }
}

void sendInactiveStateToAllPlayers() {
    if (auto level = ll::service::getLevel()) {
        net::ServerFeatureStatePacket packet;
        packet.mask        = currentServerFeatureMask();
        packet.changedMask = 0;
        packet.initial     = false;
        packet.canManage   = false;
        packet.active      = false;
        for (Actor* actor : level->getRuntimeActorList()) {
            if (actor == nullptr || !actor->isPlayer()) continue;
            try {
                packet.sendTo(*static_cast<Player*>(actor));
            } catch (...) {
            }
        }
    }
}

} // namespace

bool refreshServerMultiplayerState() {
    auto const level = ll::service::getLevel();
    bool const dedicated = [&]() {
        auto instance = ll::service::getServerInstance();
        return static_cast<bool>(instance) && instance->mIsDedicatedServer;
    }();
    bool active = dedicated;
    if (!active && level) {
        int players = 0;
        for (Actor* actor : level->getRuntimeActorList()) {
            if (actor != nullptr && actor->isPlayer()) ++players;
        }
        // LANBroadcast/MultiplayerGame in LevelData are persisted world
        // settings and are also 1 for ordinary singleplayer worlds. Only the
        // live connected player count tells us whether a multiplayer session
        // is actually running.
        active = players > 1;
    }
    if (active == gMultiplayerActive) return false;
    gMultiplayerActive = active;
    if (active) {
        sendSilentStateToAllPlayers();
        return true;
    }
    sendInactiveStateToAllPlayers();
    return false;
}

void queueServerFeatureInitial(Player& player) {
    auto const id = player.getOrCreateUniqueID();
    if (std::find(gPendingInitialPlayers.begin(), gPendingInitialPlayers.end(), id)
        == gPendingInitialPlayers.end()) {
        gPendingInitialPlayers.push_back(id);
    }
}

void forgetPendingServerFeatureInitial(Player& player) {
    auto const id = player.getOrCreateUniqueID();
    gPendingInitialPlayers.erase(
        std::remove(gPendingInitialPlayers.begin(), gPendingInitialPlayers.end(), id),
        gPendingInitialPlayers.end()
    );
}

void flushPendingServerFeatureInitials() {
    if (!gMultiplayerActive) return;
    auto level = ll::service::getLevel();
    if (!level) return;
    std::vector<ActorUniqueID> remaining;
    for (auto const id : gPendingInitialPlayers) {
        if (Player* player = level->getPlayer(id); player != nullptr) {
            sendServerFeatureState(*player);
        } else {
            // The join event can be delivered just before the player becomes
            // visible in the level list. Keep the id and try again next tick;
            // disconnect removes it explicitly.
            remaining.push_back(id);
        }
    }
    gPendingInitialPlayers.swap(remaining);
}

void broadcastServerFeatureState(std::uint8_t changedMask) {
    auto const changed = static_cast<std::uint8_t>(changedMask & net::kServerFeatureMask);
    if (changed == 0 || !gMultiplayerActive) return;

    net::ServerFeatureStatePacket packet;
    packet.mask        = currentServerFeatureMask();
    packet.changedMask = changed;
    packet.initial     = false;
    packet.active      = true;
    // A real switch change is a true all-server broadcast. canManage is not
    // overwritten by this packet on clients; it comes from each player's
    // initial/silent snapshot instead.
    try {
        packet.sendToClients();
    } catch (...) {
    }

    // The change notice is also a server-side vanilla chat broadcast, so it
    // reaches every connected player, not only those with the client mod.
    auto const newMask = packet.mask;
    if (auto level = ll::service::getLevel()) {
        for (Actor* actor : level->getRuntimeActorList()) {
            if (actor == nullptr || !actor->isPlayer()) continue;
            auto* player = static_cast<Player*>(actor);
            for (unsigned i = 0; i < net::kServerFeatureCount; ++i) {
                auto const feature = static_cast<net::ServerFeature>(i);
                auto const bit = net::serverFeatureBit(feature);
                if ((changed & bit) != 0) {
                    announceFeature(*player, feature, (newMask & bit) != 0);
                }
            }
        }
    }
}

} // namespace jades::server
