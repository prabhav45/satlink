// Wire format (multi-byte numbers are big-endian):
//
//   | 0x1A 0xCF | type | seq | len | payload    | crc16 |
//   |     2     |  1   |  2  |  1  | 0-16 bytes |   2   |
//
// The CRC covers everything between the sync bytes and the CRC itself.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

constexpr std::uint8_t kSync0 = 0x1A;
constexpr std::uint8_t kSync1 = 0xCF;
constexpr std::size_t kHeaderSize = 6;
constexpr std::size_t kMaxPayload = 16;
constexpr std::size_t kCrcSize = 2;
constexpr std::size_t kMaxFrame = kHeaderSize + kMaxPayload + kCrcSize;

enum class PacketType : std::uint8_t { Telemetry = 1, Ack = 2 };

struct Packet {
    PacketType type = PacketType::Telemetry;
    std::uint16_t seq = 0;
    std::uint8_t len = 0;
    std::array<std::uint8_t, kMaxPayload> payload{};
};

struct Frame {
    std::array<std::uint8_t, kMaxFrame> bytes{};
    std::size_t size = 0;
};

struct Telemetry {
    std::uint32_t time_ms = 0;
    std::int16_t temp_centi_c = 0;  // 2150 means 21.50 C, avoids floating point
    std::uint16_t battery_mv = 0;
};

std::uint16_t crc16(const std::uint8_t* data, std::size_t size);  // CRC-16/CCITT-FALSE
Frame encode(const Packet& packet);
Packet pack_telemetry(std::uint16_t seq, const Telemetry& t);
bool unpack_telemetry(const Packet& packet, Telemetry& out);

// Finds valid packets in a stream of bytes that may contain noise.
class Decoder {
public:
    // Feed one byte. Returns true when it completes a valid packet.
    bool push(std::uint8_t byte, Packet& out);
    std::uint32_t crc_errors() const { return crc_errors_; }

private:
    void discard(std::size_t n);
    std::array<std::uint8_t, kMaxFrame> buf_{};
    std::size_t size_ = 0;
    std::uint32_t crc_errors_ = 0;
};
