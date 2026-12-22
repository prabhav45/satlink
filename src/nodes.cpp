#include "nodes.hpp"

bool Satellite::record(const Telemetry& t) {
    Pending p;
    p.packet = pack_telemetry(next_seq_, t);
    if (!queue_.push(p)) {
        ++overruns_;
        return false;
    }
    ++next_seq_;  // wraps from 65535 to 0
    return true;
}

bool Satellite::poll(std::uint32_t now_ms, Frame& out) {
    // Oldest first, because the ground can't release anything until it arrives.
    for (std::size_t i = 0; i < in_window(); ++i) {
        Pending& p = queue_[i];
        if (p.acked) continue;
        if (p.sent) {
            if (now_ms - p.sent_at_ms < kTimeoutMs) continue;
            ++retransmits_;
        }
        out = encode(p.packet);
        p.sent = true;
        p.sent_at_ms = now_ms;
        return true;
    }
    return false;
}

void Satellite::on_byte(std::uint8_t byte) {
    Packet ack;
    if (!decoder_.push(byte, ack) || ack.type != PacketType::Ack || queue_.empty()) return;
    // Distance from the oldest packet. The cast makes this work when seq wraps, and
    // turns late ACKs for already confirmed packets into huge values we ignore.
    auto i = static_cast<std::uint16_t>(ack.seq - queue_.front().packet.seq);
    if (i >= in_window() || !queue_[i].sent) return;
    queue_[i].acked = true;
    while (!queue_.empty() && queue_.front().acked) queue_.pop();
}

bool GroundStation::on_byte(std::uint8_t byte, Frame& ack) {
    Packet p;
    Telemetry t;
    if (!decoder_.push(byte, p) || !unpack_telemetry(p, t)) return false;

    auto ahead = static_cast<std::uint16_t>(p.seq - expected_);
    auto behind = static_cast<std::uint16_t>(expected_ - p.seq);
    if (ahead < kWindow) {
        Slot& slot = slots_[p.seq % kWindow];
        if (slot.filled) ++duplicates_;
        slot.filled = true;
        slot.data = t;
    } else if (behind <= kWindow) {
        ++duplicates_;  // our ACK was lost, so the satellite sent it again
    } else {
        return false;  // no room to keep it, so it must not be acknowledged
    }
    // ACK duplicates too, or the satellite would resend forever.
    Packet reply;
    reply.type = PacketType::Ack;
    reply.seq = p.seq;
    ack = encode(reply);
    return true;
}

bool GroundStation::read(Telemetry& out) {
    Slot& slot = slots_[expected_ % kWindow];
    if (!slot.filled) return false;
    out = slot.data;
    slot.filled = false;
    ++expected_;
    return true;
}
