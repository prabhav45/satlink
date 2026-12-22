// The two ends of the link. They use a stop-and-wait protocol: the satellite
// sends one packet and repeats it until the ground acknowledges it.
#pragma once
#include <cstdint>

#include "packet.hpp"
#include "ring_buffer.hpp"

class Satellite {
public:
    static constexpr std::uint32_t kTimeoutMs = 60;  // must exceed the round trip
    static constexpr std::size_t kQueueSize = 64;

    explicit Satellite(std::uint16_t first_seq = 0) : next_seq_(first_seq) {}

    bool record(const Telemetry& t);                     // false if the queue is full
    bool poll(std::uint32_t now_ms, Frame& out);         // true if `out` should be sent
    void on_byte(std::uint8_t byte);                     // a byte arrived from the ground
    bool idle() const { return queue_.empty(); }
    std::uint32_t retransmits() const { return retransmits_; }
    std::uint32_t overruns() const { return overruns_; }

private:
    RingBuffer<Packet, kQueueSize> queue_;
    Decoder decoder_;
    std::uint16_t next_seq_;
    bool waiting_ = false;
    std::uint32_t sent_at_ms_ = 0;
    std::uint32_t retransmits_ = 0;
    std::uint32_t overruns_ = 0;
};

class GroundStation {
public:
    explicit GroundStation(std::uint16_t first_seq = 0) : expected_(first_seq) {}

    struct Result {
        bool send_ack = false;
        Frame ack;
        bool new_data = false;
        Telemetry data;
    };
    Result on_byte(std::uint8_t byte);
    std::uint32_t duplicates() const { return duplicates_; }
    std::uint32_t crc_errors() const { return decoder_.crc_errors(); }

private:
    Decoder decoder_;
    std::uint16_t expected_;
    std::uint32_t duplicates_ = 0;
};
