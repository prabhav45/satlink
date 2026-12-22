// Runs the satellite and ground station against a simulated radio link.
// This part only runs on a PC, so it is free to use the heap.
#pragma once
#include <cstdint>

struct SimConfig {
    int samples = 1000;
    double loss = 0.2;           // chance that a whole frame disappears
    double bit_error = 0.0005;   // chance that each bit flips
    std::uint32_t latency_ms = 20;  // one way
    std::uint32_t sample_every_ms = 100;
    std::uint16_t first_seq = 0;
    std::uint32_t rng_seed = 1;
};

struct SimResult {
    int delivered = 0;
    int wrong = 0;  // delivered, but contents or order don't match what was sent
    std::uint32_t retransmits = 0, overruns = 0, duplicates = 0, crc_errors = 0;
    std::uint32_t elapsed_ms = 0;
    bool finished = false;
};

SimResult run_simulation(const SimConfig& config);
