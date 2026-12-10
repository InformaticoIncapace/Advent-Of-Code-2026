# Day 8: Word Pass

- **Part 1:** Traces characters back to the initial seed via $O(1)$ inverse triangular projection using exact 64-bit integer square roots (`isqrt64`).
- **Part 2:** Reuses the same $O(1)$ integer projection with the `100,000,000,000,000` start offset without allocating extra memory.

## Usage

```bash
make
./build/Day-8