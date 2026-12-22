#include "nodes.hpp"

bool Satellite::record(const Telemetry& t) {
    if (!queue_.push(pack_telemetry(next_seq_, t))) {
        ++overruns_;
        return false;
    }
    ++next_seq_;  // wraps from 65535 to 0
    return true;
}

bool Satellite::poll(std::uint32_t now_ms, Frame& out) {
    if (queue_.empty()) return false;
    if (waiting_) {
        if (now_ms - sent_at_ms_ < kTimeoutMs) return false;
        ++retransmits_;
    }
    out = encode(queue_.front());
    waiting_ = true;
    sent_at_ms_ = now_ms;
    return true;
}

void Satellite::on_byte(std::uint8_t byte) {
    Packet p;
    if (!decoder_.push(byte, p) || p.type != PacketType::Ack) return;
    // Ignore late ACKs for packets that were already confirmed.
    if (waiting_ && p.seq == queue_.front().seq) {
        queue_.pop();
        waiting_ = false;
    }
}

GroundStation::Result GroundStation::on_byte(std::uint8_t byte) {
    Result r;
    Packet p;
    if (!decoder_.push(byte, p) || !unpack_telemetry(p, r.data)) return r;

    if (p.seq == expected_) {
        r.new_data = true;
        ++expected_;
    } else {
        ++duplicates_;  // our ACK was lost, so the satellite sent it again
    }
    // ACK duplicates too, or the satellite would resend forever.
    Packet ack;
    ack.type = PacketType::Ack;
    ack.seq = p.seq;
    r.ack = encode(ack);
    r.send_ack = true;
    return r;
}
