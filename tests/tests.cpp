#include <cstdio>

#include "nodes.hpp"
#include "simulation.hpp"

static int failures = 0;
#define CHECK(x) \
    do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static int count_packets(Decoder& d, const Frame& f, Packet& p) {
    int n = 0;
    for (std::size_t i = 0; i < f.size; ++i) n += d.push(f.bytes[i], p);
    return n;
}

static void test_crc() {
    const std::uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(crc16(data, sizeof data) == 0x29B1);  // published check value
}

static void test_round_trip() {
    Telemetry in{4000000000u, -4000, 8400}, out;
    Decoder d;
    Packet p;
    CHECK(count_packets(d, encode(pack_telemetry(65535, in)), p) == 1);
    CHECK(p.seq == 65535 && unpack_telemetry(p, out));
    CHECK(out.time_ms == in.time_ms && out.temp_centi_c == -4000 && out.battery_mv == 8400);
}

static void test_every_single_bit_flip_is_rejected() {
    Frame good = encode(pack_telemetry(7, {1000, 2150, 8000}));
    for (std::size_t bit = 0; bit < good.size * 8; ++bit) {
        Frame bad = good;
        bad.bytes[bit / 8] ^= static_cast<std::uint8_t>(1 << (bit % 8));
        Decoder d;
        Packet p;
        CHECK(count_packets(d, bad, p) == 0);
    }
}

static void test_recovers_after_noise() {
    Decoder d;
    Packet p;
    for (std::uint8_t b : {0x00, 0x1A, 0x1A, 0xCF, 0xFF, 0x42}) d.push(b, p);
    Frame f = encode(pack_telemetry(1, {}));
    int n = 0;
    for (int i = 0; i < 4; ++i) n += count_packets(d, f, p);
    CHECK(n >= 3);
}

static void test_ring_buffer() {
    RingBuffer<int, 3> q;
    CHECK(q.push(1) && q.push(2) && q.push(3) && !q.push(4));
    q.pop();
    CHECK(q.push(5));  // wraps around
    CHECK(q.front() == 2); q.pop();
    CHECK(q.front() == 3); q.pop();
    CHECK(q.front() == 5); q.pop();
    CHECK(q.empty());
}

// Sends one whole frame to the ground. Returns true if it was acknowledged.
static bool deliver(GroundStation& g, std::uint16_t seq, std::uint32_t time_ms) {
    Frame f = encode(pack_telemetry(seq, {time_ms, 0, 0})), ack;
    bool acked = false;
    for (std::size_t i = 0; i < f.size; ++i) acked |= g.on_byte(f.bytes[i], ack);
    return acked;
}

static void send_ack(Satellite& s, std::uint16_t seq) {
    Packet p;
    p.type = PacketType::Ack;
    p.seq = seq;
    Frame f = encode(p);
    for (std::size_t i = 0; i < f.size; ++i) s.on_byte(f.bytes[i]);
}

static std::uint16_t seq_of(const Frame& f) {
    return static_cast<std::uint16_t>((f.bytes[3] << 8) | f.bytes[4]);
}

static void test_ground_reorders() {
    GroundStation g(65535);  // the gap spans the sequence number wrap
    Telemetry t;
    CHECK(deliver(g, 0, 101) && deliver(g, 1, 102));
    CHECK(!g.read(t));  // still waiting for 65535
    CHECK(deliver(g, 0, 101) && g.duplicates() == 1);
    CHECK(deliver(g, 65535, 100));
    for (std::uint32_t want = 100; want <= 102; ++want) CHECK(g.read(t) && t.time_ms == want);
    CHECK(!g.read(t));
    CHECK(deliver(g, 65535, 100) && g.duplicates() == 2 && !g.read(t));  // old packet: ACK only
}

static void test_ground_never_acks_what_it_cannot_keep() {
    GroundStation g;
    CHECK(deliver(g, kWindow - 1, 0));
    CHECK(!deliver(g, kWindow, 0));
}

static void test_satellite_window() {
    Satellite s(65530);
    Frame f;
    for (std::size_t i = 0; i < kWindow + 2; ++i) CHECK(s.record({}));
    for (std::size_t i = 0; i < kWindow; ++i)
        CHECK(s.poll(0, f) && seq_of(f) == static_cast<std::uint16_t>(65530 + i));
    CHECK(!s.poll(0, f));  // window full

    send_ack(s, 65531);    // not the oldest, so the window can't move yet
    CHECK(!s.poll(1, f));
    send_ack(s, 65530);    // now it moves past both
    CHECK(s.poll(1, f) && seq_of(f) == static_cast<std::uint16_t>(65530 + kWindow));
    CHECK(s.poll(1, f) && seq_of(f) == static_cast<std::uint16_t>(65531 + kWindow));
    CHECK(!s.poll(1, f) && s.retransmits() == 0);

    send_ack(s, 65533);
    CHECK(s.poll(Satellite::kTimeoutMs, f) && seq_of(f) == 65532);
    CHECK(s.poll(Satellite::kTimeoutMs, f) && seq_of(f) == 65534);  // 65533 is not resent
    CHECK(s.retransmits() == 2);
}

static void test_samples_faster_than_round_trip() {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        SimConfig c;
        c.rng_seed = seed;
        c.sample_every_ms = 20;
        c.first_seq = 65000;
        SimResult r = run_simulation(c);
        CHECK(r.finished && r.delivered == c.samples && r.wrong == 0 && r.overruns == 0);
    }
}

static void test_bad_link_loses_nothing() {
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        SimConfig c;
        c.rng_seed = seed;
        c.first_seq = 65000;  // sequence numbers wrap during the run
        SimResult r = run_simulation(c);
        CHECK(r.finished && r.delivered == c.samples && r.wrong == 0 && r.overruns == 0);
        CHECK(r.retransmits > 0 && r.crc_errors > 0);
    }
}

int main() {
    test_crc();
    test_round_trip();
    test_every_single_bit_flip_is_rejected();
    test_recovers_after_noise();
    test_ring_buffer();
    test_ground_reorders();
    test_ground_never_acks_what_it_cannot_keep();
    test_satellite_window();
    test_samples_faster_than_round_trip();
    test_bad_link_loses_nothing();
    std::puts(failures ? "TESTS FAILED" : "all tests passed");
    return failures != 0;
}
