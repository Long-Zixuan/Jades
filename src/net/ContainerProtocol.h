#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ll/api/network/packet/Packet.h"

#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/deps/core/utility/ReadOnlyBinaryStream.h"
#include "mc/world/level/BlockPos.h"

namespace jades::net {

/// Wire protocol for the optional server-side container preview bridge.
/// Bump this when packet fields change incompatibly.
inline constexpr std::uint16_t kProtocolVersion = 1;

/// A double chest has 54 slots. Keep a hard upper bound for both writing and
/// reading so a malformed peer cannot make the client allocate unbounded data.
inline constexpr std::size_t kMaxPreviewItems = 54;
inline constexpr std::size_t kMaxItemIdBytes  = 128;
inline constexpr std::size_t kMaxTitleBytes   = 128;

/// The only information a HUD needs about one non-empty stack.
/// No item NBT, enchantments, or arbitrary payloads are transferred.
struct ContainerItem {
    std::string   typeName;
    std::int16_t  aux       = 0;
    std::uint8_t  count     = 1;
    std::int16_t  damage    = 0;
    std::int16_t  maxDamage = 0;
};

/// client -> server: ask for the container currently under the crosshair.
class ContainerRequestPacket final : public ll::network::PacketBase<ContainerRequestPacket> {
public:
    static constexpr std::uint32_t PacketVersion{kProtocolVersion};

    std::uint16_t version   = kProtocolVersion;
    std::uint64_t requestId = 0;
    std::int32_t  dimension = 0;
    BlockPos      pos{};
    bool          malformed = false;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeUnsignedInt64(static_cast<::uint64>(requestId), "requestId", "");
        stream.writeSignedInt(static_cast<int>(dimension), "dimension", "");
        stream.writeSignedInt(pos.x, "x", "");
        stream.writeSignedInt(pos.y, "y", "");
        stream.writeSignedInt(pos.z, "z", "");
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

        auto readCoord = [&](int& out) -> bool {
            auto value = stream.getSignedInt();
            if (!value) {
                malformed = true;
                return false;
            }
            out = value.value();
            return true;
        };
        if (!readCoord(pos.x) || !readCoord(pos.y) || !readCoord(pos.z)) {
            return {};
        }
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kProtocolVersion && requestId != 0;
    }
};

/// server -> client: the validated title and non-empty inventory stacks.
class ContainerResponsePacket final : public ll::network::PacketBase<ContainerResponsePacket> {
public:
    static constexpr std::uint32_t PacketVersion{kProtocolVersion};

    std::uint16_t version   = kProtocolVersion;
    std::uint64_t requestId = 0;
    std::int32_t  dimension = 0;
    BlockPos      pos{};
    bool          available = false;
    bool          truncated = false;
    bool          malformed = false;
    std::string   title;
    std::vector<ContainerItem> items;

    void write(BinaryStream& stream) const override {
        stream.writeUnsignedShort(version, "version", "");
        stream.writeUnsignedInt64(static_cast<::uint64>(requestId), "requestId", "");
        stream.writeSignedInt(static_cast<int>(dimension), "dimension", "");
        stream.writeSignedInt(pos.x, "x", "");
        stream.writeSignedInt(pos.y, "y", "");
        stream.writeSignedInt(pos.z, "z", "");
        stream.writeBool(available, "available", "");
        stream.writeBool(truncated, "truncated", "");
        stream.writeString(title, "title", "");
        stream.writeByte(static_cast<uchar>(items.size()), "count", "");
        for (auto const& item : items) {
            stream.writeString(item.typeName, "typeName", "");
            stream.writeSignedShort(item.aux, "aux", "");
            stream.writeByte(item.count, "count", "");
            stream.writeSignedShort(item.damage, "damage", "");
            stream.writeSignedShort(item.maxDamage, "maxDamage", "");
        }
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

        auto readCoord = [&](int& out) -> bool {
            auto value = stream.getSignedInt();
            if (!value) {
                malformed = true;
                return false;
            }
            out = value.value();
            return true;
        };
        if (!readCoord(pos.x) || !readCoord(pos.y) || !readCoord(pos.z)) return {};

        auto availableR = stream.getBool();
        if (!availableR) return nonstd::make_unexpected(availableR.error());
        available = availableR.value();

        auto truncatedR = stream.getBool();
        if (!truncatedR) return nonstd::make_unexpected(truncatedR.error());
        truncated = truncatedR.value();

        auto titleR = stream.getString(kMaxTitleBytes);
        if (!titleR) return nonstd::make_unexpected(titleR.error());
        title = std::move(titleR.value());

        auto countR = stream.getByte();
        if (!countR) return nonstd::make_unexpected(countR.error());
        std::uint8_t const count = countR.value();
        if (count > kMaxPreviewItems) {
            malformed = true;
            return {};
        }

        items.reserve(count);
        for (std::uint8_t i = 0; i < count; ++i) {
            ContainerItem item{};
            auto typeR = stream.getString(kMaxItemIdBytes);
            if (!typeR) return nonstd::make_unexpected(typeR.error());
            item.typeName = std::move(typeR.value());

            auto auxR = stream.getSignedShort();
            if (!auxR) return nonstd::make_unexpected(auxR.error());
            item.aux = auxR.value();

            auto stackCountR = stream.getByte();
            if (!stackCountR) return nonstd::make_unexpected(stackCountR.error());
            item.count = stackCountR.value();

            auto damageR = stream.getSignedShort();
            if (!damageR) return nonstd::make_unexpected(damageR.error());
            item.damage = damageR.value();

            auto maxDamageR = stream.getSignedShort();
            if (!maxDamageR) return nonstd::make_unexpected(maxDamageR.error());
            item.maxDamage = maxDamageR.value();

            if (item.typeName.empty() || item.count == 0 || item.damage < 0 || item.maxDamage < 0) {
                malformed = true;
            }
            items.push_back(std::move(item));
        }
        return {};
    }

    [[nodiscard]] bool valid() const noexcept {
        return !malformed && version == kProtocolVersion && items.size() <= kMaxPreviewItems;
    }
};

} // namespace jades::net
