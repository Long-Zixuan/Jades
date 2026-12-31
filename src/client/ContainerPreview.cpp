#include "client/ContainerPreview.h"

#include "client/ServerFeatureState.h"
#include "config/Settings.h"
#include "game/ItemStackUtil.h"
#include "game/TargetInfo.h"
#include "net/ContainerProtocol.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/network/NetEventCallback.h"
#include "mc/network/NetworkIdentifier.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/Block.h"
#include "mc/world/level/block/BlockType.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace jades::client {

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kRefreshInterval = std::chrono::milliseconds(250);
constexpr auto kSnapshotTtl     = std::chrono::milliseconds(1400);
constexpr auto kInvalidBackoff  = std::chrono::milliseconds(600);
constexpr auto kNoPluginBackoff = std::chrono::seconds(5);
constexpr int  kMaxAttempts     = 8;

struct Key {
    std::int32_t dimension = 0;
    int          x         = 0;
    int          y         = 0;
    int          z         = 0;

    bool operator==(Key const&) const noexcept = default;
};

struct Snapshot {
    Key                        key{};
    std::string                title;
    std::vector<ContainerEntry> entries;
    bool                       truncated = false;
    Clock::time_point           received{};
};

struct Pending {
    Key               key{};
    std::uint64_t     requestId = 0;
    Clock::time_point sentAt{};
    int               attempts = 0;
};

std::atomic<bool> gActive{false};
std::mutex        gMutex;
std::optional<Snapshot> gSnapshot;
std::optional<Pending>  gPending;
Clock::time_point       gBackoffUntil{};
std::uint64_t           gNextRequestId = 1;
ll::event::ListenerPtr  gExitListener;

Key makeKey(int dimension, BlockPos const& pos) {
    return Key{dimension, pos.x, pos.y, pos.z};
}

/// A server-to-client runtime packet is normally delivered through the client's
/// callback object. The embedded server in a local world shares the process, so
/// explicitly reject its server callback when the same packet type is observed.
bool fromServer(NetEventCallback& callback) {
    auto handler = ll::service::getServerNetworkHandler();
    return !handler || static_cast<NetEventCallback*>(handler.as_ptr()) != &callback;
}

void resetLocked() {
    gSnapshot.reset();
    gPending.reset();
    gBackoffUntil = {};
}

class ContainerResponseHandler final
    : public ll::network::PacketHandlerBase<ContainerResponseHandler, net::ContainerResponsePacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::ContainerResponsePacket const& packet
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !fromServer(callback) || !packet.valid()) {
            return;
        }

        auto now = Clock::now();
        std::lock_guard lock(gMutex);
        if (!gPending) {
            return;
        }
        auto const& pending = *gPending;
        if (packet.requestId != pending.requestId || packet.dimension != pending.key.dimension
            || packet.pos.x != pending.key.x || packet.pos.y != pending.key.y || packet.pos.z != pending.key.z) {
            return;
        }

        // A reply proves the server bridge is installed and responsive.
        gPending->attempts = 0;
        if (!packet.available) {
            if (gSnapshot && gSnapshot->key == pending.key) {
                gSnapshot.reset();
            }
            gBackoffUntil = now + kInvalidBackoff;
            return;
        }

        Snapshot snapshot{};
        snapshot.key       = pending.key;
        snapshot.title     = packet.title;
        snapshot.truncated = packet.truncated;
        snapshot.received  = now;
        snapshot.entries.reserve(packet.items.size());
        for (auto const& item : packet.items) {
            ItemStack stack{};
            stack.reinit(item.typeName, static_cast<int>(item.count), item.aux);
            if (stack.isNull() || !stack.mItem) {
                // The client may not have the item's owning mod installed.
                continue;
            }
            clearPickupAnimation(stack);
            // Keep the authoritative stack count even for non-stackable items.
            stack.mCount = static_cast<uchar>(item.count);
            ContainerEntry entry{};
            entry.stack     = stack;
            entry.damage    = item.damage;
            entry.maxDamage = item.maxDamage;
            snapshot.entries.push_back(std::move(entry));
        }
        gSnapshot = std::move(snapshot);
    }
};

} // namespace

