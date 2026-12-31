#pragma once

#include <cmath>
#include <cstdint>

#include "ll/api/network/packet/Packet.h"

#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/deps/core/utility/ReadOnlyBinaryStream.h"

namespace jades::net {

/// Wire protocol for the optional server-side entity timer lookup.
enum class TimerKind : std::uint8_t {
    BreedCooldown = 0,
    VillagerCure  = 1,
};

inline constexpr std::uint16_t kBreedingProtocolVersion = 3;

/// client -> server: ask for the breeding cooldown of the entity at this position.
class BreedingRequestPacket final : public ll::network::PacketBase<BreedingRequestPacket> {
public:
    static constexpr std::uint32_t PacketVersion{kBreedingProtocolVersion};

    std::uint16_t version   = kBreedingProtocolVersion;
    std::uint64_t requestId = 0;
    std::int32_t  dimension = 0;
    float         x         = 0.0f;
    float         y         = 0.0f;
    float         z         = 0.0f;
    std::uint8_t  kind      = 0;
    bool          malformed = false;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeUnsignedInt64(static_cast<::uint64>(requestId), "requestId", "");
        stream.writeSignedInt(static_cast<int>(dimension), "dimension", "");
        stream.writeFloat(x, "x", "");
        stream.writeFloat(y, "y", "");
        stream.writeFloat(z, "z", "");
        stream.writeByte(kind, "kind", "");
    }

    [[nodiscard]] Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        auto versionR = stream.getUnsignedShort();
        if (!versionR) return nonstd::make_unexpected(versionR.error());
        version = versionR.value();

        auto idR = stream.getUnsignedInt64();
        if (!idR) return nonstd::make_unexpected(idR.error());
        requestId = idR.value();

        auto dimR = stream.getSignedInt();
        if (!dimR) return nonstd::make_unexpected(dimR.error());
        dimension = dimR.value();

        auto xR = stream.getFloat();
        if (!xR) return nonstd::make_unexpected(xR.error());
        x = xR.value();
        auto yR = stream.getFloat();
        if (!yR) return nonstd::make_unexpected(yR.error());
        y = yR.value();
        auto zR = stream.getFloat();
        if (!zR) return nonstd::make_unexpected(zR.error());
        z = zR.value();
        auto kindR = stream.getByte();
        if (!kindR) return nonstd::make_unexpected(kindR.error());
        kind = kindR.value();
        if (kind > static_cast<std::uint8_t>(TimerKind::VillagerCure)) malformed = true;
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kBreedingProtocolVersion && requestId != 0
            && std::isfinite(x) && std::isfinite(y) && std::isfinite(z)
            && kind <= static_cast<std::uint8_t>(TimerKind::VillagerCure);
    }
};

/// server -> client: whether the entity is breedable and its remaining cooldown.
class BreedingResponsePacket final : public ll::network::PacketBase<BreedingResponsePacket> {
public:
    static constexpr std::uint32_t PacketVersion{kBreedingProtocolVersion};

    std::uint16_t version   = kBreedingProtocolVersion;
    std::uint64_t requestId = 0;
    std::int32_t  dimension = 0;
    float         x         = 0.0f;
    float         y         = 0.0f;
    float         z         = 0.0f;
    std::uint8_t  kind      = 0;
    bool          available = false;
    bool          breedable = false;
    std::int32_t  cooldownTicks = 0;
    bool          converting = false;
    std::int32_t  conversionTicks = 0;
    bool          malformed = false;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeUnsignedInt64(static_cast<::uint64>(requestId), "requestId", "");
        stream.writeSignedInt(static_cast<int>(dimension), "dimension", "");
        stream.writeFloat(x, "x", "");
        stream.writeFloat(y, "y", "");
        stream.writeFloat(z, "z", "");
        stream.writeByte(kind, "kind", "");
        stream.writeBool(available, "available", "");
        stream.writeBool(breedable, "breedable", "");
        stream.writeSignedInt(cooldownTicks, "cooldownTicks", "");
        stream.writeBool(converting, "converting", "");
        stream.writeSignedInt(conversionTicks, "conversionTicks", "");
    }

    [[nodiscard]] Bedrock::Result<void> read(ReadOnlyBinaryStream& stream) override {
        auto versionR = stream.getUnsignedShort();
        if (!versionR) return nonstd::make_unexpected(versionR.error());
        version = versionR.value();

        auto idR = stream.getUnsignedInt64();
        if (!idR) return nonstd::make_unexpected(idR.error());
        requestId = idR.value();

        auto dimR = stream.getSignedInt();
        if (!dimR) return nonstd::make_unexpected(dimR.error());
        dimension = dimR.value();

        auto xR = stream.getFloat();
        if (!xR) return nonstd::make_unexpected(xR.error());
        x = xR.value();
        auto yR = stream.getFloat();
        if (!yR) return nonstd::make_unexpected(yR.error());
        y = yR.value();
        auto zR = stream.getFloat();
        if (!zR) return nonstd::make_unexpected(zR.error());
        z = zR.value();

        auto kindR = stream.getByte();
        if (!kindR) return nonstd::make_unexpected(kindR.error());
        kind = kindR.value();
        if (kind > static_cast<std::uint8_t>(TimerKind::VillagerCure)) malformed = true;

        auto availableR = stream.getBool();
        if (!availableR) return nonstd::make_unexpected(availableR.error());
        available = availableR.value();

        auto breedableR = stream.getBool();
        if (!breedableR) return nonstd::make_unexpected(breedableR.error());
        breedable = breedableR.value();

        auto cooldownR = stream.getSignedInt();
        if (!cooldownR) return nonstd::make_unexpected(cooldownR.error());
        cooldownTicks = cooldownR.value();
        if (cooldownTicks < 0) malformed = true;

        auto convertingR = stream.getBool();
        if (!convertingR) return nonstd::make_unexpected(convertingR.error());
        converting = convertingR.value();

        auto conversionR = stream.getSignedInt();
        if (!conversionR) return nonstd::make_unexpected(conversionR.error());
        conversionTicks = conversionR.value();
        if (conversionTicks < 0) malformed = true;
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kBreedingProtocolVersion && requestId != 0
            && std::isfinite(x) && std::isfinite(y) && std::isfinite(z)
            && kind <= static_cast<std::uint8_t>(TimerKind::VillagerCure)
            && cooldownTicks >= 0 && cooldownTicks <= 1000000
            && conversionTicks >= 0 && conversionTicks <= 1000000;
    }
};

} // namespace jades::net
