#include "client/BreedingPreview.h"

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
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

namespace jades::client {

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kRefreshInterval = std::chrono::milliseconds(250);
constexpr auto kSnapshotTtl     = std::chrono::milliseconds(1200);
constexpr auto kInvalidBackoff  = std::chrono::seconds(5);
constexpr int  kMaxAttempts     = 8;
constexpr float kPositionTolSq  = 0.75f * 0.75f;

struct Key {
    std::int32_t dimension = 0;
    float        x         = 0.0f;
    float        y         = 0.0f;
    float        z         = 0.0f;
};

struct Snapshot {
    Key              key{};
    bool             breedable     = false;
    int              cooldownTicks = 0;
    bool             converting    = false;
    int              conversionTicks = 0;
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
std::optional<Snapshot> gSnapshot;
std::optional<Pending> gPending;
std::optional<Backoff> gBackoff;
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

void appendLine(TargetInfo& info, int ticks) {
    if (ticks > 0) {
        info.extraLines.push_back(InfoLine{i18n::format("hud.breedCooldown", {formatCooldown(ticks)})});
    } else {
        info.extraLines.push_back(InfoLine{i18n::tr("hud.breedReady")});
    }
}

void appendConversionLine(TargetInfo& info, int ticks) {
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

        auto now = Clock::now();
        std::lock_guard lock(gMutex);
        if (!gPending || packet.requestId != gPending->requestId) {
            return;
        }
        gPending->attempts = 0;
        if (!packet.available) {
            if (gSnapshot && near(gSnapshot->key, gPending->key)) {
                gSnapshot.reset();
            }
            gBackoff = Backoff{gPending->key, now + kInvalidBackoff};
            return;
        }
        gSnapshot = Snapshot{
            gPending->key,
            packet.breedable,
            packet.cooldownTicks,
            packet.converting,
            packet.conversionTicks,
            now,
        };
        gBackoff.reset();
    }
};

} // namespace

void resetBreedingPreview() {
    std::lock_guard lock(gMutex);
    gSnapshot.reset();
    gPending.reset();
    gBackoff.reset();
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
    if (!cfg.showBreedCooldown && !cfg.showZombieVillagerCure) return;
    if (actor.isPlayer()) return;

    // A server build, or a client reading a local host's server half, may have
    // the real component. On a normal client it is absent and the bridge below
    // asks the server for the same values.
    if (cfg.showBreedCooldown && !actor.isBaby()) {
        try {
            if (auto breedable = actor.getEntityContext().tryGetComponent<BreedableComponent>()) {
                appendLine(info, breedable->mBreedCooldown);
                return;
            }
        } catch (...) {
        }
    }

    if (!gActive.load(std::memory_order_acquire)) return;

    auto const key = makeKey(actor);
    auto const now = Clock::now();
    bool have = false;
    bool breedable = false;
    int  cooldownTicks = 0;
    bool converting = false;
    int  conversionTicks = 0;
    std::optional<net::BreedingRequestPacket> outgoing;

    {
        std::lock_guard lock(gMutex);
        if (gSnapshot && near(gSnapshot->key, key) && now - gSnapshot->received <= kSnapshotTtl) {
            have            = true;
            breedable       = gSnapshot->breedable;
            cooldownTicks   = gSnapshot->cooldownTicks;
            converting      = gSnapshot->converting;
            conversionTicks = gSnapshot->conversionTicks;
        }
        if (!have) {
            if (gBackoff && near(gBackoff->key, key) && now < gBackoff->until) {
                return;
            }

            if (!gPending || !near(gPending->key, key)) {
                gPending = Pending{key, 0, {}, 0};
            }
            auto& pending = *gPending;
            if (pending.requestId != 0 && now - pending.sentAt < kRefreshInterval) {
                return;
            }
            if (pending.attempts >= kMaxAttempts) {
                gPending.reset();
                gBackoff = Backoff{key, now + kInvalidBackoff};
                return;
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
        }
    }

    if (have) {
        if (cfg.showBreedCooldown && breedable) appendLine(info, cooldownTicks);
        if (cfg.showZombieVillagerCure && converting) appendConversionLine(info, conversionTicks);
    } else if (outgoing) {
        try {
            outgoing->sendToServer();
        } catch (...) {
            std::lock_guard lock(gMutex);
            if (gPending && gPending->requestId == outgoing->requestId) {
                gPending.reset();
            }
        }
    }
}

} // namespace jades::client
