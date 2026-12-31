#include "server/ServerSettings.h"

#include "ll/api/mod/NativeMod.h"

#include "mc/world/actor/player/Player.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string>

namespace jades::server {

namespace {

namespace fs = std::filesystem;

ServerSettings gServerSettings;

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

} // namespace

ServerSettings const& serverSettings() { return gServerSettings; }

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
    try {
        packet.sendTo(player);
    } catch (...) {
    }
}

void broadcastServerFeatureState(std::uint8_t changedMask) {
    net::ServerFeatureStatePacket packet;
    packet.mask        = currentServerFeatureMask();
    packet.changedMask = static_cast<std::uint8_t>(changedMask & net::kServerFeatureMask);
    packet.initial     = false;
    try {
        if (packet.changedMask != 0) packet.sendToClients();
    } catch (...) {
    }
}

} // namespace jades::server
