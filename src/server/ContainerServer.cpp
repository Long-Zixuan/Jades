#include "server/ContainerServer.h"

#include "server/ServerSettings.h"
#include "net/ContainerProtocol.h"
#include "net/BreedingProtocol.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/event/server/ServerStoppingEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/entity/components_json_legacy/BreedableComponent.h"
#include "mc/entity/components_json_legacy/TransformationComponent.h"
#include "mc/network/NetEventCallback.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorFlags.h"
#include "mc/world/actor/monster/ZombieVillager.h"
#include "mc/network/NetworkIdentifier.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/world/Container.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/phys/HitResult.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace jades::server {

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kMinRequestInterval = std::chrono::milliseconds(100);
constexpr float kMaxPreviewReach   = 8.0f;

std::atomic<bool> gActive{false};
std::mutex        gRateMutex;
std::unordered_map<std::int64_t, Clock::time_point> gLastRequest;
std::vector<ll::event::ListenerPtr>                 gListeners;

std::int64_t playerKey(Player const& player) {
    return static_cast<std::int64_t>(player.getOrCreateUniqueID().rawID);
}

bool allowRequest(Player const& player) {
    auto const now = Clock::now();
    auto const key = playerKey(player);
    std::lock_guard lock(gRateMutex);
    auto [it, inserted] = gLastRequest.emplace(key, now);
    if (!inserted) {
        if (now - it->second < kMinRequestInterval) {
            return false;
        }
        it->second = now;
    }
    return true;
}

void erasePlayer(Player const& player) {
    std::lock_guard lock(gRateMutex);
    gLastRequest.erase(playerKey(player));
}

void clearRateLimits() {
    std::lock_guard lock(gRateMutex);
    gLastRequest.clear();
}

std::string cleanTitle(std::string text) {
    std::string out;
    out.reserve(std::min(text.size(), net::kMaxTitleBytes));
    for (std::size_t i = 0; i < text.size();) {
        unsigned char const c = static_cast<unsigned char>(text[i]);
        // Strip Bedrock formatting code (UTF-8 U+00A7 + selector).
        if (c == 0xC2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA7) {
            i += 3;
            continue;
        }
        if (c == '\n' || c == '\r' || c == '\t') {
            out.push_back(' ');
            ++i;
            continue;
        }
        if (c < 0x20 || c == 0x7F) {
            ++i;
            continue;
        }
        out.push_back(static_cast<char>(c));
        ++i;
    }

    auto const first = out.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }
    auto const last = out.find_last_not_of(' ');
    out = out.substr(first, last - first + 1);

    if (out.size() > net::kMaxTitleBytes) {
        std::size_t cut = net::kMaxTitleBytes;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0u) == 0x80u) {
            --cut;
        }
        out.resize(cut);
    }
    return out;
}

/// True only when this packet reached this process's authoritative server and
/// identifies one of its connected players.
Player* senderOf(NetworkIdentifier const& source, NetEventCallback& callback, SubClientId subId) {
    auto handler = ll::service::getServerNetworkHandler();
    if (!handler || static_cast<NetEventCallback*>(handler.as_ptr()) != &callback) {
        return nullptr;
    }
    return handler->$_getServerPlayer(source, subId);
}

bool isAimedAt(Player const& player, BlockPos const& requested) {
    HitResult const hit = player.traceRay(kMaxPreviewReach, false, true);
    return hit.mType == HitResultType::Tile && hit.mBlock.x == requested.x && hit.mBlock.y == requested.y
        && hit.mBlock.z == requested.z;
}

