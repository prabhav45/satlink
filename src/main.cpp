// Usage: ./satlink [loss 0-0.9] [bit_error_rate] [ms_between_samples]
#include <cstdio>
#include <cstdlib>

#include "simulation.hpp"

int main(int argc, char** argv) {
    SimConfig c;
    if (argc > 1) c.loss = std::atof(argv[1]);
    if (argc > 2) c.bit_error = std::atof(argv[2]);
    int every = argc > 3 ? std::atoi(argv[3]) : 100;
    if (c.loss < 0 || c.loss > 0.9 || c.bit_error < 0 || c.bit_error > 0.01 || every < 1) {
        std::fprintf(stderr, "usage: ./satlink [loss 0-0.9] [bit_error 0-0.01] [ms_between_samples]\n");
        return 1;
    }
    c.sample_every_ms = static_cast<std::uint32_t>(every);
    SimResult r = run_simulation(c);
    std::printf("link: %.0f%% frame loss, %g bit error rate, %u ms each way\n",
                c.loss * 100, c.bit_error, c.latency_ms);
    std::printf("samples taken      %d\n", c.samples);
    std::printf("delivered          %d (%d wrong)\n", r.delivered, r.wrong);
    std::printf("dropped, queue full %u\n", r.overruns);
    std::printf("retransmits        %u\n", r.retransmits);
    std::printf("duplicates ignored %u\n", r.duplicates);
    std::printf("crc errors caught  %u\n", r.crc_errors);
    std::printf("simulated time     %.1f s\n", r.elapsed_ms / 1000.0);
    return r.finished && r.wrong == 0 ? 0 : 1;
}
