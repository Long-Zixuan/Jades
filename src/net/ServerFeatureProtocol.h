#pragma once

#include <cstdint>

#include "ll/api/network/packet/Packet.h"

#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/deps/core/utility/ReadOnlyBinaryStream.h"

namespace jades::net {

enum class ServerFeature : std::uint8_t {
    ContainerPreview  = 0,
    BreedingCooldown  = 1,
    VillagerCure      = 2,
};

constexpr std::uint8_t kServerFeatureCount        = 3;
constexpr std::uint8_t kServerFeatureMask         = (1u << kServerFeatureCount) - 1u;
constexpr std::uint16_t kServerFeatureProtocolVer = 3;

constexpr std::uint8_t serverFeatureBit(ServerFeature feature) noexcept {
    return static_cast<std::uint8_t>(1u << static_cast<unsigned>(feature));
}

/// server -> client: the current three feature switches and which ones changed.
class ServerFeatureStatePacket final : public ll::network::PacketBase<ServerFeatureStatePacket> {
public:
    static constexpr std::uint32_t PacketVersion{kServerFeatureProtocolVer};

    std::uint16_t version     = kServerFeatureProtocolVer;
    std::uint8_t  mask        = kServerFeatureMask;
    std::uint8_t  changedMask = 0;
    bool          initial     = true;
    bool          canManage   = false;
    bool          active      = false;
    bool          malformed   = false;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeByte(mask, "mask", "");
        stream.writeByte(changedMask, "changedMask", "");
        stream.writeBool(initial, "initial", "");
        stream.writeBool(canManage, "canManage", "");
        stream.writeBool(active, "active", "");
    }

    [[nodiscard]] Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        auto versionR = stream.getUnsignedShort();
        if (!versionR) return nonstd::make_unexpected(versionR.error());
        version = versionR.value();

        auto maskR = stream.getByte();
        if (!maskR) return nonstd::make_unexpected(maskR.error());
        mask = maskR.value();

        auto changedR = stream.getByte();
        if (!changedR) return nonstd::make_unexpected(changedR.error());
        changedMask = changedR.value();

        auto initialR = stream.getBool();
        if (!initialR) return nonstd::make_unexpected(initialR.error());
        initial = initialR.value();

        auto canManageR = stream.getBool();
        if (!canManageR) return nonstd::make_unexpected(canManageR.error());
        canManage = canManageR.value();

        auto activeR = stream.getBool();
        if (!activeR) return nonstd::make_unexpected(activeR.error());
        active = activeR.value();

        if ((mask & static_cast<std::uint8_t>(~kServerFeatureMask)) != 0
            || (changedMask & static_cast<std::uint8_t>(~kServerFeatureMask)) != 0) {
            malformed = true;
        }
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kServerFeatureProtocolVer
            && (mask & static_cast<std::uint8_t>(~kServerFeatureMask)) == 0
            && (changedMask & static_cast<std::uint8_t>(~kServerFeatureMask)) == 0;
    }
};

/// client -> server: an administrator asks to change one feature switch.
class ServerFeatureChangeRequestPacket final
    : public ll::network::PacketBase<ServerFeatureChangeRequestPacket> {
public:
    static constexpr std::uint32_t PacketVersion{kServerFeatureProtocolVer};

    std::uint16_t version   = kServerFeatureProtocolVer;
    std::uint8_t  feature   = 0;
    bool          enabled   = false;
    bool          malformed = false;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeByte(feature, "feature", "");
        stream.writeBool(enabled, "enabled", "");
    }

    [[nodiscard]] Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        auto versionR = stream.getUnsignedShort();
        if (!versionR) return nonstd::make_unexpected(versionR.error());
        version = versionR.value();

        auto featureR = stream.getByte();
        if (!featureR) return nonstd::make_unexpected(featureR.error());
        feature = featureR.value();

        auto enabledR = stream.getBool();
        if (!enabledR) return nonstd::make_unexpected(enabledR.error());
        enabled = enabledR.value();

        if (feature >= kServerFeatureCount) malformed = true;
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kServerFeatureProtocolVer && feature < kServerFeatureCount;
    }
};

} // namespace jades::net
