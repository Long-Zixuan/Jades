#include "client/BreedingPreview.h"

#include "client/ServerFeatureState.h"
#include "config/Settings.h"
#include "i18n/Language.h"
#include "net/BreedingProtocol.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/entity/components_json_legacy/BreedableComponent.h"
#include "mc/network/NetEventCallback.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/world/actor/Actor.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>

namespace jades::client {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int  kTimerKinds        = 2;
constexpr int  kKindBreedCooldown = 0;
constexpr int  kKindVillagerCure  = 1;
constexpr auto kRefreshInterval   = std::chrono::milliseconds(250);
constexpr auto kSnapshotTtl       = std::chrono::milliseconds(1200);
constexpr auto kInvalidBackoff    = std::chrono::seconds(5);
constexpr int  kMaxAttempts       = 8;
constexpr float kPositionTolSq    = 0.75f * 0.75f;

struct Key {
    std::int32_t dimension = 0;
    float        x         = 0.0f;
    float        y         = 0.0f;
    float        z         = 0.0f;
};

struct Snapshot {
    Key               key{};
    int               ticks = 0;
    Clock::time_point received{};
};

struct Pending {
    Key               key{};
    std::uint64_t     requestId = 0;
    Clock::time_point sentAt{};
    int               attempts = 0;
};

struct Backoff {
    Key               key{};
    Clock::time_point until{};
};

std::atomic<bool>      gActive{false};
std::mutex             gMutex;
std::array<std::optional<Snapshot>, kTimerKinds> gSnapshots;
std::array<std::optional<Pending>, kTimerKinds>  gPending;
std::array<std::optional<Backoff>, kTimerKinds>  gBackoffs;
std::uint64_t          gNextRequestId = 1;
ll::event::ListenerPtr gExitListener;

Key makeKey(Actor const& actor) {
    auto const& pos = actor.getPosition();
    return Key{static_cast<std::int32_t>(actor.getDimensionId()), pos.x, pos.y, pos.z};
}

bool near(Key const& a, Key const& b) {
    if (a.dimension != b.dimension) return false;
    float const dx = a.x - b.x;
    float const dy = a.y - b.y;
    float const dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz <= kPositionTolSq;
}

/// A server-to-client runtime packet is normally delivered through the client's
/// callback object. The embedded server in a local world shares the process, so
/// explicitly reject its server callback when the same packet type is observed.
bool fromServer(NetEventCallback& callback) {
    auto handler = ll::service::getServerNetworkHandler();
    return !handler || static_cast<NetEventCallback*>(handler.as_ptr()) != &callback;
}

std::string formatCooldown(int ticks) {
    int seconds = (std::max(0, ticks) + 19) / 20;
    int const minutes = seconds / 60;
    seconds %= 60;
    char buffer[32]{};
    std::snprintf(buffer, sizeof(buffer), "%d:%02d", minutes, seconds);
    return buffer;
}

void appendBreedLine(TargetInfo& info, int ticks) {
    if (ticks > 0) {
        info.extraLines.push_back(InfoLine{i18n::format("hud.breedCooldown", {formatCooldown(ticks)})});
    } else {
        info.extraLines.push_back(InfoLine{i18n::tr("hud.breedReady")});
    }
}

void appendCureLine(TargetInfo& info, int ticks) {
    if (ticks > 0) {
        info.extraLines.push_back(InfoLine{i18n::format("hud.converting", {formatCooldown(ticks)})});
    } else {
        info.extraLines.push_back(InfoLine{i18n::tr("hud.convertingUnknown")});
    }
}

class BreedingResponseHandler final
    : public ll::network::PacketHandlerBase<BreedingResponseHandler, net::BreedingResponsePacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::BreedingResponsePacket const& packet
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !fromServer(callback) || !packet.valid()) {
            return;
        }
        int const kind = static_cast<int>(packet.kind);
        if (kind < 0 || kind >= kTimerKinds) return;

        auto now = Clock::now();
        std::lock_guard lock(gMutex);
        auto& pending = gPending[static_cast<std::size_t>(kind)];
        if (!pending || packet.requestId != pending->requestId) return;

        pending->attempts = 0;
        if (!packet.available) {
            if (gSnapshots[static_cast<std::size_t>(kind)]
                && near(gSnapshots[static_cast<std::size_t>(kind)]->key, pending->key)) {
                gSnapshots[static_cast<std::size_t>(kind)].reset();
            }
            gBackoffs[static_cast<std::size_t>(kind)] = Backoff{pending->key, now + kInvalidBackoff};
            return;
        }

        int const ticks = kind == kKindBreedCooldown ? packet.cooldownTicks : packet.conversionTicks;
        gSnapshots[static_cast<std::size_t>(kind)] =
            Snapshot{pending->key, std::max(0, ticks), now};
        gBackoffs[static_cast<std::size_t>(kind)].reset();
    }
};

} // namespace

