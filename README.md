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
- **Reliability** (`nodes.cpp`): a selective-repeat sliding window. Up to 16 packets are in flight at once, each resent until it is acknowledged; the ground puts them back in order and ignores duplicates.
- **Memory**: the packet, satellite and ground code uses fixed-size buffers, with no heap allocation.
- **Simulation** (`simulation.cpp`): the lossy link, seeded so every run is repeatable.

## Results (1,000 samples, 20 ms each way)

| Frame loss | Bit error rate | Sample every | Delivered | Dropped (queue full) |
|---|---|---|---|---|
| 0% | 0 | 100 ms | 1000 | 0 |
| 20% | 0.0005 | 100 ms | 1000 | 0 |
| 40% | 0.0005 | 100 ms | 1000 | 0 |
| 0% | 0 | 20 ms | 1000 | 0 |
| 20% | 0.0005 | 20 ms | 1000 | 0 |
| 40% | 0.0005 | 20 ms | 834 | 166 |
| 0% | 0 | 2 ms | 832 | 168 |

## Known limits

- At most 16 packets are in flight at a time, so a perfect link tops out at about
  16 packets per 40 ms round trip. Losses lower that, because the window can't move
  past a missing packet. Sampling faster than the link can carry fills the queue.
- The resend timeout is fixed at 60 ms, so it only suits round trips shorter than that.

## AI assistance

The first version was generated with Claude. Changes after that are in the commit history.