void resetContainerPreview() {
    std::lock_guard lock(gMutex);
    resetLocked();
}

void enableContainerPreview() {
    // Explicitly odr-use the self-registration anchors. This keeps packet and
    // handler registration alive even if the linker changes how it folds the
    // otherwise unreferenced CRTP statics.
    [[maybe_unused]] bool const responsePacketRegistered = net::ContainerResponsePacket::sRegistered;
    [[maybe_unused]] static ContainerResponseHandler const responseHandlerRegistrationProbe{};
    resetContainerPreview();
    gActive.store(true, std::memory_order_release);
    if (!gExitListener) {
        gExitListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientExitLevelEvent>(
            [](ll::event::ClientExitLevelEvent&) { resetContainerPreview(); }
        );
    }
}

void disableContainerPreview() {
    gActive.store(false, std::memory_order_release);
    resetContainerPreview();
    if (gExitListener) {
        ll::event::EventBus::getInstance().removeListener<ll::event::ClientExitLevelEvent>(gExitListener);
        gExitListener.reset();
    }
}

void fillContainerPreview(TargetInfo& info, BlockSource& clientRegion, int dimension, BlockPos const& pos) {
    if (!gActive.load(std::memory_order_acquire)) {
        return;
    }
    if (!config::settingsConst().showContainer) {
        return;
    }
    if (!serverFeatureEnabled(net::ServerFeature::ContainerPreview)) {
        return;
    }

    bool isContainer = false;
    try {
        // Pure client-side block metadata decides whether it is worth asking.
        // No client Container object or inventory is touched here.
        isContainer = clientRegion.getBlock(pos).getBlockType().isContainerBlock();
    } catch (...) {
        isContainer = false;
    }

    auto const key = makeKey(dimension, pos);
    auto now = Clock::now();
    std::optional<net::ContainerRequestPacket> outgoing;
    {
        std::lock_guard lock(gMutex);
        if (!isContainer) {
            if (gPending && gPending->key == key) {
                gPending.reset();
            }
            return;
        }

        if (gSnapshot && gSnapshot->key == key && now - gSnapshot->received <= kSnapshotTtl) {
            auto const& snapshot = *gSnapshot;
            info.hasContainer     = true;
            info.containerEntries = snapshot.entries;
            info.containerTruncated = snapshot.truncated;
            if (!snapshot.title.empty()) {
                info.name = snapshot.title;
            }
        }

        if (now < gBackoffUntil) {
            return;
        }

        if (!gPending || !(gPending->key == key)) {
            gPending = Pending{key, 0, {}, 0};
        }
        auto& pending = *gPending;
        if (pending.requestId != 0 && now - pending.sentAt < kRefreshInterval) {
            return;
        }
        if (pending.attempts >= kMaxAttempts) {
            // The server answered nothing at all (most likely no server-side
            // jades). Stop the HUD requests for a while instead of flooding.
            gPending.reset();
            gBackoffUntil = now + kNoPluginBackoff;
            return;
        }

        pending.requestId = gNextRequestId++;
        if (pending.requestId == 0) pending.requestId = gNextRequestId++;
        pending.sentAt = now;
        ++pending.attempts;

        outgoing.emplace();
        outgoing->requestId = pending.requestId;
        outgoing->dimension = key.dimension;
        outgoing->pos       = BlockPos{key.x, key.y, key.z};
    }

    if (outgoing) {
        try {
            outgoing->sendToServer();
        } catch (...) {
            std::lock_guard lock(gMutex);
            if (gPending && gPending->key == key) {
                gPending.reset();
            }
        }
    }
}

} // namespace jades::client
