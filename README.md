# satlink

A simulated satellite sends sensor readings to a ground station over a radio
link that loses and corrupts packets. Written in C++17 with no libraries.

## Run it

    make satlink && ./satlink      # default link: 20% loss, 0.0005 bit error rate
    ./satlink 0.4 0.0005 100       # loss, bit error rate, ms between samples
    make test

## How it works

- **Packets** (`packet.cpp`): binary format with sync bytes, sequence number and CRC-16.
- **Decoder** (`packet.cpp`): finds packets in a noisy byte stream and recovers after corruption.
- **Reliability** (`nodes.cpp`): the satellite resends each packet until it is acknowledged; the ground ignores duplicates.
- **Memory**: the packet, satellite and ground code uses fixed-size buffers, with no heap allocation.
- **Simulation** (`simulation.cpp`): the lossy link, seeded so every run is repeatable.

## Results (1,000 samples, 20 ms each way)

| Frame loss | Bit error rate | Sample every | Delivered | Dropped (queue full) |
|---|---|---|---|---|
| 0% | 0 | 100 ms | 1000 | 0 |
| 20% | 0.0005 | 100 ms | 1000 | 0 |
| 40% | 0.0005 | 100 ms | 675 | 325 |
| 0% | 0 | 20 ms | 551 | 449 |

## Known limit

Only one packet is in flight at a time, so a perfect link still tops out at
about one packet per 40 ms round trip. Sampling faster than that fills the queue.
A sliding window would fix this.

## AI assistance

The first version was generated with Claude. Changes after that are in the commit history.