void fillResponse(net::ContainerResponsePacket& reply, Player& player, BlockPos const& pos) {
    auto& region = player.getDimension().getBlockSourceFromMainChunkSource();

    try {
        auto container = region.tryGetContainer(pos);
        if (!container) {
            return;
        }
        int const capacity = container->getContainerSize();
        if (capacity <= 0) {
            return;
        }

        reply.available = true;
        if (container->hasCustomName()) {
            reply.title = cleanTitle(container->mName.mUnredactedString);
        }

        for (int slot = 0; slot < capacity; ++slot) {
            ItemStack const& source = container->getItem(slot);
            if (source.isNull() || !source.mItem) {
                continue;
            }
            if (reply.items.size() >= net::kMaxPreviewItems) {
                reply.truncated = true;
                break;
            }

            std::string typeName = source.getTypeName();
            if (typeName.empty() || typeName.size() > net::kMaxItemIdBytes) {
                continue;
            }

            net::ContainerItem item{};
            item.typeName = std::move(typeName);
            item.aux      = static_cast<std::int16_t>(source.getAuxValue());
            item.count    = source.mCount;
            int const damage    = std::max(0, static_cast<int>(source.getDamageValue()));
            int const maxDamage = std::max(0, static_cast<int>(source.mItem->getMaxDamage()));
            item.damage    = static_cast<std::int16_t>(std::min(damage, static_cast<int>(std::numeric_limits<std::int16_t>::max())));
            item.maxDamage = static_cast<std::int16_t>(std::min(maxDamage, static_cast<int>(std::numeric_limits<std::int16_t>::max())));
            reply.items.push_back(std::move(item));
        }
    } catch (...) {
        // A broken third-party container must never take down the server's
        // packet path. The client simply gets an unavailable preview.
        reply.available = false;
        reply.truncated = false;
        reply.title.clear();
        reply.items.clear();
    }
}

Actor* findTimerActor(Level& level, int dimension, float x, float y, float z) {
    Actor* best = nullptr;
    float  bestDistanceSq = 1.5f * 1.5f;
    for (Actor* actor : level.getRuntimeActorList()) {
        if (actor == nullptr || actor->isPlayer() || !actor->isAlive()) continue;
        if (static_cast<int>(actor->getDimensionId()) != dimension) continue;
        auto const& p       = actor->getPosition();
        float const dx      = p.x - x;
        float const dy      = p.y - y;
        float const dz      = p.z - z;
        float const distanceSq = dx * dx + dy * dy + dz * dz;
        if (distanceSq > bestDistanceSq) continue;
        best           = actor;
        bestDistanceSq = distanceSq;
    }
    return best;
}

void fillTimerResponse(net::BreedingResponsePacket& reply, Actor& actor, net::TimerKind kind) {
    if (kind == net::TimerKind::BreedCooldown) {
        if (!actor.isBaby()) {
            try {
                if (auto breedable = actor.getEntityContext().tryGetComponent<BreedableComponent>()) {
                    reply.available     = true;
                    reply.breedable      = true;
                    reply.cooldownTicks = std::max(0, static_cast<int>(breedable->mBreedCooldown));
                }
            } catch (...) {
            }
        }
        return;
    }

    if (kind != net::TimerKind::VillagerCure) return;
    auto const typeName = actor.getTypeName();
    if (typeName != "minecraft:zombie_villager" && typeName != "minecraft:zombie_villager_v2") return;

    int ticks = 0;
    try {
        if (auto transformation = actor.getEntityContext().tryGetComponent<TransformationComponent>()) {
            ticks = transformation->mDelayTicks;
        }
    } catch (...) {
    }
    if (ticks <= 0) {
        try {
            ticks = static_cast<ZombieVillager const&>(actor).villagerConversionTime;
        } catch (...) {
        }
    }
    bool convertingFlag = false;
    try {
        convertingFlag = actor.getStatusFlag(ActorFlags::Converting);
    } catch (...) {
    }
    if (ticks > 0 || convertingFlag) {
        reply.available       = true;
        reply.converting      = true;
        reply.conversionTicks = std::max(0, ticks);
    }
}

class BreedingRequestHandler final
    : public ll::network::PacketHandlerBase<BreedingRequestHandler, net::BreedingRequestPacket> {
public:
    void handlePacket(
        NetworkIdentifier const& source,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::BreedingRequestPacket const& request
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !request.valid()) return;

        Player* player = senderOf(source, callback, request.mSenderSubId);
        if (player == nullptr || !player->isAlive()) return;
        auto const requestedFeature = request.kind == static_cast<std::uint8_t>(net::TimerKind::BreedCooldown)
            ? net::ServerFeature::BreedingCooldown
            : net::ServerFeature::VillagerCure;
        if (serverMultiplayerActive() && !serverFeatureEnabled(requestedFeature)) return;
        if (!allowRequest(*player)) return;

        net::BreedingResponsePacket reply{};
        reply.requestId = request.requestId;
        reply.dimension = request.dimension;
        reply.x         = request.x;
        reply.y         = request.y;
        reply.z         = request.z;
        reply.kind      = request.kind;

        if (request.dimension == static_cast<int>(player->getDimensionId())) {
            if (auto level = ll::service::getLevel()) {
                if (Actor* actor = findTimerActor(*level, request.dimension, request.x, request.y, request.z)) {
                    fillTimerResponse(reply, *actor, static_cast<net::TimerKind>(request.kind));
                }
            }
        }

        try {
            reply.sendTo(*player);
        } catch (...) {
        }
    }
};