void resetBreedingPreview() {
    std::lock_guard lock(gMutex);
    gSnapshots.fill(std::nullopt);
    gPending.fill(std::nullopt);
    gBackoffs.fill(std::nullopt);
}

void enableBreedingPreview() {
    [[maybe_unused]] bool const requestRegistered = net::BreedingRequestPacket::sRegistered;
    [[maybe_unused]] bool const responseRegistered = net::BreedingResponsePacket::sRegistered;
    [[maybe_unused]] static BreedingResponseHandler const responseHandlerRegistrationProbe{};
    resetBreedingPreview();
    gActive.store(true, std::memory_order_release);
    if (!gExitListener) {
        gExitListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientExitLevelEvent>(
            [](ll::event::ClientExitLevelEvent&) { resetBreedingPreview(); }
        );
    }
}

void disableBreedingPreview() {
    gActive.store(false, std::memory_order_release);
    resetBreedingPreview();
    if (gExitListener) {
        ll::event::EventBus::getInstance().removeListener<ll::event::ClientExitLevelEvent>(gExitListener);
        gExitListener.reset();
    }
}

void fillBreedingPreview(TargetInfo& info, Actor const& actor) {
    auto const& cfg = config::settingsConst();
    if (actor.isPlayer()) return;

    bool const zombieVillager =
        info.typeId == "minecraft:zombie_villager" || info.typeId == "minecraft:zombie_villager_v2";
    bool const wantBreed = cfg.showBreedCooldown && !actor.isBaby()
        && serverFeatureAllowed(net::ServerFeature::BreedingCooldown);
    bool const wantCure = cfg.showZombieVillagerCure && zombieVillager
        && serverFeatureAllowed(net::ServerFeature::VillagerCure);
    if (!wantBreed && !wantCure) return;

    bool breedHandled = false;
    // A server build, or a client reading a local host's server half, may have
    // the real component. On a normal client it is absent and the bridge below
    // asks the server for the same value.
    if (wantBreed) {
        try {
            if (auto breedable = actor.getEntityContext().tryGetComponent<BreedableComponent>()) {
                appendBreedLine(info, breedable->mBreedCooldown);
                breedHandled = true;
            }
        } catch (...) {
        }
    }

    if (!gActive.load(std::memory_order_acquire)) return;
    auto const key = makeKey(actor);

    for (int kind = 0; kind < kTimerKinds; ++kind) {
        if (kind == kKindBreedCooldown && (!wantBreed || breedHandled)) continue;
        if (kind == kKindVillagerCure && !wantCure) continue;

        auto const kindIndex = static_cast<std::size_t>(kind);
        auto const now = Clock::now();
        bool have = false;
        int ticks = 0;
        std::optional<net::BreedingRequestPacket> outgoing;

        {
            std::lock_guard lock(gMutex);
            auto& snapshot = gSnapshots[kindIndex];
            if (snapshot && near(snapshot->key, key) && now - snapshot->received <= kSnapshotTtl) {
                have  = true;
                ticks = snapshot->ticks;
            }
            if (!have) {
                auto& backoff = gBackoffs[kindIndex];
                if (backoff && near(backoff->key, key) && now < backoff->until) continue;

                auto& pendingOpt = gPending[kindIndex];
                if (!pendingOpt || !near(pendingOpt->key, key)) {
                    pendingOpt = Pending{key, 0, {}, 0};
                }
                auto& pending = *pendingOpt;
                if (pending.requestId != 0 && now - pending.sentAt < kRefreshInterval) continue;
                if (pending.attempts >= kMaxAttempts) {
                    pendingOpt.reset();
                    backoff = Backoff{key, now + kInvalidBackoff};
                    continue;
                }

                pending.key       = key;
                pending.requestId = gNextRequestId++;
                if (pending.requestId == 0) pending.requestId = gNextRequestId++;
                pending.sentAt = now;
                ++pending.attempts;

                outgoing.emplace();
                outgoing->requestId = pending.requestId;
                outgoing->dimension = key.dimension;
                outgoing->x         = key.x;
                outgoing->y         = key.y;
                outgoing->z         = key.z;
                outgoing->kind      = static_cast<std::uint8_t>(kind);
            }
        }

        if (have) {
            if (kind == kKindBreedCooldown) appendBreedLine(info, ticks);
            else appendCureLine(info, ticks);
        } else if (outgoing) {
            try {
                outgoing->sendToServer();
            } catch (...) {
                std::lock_guard lock(gMutex);
                auto& pendingOpt = gPending[kindIndex];
                if (pendingOpt && pendingOpt->requestId == outgoing->requestId) pendingOpt.reset();
            }
        }
    }
}

} // namespace jades::client
