# Day 10: Icy Expanse

- **Part 1:** Computes shortest walkable distances from each shelter via BFS and solves the minimum-cost robot-to-shelter assignment in $O(K^3)$ using the Hungarian algorithm.
- **Part 2:** Finds the shortest simultaneous broadcast sequence via A* search with a consistent bottleneck-distance heuristic, an $O(1)$ Dial's bucket queue, a contiguous state arena, and an FNV-1a open-addressing hash table.

## Usage

```bash
make
./build/Day-10