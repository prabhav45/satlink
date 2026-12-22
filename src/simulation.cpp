#include "simulation.hpp"

#include <deque>
#include <random>

#include "nodes.hpp"

namespace {
class LossyLink {
public:
    LossyLink(const SimConfig& c, std::mt19937& rng) : config_(c), rng_(rng) {}

    void send(Frame f, std::uint32_t now) {
        if (chance(config_.loss)) return;
        for (std::size_t i = 0; i < f.size; ++i)
            for (int bit = 0; bit < 8; ++bit)
                if (chance(config_.bit_error)) f.bytes[i] ^= static_cast<std::uint8_t>(1 << bit);
        in_flight_.push_back({now + config_.latency_ms, f});
    }
    bool receive(Frame& out, std::uint32_t now) {
        if (in_flight_.empty() || in_flight_.front().arrives > now) return false;
        out = in_flight_.front().frame;
        in_flight_.pop_front();
        return true;
    }

private:
    struct InFlight { std::uint32_t arrives; Frame frame; };
    bool chance(double p) { return std::uniform_real_distribution<double>(0, 1)(rng_) < p; }
    const SimConfig& config_;
    std::mt19937& rng_;
    std::deque<InFlight> in_flight_;
};

bool same(const Telemetry& a, const Telemetry& b) {
    return a.time_ms == b.time_ms && a.temp_centi_c == b.temp_centi_c && a.battery_mv == b.battery_mv;
}
}  // namespace

SimResult run_simulation(const SimConfig& c) {
    std::mt19937 rng(c.rng_seed);
    LossyLink down(c, rng), up(c, rng);
    Satellite sat(c.first_seq);
    GroundStation ground(c.first_seq);
    std::deque<Telemetry> expected;  // what the ground should receive, in order
    SimResult r;
    int taken = 0;
    const std::uint32_t limit = static_cast<std::uint32_t>(c.samples) * c.sample_every_ms + 600000;

    std::uint32_t now = 0;
    for (; now < limit; ++now) {  // one loop is one millisecond
        if (taken < c.samples && now % c.sample_every_ms == 0) {
            Telemetry t;
            t.time_ms = now;
            t.temp_centi_c = static_cast<std::int16_t>(-4000 + taken % 8000);
            t.battery_mv = static_cast<std::uint16_t>(8400 - taken % 1000);
            if (sat.record(t)) expected.push_back(t);
            ++taken;
        }
        Frame f;
        if (sat.poll(now, f)) down.send(f, now);
        while (down.receive(f, now)) {
            for (std::size_t i = 0; i < f.size; ++i) {
                Frame ack;
                if (ground.on_byte(f.bytes[i], ack)) up.send(ack, now);
                Telemetry got;
                while (ground.read(got)) {
                    ++r.delivered;
                    if (expected.empty() || !same(expected.front(), got)) ++r.wrong;
                    if (!expected.empty()) expected.pop_front();
                }
            }
        }
        while (up.receive(f, now))
            for (std::size_t i = 0; i < f.size; ++i) sat.on_byte(f.bytes[i]);
        if (taken == c.samples && sat.idle()) { r.finished = true; break; }
    }
    r.elapsed_ms = now;
    r.retransmits = sat.retransmits();
    r.overruns = sat.overruns();
    r.duplicates = ground.duplicates();
    r.crc_errors = ground.crc_errors();
    return r;
}
