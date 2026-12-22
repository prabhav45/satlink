#include "packet.hpp"

#include <algorithm>

namespace {
void put16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v >> 8);
    p[1] = static_cast<std::uint8_t>(v & 0xFF);
}
std::uint16_t get16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}
}  // namespace

std::uint16_t crc16(const std::uint8_t* data, std::size_t size) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < size; ++i) {
        crc = static_cast<std::uint16_t>(crc ^ (data[i] << 8));
        for (int bit = 0; bit < 8; ++bit) {
            bool top = crc & 0x8000;
            crc = static_cast<std::uint16_t>(crc << 1);
            if (top) crc ^= 0x1021;
        }
    }
    return crc;
}

Frame encode(const Packet& packet) {
    Frame f;
    std::size_t len = std::min<std::size_t>(packet.len, kMaxPayload);
    f.bytes[0] = kSync0;
    f.bytes[1] = kSync1;
    f.bytes[2] = static_cast<std::uint8_t>(packet.type);
    put16(&f.bytes[3], packet.seq);
    f.bytes[5] = static_cast<std::uint8_t>(len);
    std::copy_n(packet.payload.begin(), len, f.bytes.begin() + kHeaderSize);
    std::size_t crc_at = kHeaderSize + len;
    put16(&f.bytes[crc_at], crc16(&f.bytes[2], crc_at - 2));
    f.size = crc_at + kCrcSize;
    return f;
}

Packet pack_telemetry(std::uint16_t seq, const Telemetry& t) {
    Packet p;
    p.type = PacketType::Telemetry;
    p.seq = seq;
    p.len = 8;
    put16(&p.payload[0], static_cast<std::uint16_t>(t.time_ms >> 16));
    put16(&p.payload[2], static_cast<std::uint16_t>(t.time_ms & 0xFFFF));
    put16(&p.payload[4], static_cast<std::uint16_t>(t.temp_centi_c));
    put16(&p.payload[6], t.battery_mv);
    return p;
}

bool unpack_telemetry(const Packet& p, Telemetry& out) {
    if (p.type != PacketType::Telemetry || p.len != 8) return false;
    out.time_ms = (static_cast<std::uint32_t>(get16(&p.payload[0])) << 16) | get16(&p.payload[2]);
    out.temp_centi_c = static_cast<std::int16_t>(get16(&p.payload[4]));
    out.battery_mv = get16(&p.payload[6]);
    return true;
}

void Decoder::discard(std::size_t n) {
    std::copy(buf_.begin() + n, buf_.begin() + size_, buf_.begin());
    size_ -= n;
}

bool Decoder::push(std::uint8_t byte, Packet& out) {
    buf_[size_++] = byte;

    // Whenever the buffer can't be a frame, drop ONE byte and look again.
    // Dropping the whole buffer could throw away the start of a good frame.
    while (size_ > 0) {
        if (buf_[0] != kSync0 || (size_ > 1 && buf_[1] != kSync1)) { discard(1); continue; }
        if (size_ < kHeaderSize) return false;  // need more bytes

        std::size_t len = buf_[5];
        if (len > kMaxPayload) { discard(1); continue; }
        std::size_t total = kHeaderSize + len + kCrcSize;
        if (size_ < total) return false;  // need more bytes

        if (get16(&buf_[total - 2]) != crc16(&buf_[2], total - 4)) {
            ++crc_errors_;
            discard(1);
            continue;
        }
        out.type = static_cast<PacketType>(buf_[2]);
        out.seq = get16(&buf_[3]);
        out.len = static_cast<std::uint8_t>(len);
        std::copy_n(buf_.begin() + kHeaderSize, len, out.payload.begin());
        discard(total);
        return true;
    }
    return false;
}
