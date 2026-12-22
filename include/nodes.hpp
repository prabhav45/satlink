// The two ends of the link. They use a selective-repeat sliding window: up to
// kWindow packets are in flight at once, and each one is acknowledged and resent
// on its own. The ground holds packets that arrive early until the gap is filled.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

#include "packet.hpp"
#include "ring_buffer.hpp"

constexpr std::size_t kWindow = 16;  // both ends must use the same value
static_assert(65536 % kWindow == 0, "slots are seq % kWindow, which must survive seq wrapping");

class Satellite {
public:
    static constexpr std::uint32_t kTimeoutMs = 60;  // must exceed the round trip
    static constexpr std::size_t kQueueSize = 64;
    static_assert(kWindow <= kQueueSize);

    explicit Satellite(std::uint16_t first_seq = 0) : next_seq_(first_seq) {}

    bool record(const Telemetry& t);                     // false if the queue is full
    bool poll(std::uint32_t now_ms, Frame& out);         // true if `out` should be sent
    void on_byte(std::uint8_t byte);                     // a byte arrived from the ground
    bool idle() const { return queue_.empty(); }
    std::uint32_t retransmits() const { return retransmits_; }
    std::uint32_t overruns() const { return overruns_; }

private:
    struct Pending {
        Packet packet;
        bool sent = false;
        bool acked = false;
        std::uint32_t sent_at_ms = 0;
    };
    std::size_t in_window() const { return queue_.size() < kWindow ? queue_.size() : kWindow; }

    RingBuffer<Pending, kQueueSize> queue_;  // the first kWindow entries may be in flight
    Decoder decoder_;
    std::uint16_t next_seq_;
    std::uint32_t retransmits_ = 0;
    std::uint32_t overruns_ = 0;
};

class GroundStation {
public:
    explicit GroundStation(std::uint16_t first_seq = 0) : expected_(first_seq) {}

    bool on_byte(std::uint8_t byte, Frame& ack);  // true if `ack` should be sent
    // Takes the next reading in order; false if it hasn't arrived yet. One byte can
    // fill a gap and release several readings, so call this until it returns false.
    bool read(Telemetry& out);
    std::uint32_t duplicates() const { return duplicates_; }
    std::uint32_t crc_errors() const { return decoder_.crc_errors(); }

private:
    Decoder decoder_;
    struct Slot {
        bool filled = false;
        Telemetry data;
    };
    std::array<Slot, kWindow> slots_{};  // packet `seq` is held in slot seq % kWindow
    std::uint16_t expected_;             // the next packet read() will return
    std::uint32_t duplicates_ = 0;
};
