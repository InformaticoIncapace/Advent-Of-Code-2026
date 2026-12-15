# Day 11: Sprawling Warehouse

- **Part 1:** Streams conditional accumulator assembly instructions into a cache-aligned representation and executes the program forward from `acc = 2026`.
- **Part 2:** Inverts the piecewise-affine instruction sequence backward from `acc = 2026` in linear $O(N \cdot K)$ time using order-preserving preimages and two-pointer interval coalescing to count all valid initial location IDs.

## Usage

```bash
make
./build/Day-11