class ContainerRequestHandler final
    : public ll::network::PacketHandlerBase<ContainerRequestHandler, net::ContainerRequestPacket> {
public:
    void handlePacket(
        NetworkIdentifier const& source,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::ContainerRequestPacket const& request
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !request.valid()) {
            return;
        }

        Player* player = senderOf(source, callback, request.mSenderSubId);
        if (player == nullptr || !player->isAlive()) {
            return;
        }
        if (serverMultiplayerActive() && !serverFeatureEnabled(net::ServerFeature::ContainerPreview)) {
            return;
        }
        if (!allowRequest(*player)) {
            return;
        }

        net::ContainerResponsePacket reply{};
        reply.requestId = request.requestId;
        reply.dimension = request.dimension;
        reply.pos       = request.pos;

        if (request.dimension == static_cast<int>(player->getDimensionId()) && isAimedAt(*player, request.pos)) {
            fillResponse(reply, *player, request.pos);
        }

        try {
            reply.sendTo(*player);
        } catch (...) {
            // A disconnected/vanilla client is not an error for the server.
        }
    }
};

class ServerFeatureChangeRequestHandler final
    : public ll::network::PacketHandlerBase<ServerFeatureChangeRequestHandler, net::ServerFeatureChangeRequestPacket> {
public:
    void handlePacket(
        NetworkIdentifier const& source,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::ServerFeatureChangeRequestPacket const& request
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !request.valid()) return;

        Player* player = senderOf(source, callback, request.mSenderSubId);
        if (player == nullptr || !player->isAlive()) return;
        if (!serverMultiplayerActive()) return;
        if (!playerCanManageSettings(*player)) return;

        setServerFeature(static_cast<net::ServerFeature>(request.feature), request.enabled);
    }
};

}
void enableContainerServer() {
    [[maybe_unused]] bool const requestPacketRegistered = net::ContainerRequestPacket::sRegistered;
    [[maybe_unused]] bool const breedingRequestPacketRegistered = net::BreedingRequestPacket::sRegistered;
    [[maybe_unused]] bool const breedingResponsePacketRegistered = net::BreedingResponsePacket::sRegistered;
    [[maybe_unused]] bool const featureStatePacketRegistered = net::ServerFeatureStatePacket::sRegistered;
    [[maybe_unused]] bool const featureChangeRequestPacketRegistered = net::ServerFeatureChangeRequestPacket::sRegistered;
    [[maybe_unused]] static ContainerRequestHandler const requestHandlerRegistrationProbe{};
    [[maybe_unused]] static BreedingRequestHandler const breedingHandlerRegistrationProbe{};
    [[maybe_unused]] static ServerFeatureChangeRequestHandler const featureChangeHandlerRegistrationProbe{};
    clearRateLimits();
    gActive.store(true, std::memory_order_release);
    if (!gListeners.empty()) {
        return;
    }

    auto& bus = ll::event::EventBus::getInstance();
    gListeners.push_back(bus.emplaceListener<ll::event::PlayerDisconnectEvent>(
        [](ll::event::PlayerDisconnectEvent& event) {
            erasePlayer(event.self());
            forgetPendingServerFeatureInitial(event.self());
        }
    ));
    gListeners.push_back(bus.emplaceListener<ll::event::ServerStoppingEvent>(
        [](ll::event::ServerStoppingEvent&) { clearRateLimits(); }
    ));
    gListeners.push_back(bus.emplaceListener<ll::event::PlayerJoinEvent>(
        [](ll::event::PlayerJoinEvent& event) {
            refreshServerMultiplayerState();
            queueServerFeatureInitial(event.self());
        }
    ));
    gListeners.push_back(bus.emplaceListener<ll::event::world::ServerLevelTickEvent>(
        [](ll::event::world::ServerLevelTickEvent&) {
            static auto lastCheck = Clock::now();
            auto const now = Clock::now();
            if (now - lastCheck < std::chrono::milliseconds(500)) return;
            lastCheck = now;
            refreshServerMultiplayerState();
            flushPendingServerFeatureInitials();
        }
    ));
}

void disableContainerServer() {
    gActive.store(false, std::memory_order_release);
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& listener : gListeners) {
        bus.removeListener(listener);
    }
    gListeners.clear();
    clearRateLimits();
}

} // namespace jades::server
