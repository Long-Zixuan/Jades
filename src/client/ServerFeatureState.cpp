#include "client/ServerFeatureState.h"

#include "i18n/Language.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/client/ClientExitLevelEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/network/NetEventCallback.h"
#include "mc/network/NetworkIdentifier.h"
#include "mc/network/ServerNetworkHandler.h"

#include <atomic>
#include <mutex>
#include <utility>

namespace jades::client {

namespace {

struct Notice {
    net::ServerFeature feature;
    bool               enabled;
};

std::atomic<bool>          gActive{false};
std::atomic<bool>          gCanManage{false};
std::atomic<bool>          gMultiplayerActive{false};
std::atomic<std::uint8_t>  gFeatureMask{net::kServerFeatureMask};
std::mutex                 gNoticeMutex;
std::vector<Notice>        gNotices;
ll::event::ListenerPtr     gExitListener;

bool fromServer(NetEventCallback& callback) {
    auto handler = ll::service::getServerNetworkHandler();
    return !handler || static_cast<NetEventCallback*>(handler.as_ptr()) != &callback;
}

class ServerFeatureStateHandler final
    : public ll::network::PacketHandlerBase<ServerFeatureStateHandler, net::ServerFeatureStatePacket> {
public:
    void handlePacket(
        NetworkIdentifier const&,
        NetEventCallback& callback,
        ll::network::PacketSide,
        net::ServerFeatureStatePacket const& packet
    ) const {
        if (!gActive.load(std::memory_order_acquire) || !fromServer(callback) || !packet.valid()) {
            return;
        }
        gFeatureMask.store(packet.mask, std::memory_order_release);
        gCanManage.store(packet.canManage, std::memory_order_release);
        gMultiplayerActive.store(packet.active, std::memory_order_release);

        std::lock_guard lock(gNoticeMutex);
        if (!packet.active) {
            gNotices.clear();
            return;
        }
        if (packet.initial) {
            for (unsigned i = 0; i < net::kServerFeatureCount; ++i) {
                auto const feature = static_cast<net::ServerFeature>(i);
                if ((packet.mask & net::serverFeatureBit(feature)) == 0) {
                    gNotices.push_back(Notice{feature, false});
                }
            }
            return;
        }
        for (unsigned i = 0; i < net::kServerFeatureCount; ++i) {
            auto const feature = static_cast<net::ServerFeature>(i);
            auto const bit     = net::serverFeatureBit(feature);
            if ((packet.changedMask & bit) != 0) {
                gNotices.push_back(Notice{feature, (packet.mask & bit) != 0});
            }
        }
    }
};

std::string featureName(net::ServerFeature feature) {
    switch (feature) {
    case net::ServerFeature::ContainerPreview: return i18n::tr("server.feature.containerPreview");
    case net::ServerFeature::BreedingCooldown: return i18n::tr("server.feature.breedingCooldown");
    case net::ServerFeature::VillagerCure: return i18n::tr("server.feature.villagerCure");
    }
    return {};
}

} // namespace

bool serverFeatureEnabled(net::ServerFeature feature) {
    return (gFeatureMask.load(std::memory_order_acquire) & net::serverFeatureBit(feature)) != 0;
}

bool multiplayerServerFeaturesActive() { return gMultiplayerActive.load(std::memory_order_acquire); }

bool serverFeatureAllowed(net::ServerFeature feature) {
    return !multiplayerServerFeaturesActive() || serverFeatureEnabled(feature);
}

bool canManageServerFeatures() { return gCanManage.load(std::memory_order_acquire); }

void resetServerFeatureState() {
    gCanManage.store(false, std::memory_order_release);
    gMultiplayerActive.store(false, std::memory_order_release);
    gFeatureMask.store(net::kServerFeatureMask, std::memory_order_release);
    std::lock_guard lock(gNoticeMutex);
    gNotices.clear();
}

void enableServerFeatureState() {
    [[maybe_unused]] static ServerFeatureStateHandler const handlerRegistrationProbe{};
    resetServerFeatureState();
    gActive.store(true, std::memory_order_release);
    if (!gExitListener) {
        gExitListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::ClientExitLevelEvent>(
            [](ll::event::ClientExitLevelEvent&) { resetServerFeatureState(); }
        );
    }
}

void disableServerFeatureState() {
    gActive.store(false, std::memory_order_release);
    resetServerFeatureState();
    if (gExitListener) {
        ll::event::EventBus::getInstance().removeListener<ll::event::ClientExitLevelEvent>(gExitListener);
        gExitListener.reset();
    }
}

std::vector<std::string> takeServerFeatureNotifications() {
    std::vector<Notice> notices;
    {
        std::lock_guard lock(gNoticeMutex);
        notices.swap(gNotices);
    }
    std::vector<std::string> messages;
    messages.reserve(notices.size());
    for (auto const& notice : notices) {
        auto const name = featureName(notice.feature);
        if (name.empty()) continue;
        messages.push_back(i18n::format(
            notice.enabled ? "server.featureEnabledByHost" : "server.featureDisabledByHost",
            {name}
        ));
    }
    return messages;
}

} // namespace jades::client
