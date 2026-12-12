/*
 * Advent of Code 2026 - Day 10: Icy Expanse
 *
 * Computes the minimum instructions required to move every robot into a
 * distinct shelter for each isolated ice-lake region:
 * - Part 1: single-robot movement; combines per-shelter BFS distances with
 *           the O(K^3) Hungarian algorithm for minimum-cost bipartite matching.
 * - Part 2: simultaneous broadcast movement; uses A* search with a consistent
 *           bottleneck-distance heuristic, O(1) Dial's bucket queue, a contiguous
 *           state arena, and an FNV-1a open-addressing hash table.
 */

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024
#define MAX_ROBOTS 32
#define INITIAL_HASH_CAP (1U << 16)
#define INVALID_ID UINT32_MAX

/* Cardinal movement deltas: Up, Down, Left, Right */
static const int DIR_DR[4] = { -1, 1, 0, 0 };
static const int DIR_DC[4] = { 0, 0, -1, 1 };

typedef struct {
    int rows;
    int cols;
    char **grid;
} Region;

/* Canonical sorted walkable-cell indices of all robots in a region */
typedef struct {
    uint16_t pos[MAX_ROBOTS];
} State;

/* Dynamic array of state IDs for a single f-cost bucket in Dial's algorithm */
typedef struct {
    uint32_t *ids;
    size_t count;
    size_t cap;
} Bucket;

/* Open-addressing hash table mapping State -> uint32_t state ID in the arena */
typedef struct {
    uint32_t *slots;
    size_t cap;
    size_t size;
} IdHashSet;

/* Contiguous storage for all unique states discovered during A* */
typedef struct {
    State *states;
    uint32_t *g_cost;
    size_t count;
    size_t cap;
} StateArena;

/*
 * Reads all lines (including blank lines, which separate regions) from a file.
 * Stores total line count in *out_count. Caller must free with free_lines().
 */
char **read_lines(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 32;
    int count = 0;
    char **lines = malloc((size_t)capacity * sizeof(char *));
    if (lines == NULL) {
        perror("Initial lines allocation failed");
        fclose(file);
        return NULL;
    }

    char buffer[MAX_LINE_LEN];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        buffer[strcspn(buffer, "\r\n")] = '\0';
        size_t len = strlen(buffer);

        if (count == capacity) {
            capacity *= 2;
            char **temp = realloc(lines, (size_t)capacity * sizeof(char *));
            if (temp == NULL) {
                perror("Lines reallocation failed");
                for (int i = 0; i < count; i++) {
                    free(lines[i]);
                }
                free(lines);
                fclose(file);
                return NULL;
            }
            lines = temp;
        }

        lines[count] = malloc((len + 1) * sizeof(char));
        if (lines[count] == NULL) {
            perror("Line string allocation failed");
            for (int i = 0; i < count; i++) {
                free(lines[i]);
            }
            free(lines);
            fclose(file);
            return NULL;
        }

        memcpy(lines[count], buffer, len + 1);
        count++;
    }

    fclose(file);
    *out_count = count;
    return lines;
}

/* Frees every line string and then the array of pointers */
void free_lines(char **lines, int count) {
    if (lines == NULL) {
        return;
    }
    for (int i = 0; i < count; i++) {
        free(lines[i]);
    }
    free(lines);
}

/* Splits lines separated by blank lines into an array of Region structs */
Region *parse_regions(char * const *lines, int line_count, int *out_region_count) {
    int capacity = 8;
    int count = 0;
    Region *regions = malloc((size_t)capacity * sizeof(Region));
    if (regions == NULL) {
        return NULL;
    }

    int i = 0;
    while (i < line_count) {
        while (i < line_count && lines[i][0] == '\0') {
            i++;
        }
        if (i >= line_count) {
            break;
        }

        int start = i;
        while (i < line_count && lines[i][0] != '\0') {
            i++;
        }
        int rows = i - start;

        if (count == capacity) {
            capacity *= 2;
            Region *temp = realloc(regions, (size_t)capacity * sizeof(Region));
            if (temp == NULL) {
                free(regions);
                return NULL;
            }
            regions = temp;
        }

        regions[count].rows = rows;
        regions[count].cols = (int)strlen(lines[start]);
        regions[count].grid = malloc((size_t)rows * sizeof(char *));
        if (regions[count].grid == NULL) {
            free(regions);
            return NULL;
        }
        for (int r = 0; r < rows; r++) {
            regions[count].grid[r] = lines[start + r];
        }
        count++;
    }

    *out_region_count = count;
    return regions;
}

/* Frees the Region array (row pointers reference lines owned by read_lines) */
void free_regions(Region *regions, int region_count) {
    if (regions == NULL) {
        return;
    }
    for (int i = 0; i < region_count; i++) {
        free(regions[i].grid);
    }
    free(regions);
}

/* Computes shortest walkable distances from a single shelter to all grid cells */
static void bfs_from_shelter(const Region *reg, int start_idx, int *dist, int *queue) {
    int rows = reg->rows;
    int cols = reg->cols;
    int total_cells = rows * cols;

    for (int i = 0; i < total_cells; i++) {
        dist[i] = INT_MAX;
    }

    int head = 0;
    int tail = 0;
    dist[start_idx] = 0;
    queue[tail++] = start_idx;

    while (head < tail) {
        int curr = queue[head++];
        int r = curr / cols;
        int c = curr % cols;
        int next_dist = dist[curr] + 1;

        for (int d = 0; d < 4; d++) {
            int nr = r + DIR_DR[d];
            int nc = c + DIR_DC[d];

            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols || reg->grid[nr][nc] == '#') {
                continue;
            }

            int nidx = nr * cols + nc;
            if (dist[nidx] == INT_MAX) {
                dist[nidx] = next_dist;
                queue[tail++] = nidx;
            }
        }
    }
}

/* Solves minimum-weight injective assignment (n robots -> m shelters) in O(n^2 * m) */
static long long hungarian_min_cost(int n, int m, const long long cost[MAX_ROBOTS + 1][MAX_ROBOTS + 1]) {
    const long long inf = 1LL << 50;
    long long u[MAX_ROBOTS + 1] = { 0 };
    long long v[MAX_ROBOTS + 1] = { 0 };
    int p[MAX_ROBOTS + 1] = { 0 };
    int way[MAX_ROBOTS + 1] = { 0 };

    for (int i = 1; i <= n; i++) {
        p[0] = i;
        int j0 = 0;
        long long minv[MAX_ROBOTS + 1];
        bool used[MAX_ROBOTS + 1];

        for (int j = 0; j <= m; j++) {
            minv[j] = inf;
            used[j] = false;
        }

        do {
            used[j0] = true;
            int i0 = p[j0];
            long long delta = inf;
            int j1 = 0;

            for (int j = 1; j <= m; j++) {
                if (!used[j]) {
                    long long cur = cost[i0][j] - u[i0] - v[j];
                    if (cur < minv[j]) {
                        minv[j] = cur;
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
            }

            for (int j = 0; j <= m; j++) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);

        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }

    return -v[0];
}

/* Part 1 helper: minimum individual instructions for one region */
static long long solve_region_part1(const Region *reg) {
    int rows = reg->rows;
    int cols = reg->cols;
    int total_cells = rows * cols;

    int robots[MAX_ROBOTS];
    int shelters[MAX_ROBOTS];
    int num_robots = 0;
    int num_shelters = 0;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            char cell = reg->grid[r][c];
            if (cell == '@') {
                robots[num_robots++] = r * cols + c;
            } else if (cell == 'S') {
                shelters[num_shelters++] = r * cols + c;
            }
        }
    }

    if (num_robots == 0) {
        return 0;
    }

    int *dist = malloc((size_t)total_cells * sizeof(int));
    int *queue = malloc((size_t)total_cells * sizeof(int));
    if (dist == NULL || queue == NULL) {
        perror("Part 1 BFS allocation failed");
        free(dist);
        free(queue);
        return 0;
    }

    const long long inf = 1LL << 50;
    long long cost[MAX_ROBOTS + 1][MAX_ROBOTS + 1];

    for (int s = 0; s < num_shelters; s++) {
        bfs_from_shelter(reg, shelters[s], dist, queue);
        for (int i = 0; i < num_robots; i++) {
            int d = dist[robots[i]];
            cost[i + 1][s + 1] = (d == INT_MAX) ? inf : (long long)d;
        }
    }

    free(queue);
    free(dist);

    return hungarian_min_cost(num_robots, num_shelters, cost);
}

/* Part 1: multiply minimum individual instructions across all regions */
long long solve_part1(const Region *regions, int region_count) {
    if (region_count <= 0) {
        return 0;
    }

    long long product = 1;
    for (int i = 0; i < region_count; i++) {
        product *= solve_region_part1(&regions[i]);
    }
    return product;
}

/* Sorts robot walkable-cell IDs in ascending order (canonical representation) */
static void sort_state(State *st, int num_robots) {
    for (int i = 1; i < num_robots; i++) {
        uint16_t key = st->pos[i];
        int j = i - 1;
        while (j >= 0 && st->pos[j] > key) {
            st->pos[j + 1] = st->pos[j];
            j--;
        }
        st->pos[j + 1] = key;
    }
}

/* 64-bit FNV-1a hash over the active robot positions */
static uint64_t hash_state(const State *st, int num_robots) {
    uint64_t h = 14695981039346656037ULL;
    for (int i = 0; i < num_robots; i++) {
        h ^= (uint64_t)st->pos[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static bool states_equal(const State *a, const State *b, int num_robots) {
    return memcmp(a->pos, b->pos, (size_t)num_robots * sizeof(uint16_t)) == 0;
}

/*
 * Single-pass O(K) simultaneous broadcast step.
 * Because walkable IDs follow row-major order:
 * - Up (0) and Left (2) strictly decrease walkable IDs -> iterate 0 .. K-1.
 * - Down (1) and Right (3) strictly increase walkable IDs -> iterate K-1 .. 0.
 */
static State step_broadcast(
    const State *curr,
    int num_robots,
    int dir,
    const int (*next_walk)[4],
    uint32_t *occ_ver,
    uint32_t *ver_counter
) {
    uint32_t ver = ++(*ver_counter);
    for (int i = 0; i < num_robots; i++) {
        occ_ver[curr->pos[i]] = ver;
    }

    State next;
    if (dir == 0 || dir == 2) {
        for (int i = 0; i < num_robots; i++) {
            uint16_t cur_w = curr->pos[i];
            int nxt_w = next_walk[cur_w][dir];
            if (nxt_w >= 0 && occ_ver[nxt_w] != ver) {
                occ_ver[cur_w] = 0;
                occ_ver[nxt_w] = ver;
                next.pos[i] = (uint16_t)nxt_w;
            } else {
                next.pos[i] = cur_w;
            }
        }
    } else {
        for (int i = num_robots - 1; i >= 0; i--) {
            uint16_t cur_w = curr->pos[i];
            int nxt_w = next_walk[cur_w][dir];
            if (nxt_w >= 0 && occ_ver[nxt_w] != ver) {
                occ_ver[cur_w] = 0;
                occ_ver[nxt_w] = ver;
                next.pos[i] = (uint16_t)nxt_w;
            } else {
                next.pos[i] = cur_w;
            }
        }
    }

    sort_state(&next, num_robots);
    return next;
}

/* Consistent heuristic: max over all robots of shortest distance to any shelter */
static int heuristic_cost(const State *st, int num_robots, const int *min_shelter_dist) {
    int max_d = 0;
    for (int i = 0; i < num_robots; i++) {
        int d = min_shelter_dist[st->pos[i]];
        if (d == INT_MAX) {
            return INT_MAX;
        }
        if (d > max_d) {
            max_d = d;
        }
    }
    return max_d;
}

static bool arena_init(StateArena *arena, size_t initial_cap) {
    arena->states = malloc(initial_cap * sizeof(State));
    arena->g_cost = malloc(initial_cap * sizeof(uint32_t));
    if (arena->states == NULL || arena->g_cost == NULL) {
        free(arena->states);
        free(arena->g_cost);
        return false;
    }
    arena->count = 0;
    arena->cap = initial_cap;
    return true;
}

static uint32_t arena_push(StateArena *arena, const State *st, uint32_t g) {
    if (arena->count == arena->cap) {
        size_t new_cap = arena->cap * 2;
        State *new_states = realloc(arena->states, new_cap * sizeof(State));
        if (new_states == NULL) {
            return INVALID_ID;
        }
        arena->states = new_states;

        uint32_t *new_g = realloc(arena->g_cost, new_cap * sizeof(uint32_t));
        if (new_g == NULL) {
            return INVALID_ID;
        }
        arena->g_cost = new_g;
        arena->cap = new_cap;
    }

    uint32_t id = (uint32_t)arena->count++;
    arena->states[id] = *st;
    arena->g_cost[id] = g;
    return id;
}

static void arena_free(StateArena *arena) {
    free(arena->states);
    free(arena->g_cost);
}

static bool idhash_init(IdHashSet *set, size_t initial_cap) {
    set->slots = malloc(initial_cap * sizeof(uint32_t));
    if (set->slots == NULL) {
        return false;
    }
    memset(set->slots, 0xFF, initial_cap * sizeof(uint32_t));
    set->cap = initial_cap;
    set->size = 0;
    return true;
}

static void idhash_free(IdHashSet *set) {
    free(set->slots);
}

static bool idhash_grow(IdHashSet *set, const StateArena *arena, int num_robots) {
    size_t new_cap = set->cap * 2;
    uint32_t *new_slots = malloc(new_cap * sizeof(uint32_t));
    if (new_slots == NULL) {
        return false;
    }
    memset(new_slots, 0xFF, new_cap * sizeof(uint32_t));

    size_t mask = new_cap - 1;
    for (size_t i = 0; i < set->cap; i++) {
        uint32_t id = set->slots[i];
        if (id != INVALID_ID) {
            size_t idx = (size_t)hash_state(&arena->states[id], num_robots) & mask;
            while (new_slots[idx] != INVALID_ID) {
                idx = (idx + 1) & mask;
            }
            new_slots[idx] = id;
        }
    }

    free(set->slots);
    set->slots = new_slots;
    set->cap = new_cap;
    return true;
}

/*
 * Looks up st in the hash table. If absent, inserts it into arena with cost g
 * and sets *is_new = true. Otherwise returns existing ID with *is_new = false.
 */
static uint32_t idhash_get_or_insert(
    IdHashSet *set,
    StateArena *arena,
    const State *st,
    int num_robots,
    uint32_t g,
    bool *is_new
) {
    if ((set->size + 1) * 10 > set->cap * 7) {
        if (!idhash_grow(set, arena, num_robots)) {
            *is_new = false;
            return INVALID_ID;
        }
    }

    size_t mask = set->cap - 1;
    size_t idx = (size_t)hash_state(st, num_robots) & mask;

    while (set->slots[idx] != INVALID_ID) {
        uint32_t id = set->slots[idx];
        if (states_equal(&arena->states[id], st, num_robots)) {
            *is_new = false;
            return id;
        }
        idx = (idx + 1) & mask;
    }

    uint32_t new_id = arena_push(arena, st, g);
    if (new_id == INVALID_ID) {
        *is_new = false;
        return INVALID_ID;
    }

    set->slots[idx] = new_id;
    set->size++;
    *is_new = true;
    return new_id;
}

static bool bucket_push(Bucket *b, uint32_t id) {
    if (b->count == b->cap) {
        size_t new_cap = (b->cap == 0) ? 64 : b->cap * 2;
        uint32_t *temp = realloc(b->ids, new_cap * sizeof(uint32_t));
        if (temp == NULL) {
            return false;
        }
        b->ids = temp;
        b->cap = new_cap;
    }
    b->ids[b->count++] = id;
    return true;
}

/* Part 2 helper: shortest broadcast sequence for one region via A* + Dial's queue */
static long long solve_region_part2(const Region *reg) {
    int rows = reg->rows;
    int cols = reg->cols;
    int total_cells = rows * cols;

    int *cell_to_walk = malloc((size_t)total_cells * sizeof(int));
    int *walk_to_cell = malloc((size_t)total_cells * sizeof(int));
    if (cell_to_walk == NULL || walk_to_cell == NULL) {
        free(cell_to_walk);
        free(walk_to_cell);
        return 0;
    }

    int num_walkable = 0;
    State start = { 0 };
    int num_robots = 0;
    int shelters[MAX_ROBOTS];
    int num_shelters = 0;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int idx = r * cols + c;
            char ch = reg->grid[r][c];
            if (ch == '#') {
                cell_to_walk[idx] = -1;
            } else {
                int wid = num_walkable++;
                cell_to_walk[idx] = wid;
                walk_to_cell[wid] = idx;
                if (ch == '@') {
                    start.pos[num_robots++] = (uint16_t)wid;
                } else if (ch == 'S') {
                    shelters[num_shelters++] = idx;
                }
            }
        }
    }

    if (num_robots == 0) {
        free(cell_to_walk);
        free(walk_to_cell);
        return 0;
    }

    /* Precompute walkable neighbor transitions and minimum distance to any shelter */
    int (*next_walk)[4] = malloc((size_t)num_walkable * sizeof(*next_walk));
    int *min_shelter_dist = malloc((size_t)num_walkable * sizeof(int));
    int *bfs_dist = malloc((size_t)total_cells * sizeof(int));
    int *bfs_queue = malloc((size_t)total_cells * sizeof(int));
    uint32_t *occ_ver = calloc((size_t)num_walkable, sizeof(uint32_t));

    if (!next_walk || !min_shelter_dist || !bfs_dist || !bfs_queue || !occ_ver) {
        free(cell_to_walk);
        free(walk_to_cell);
        free(next_walk);
        free(min_shelter_dist);
        free(bfs_dist);
        free(bfs_queue);
        free(occ_ver);
        return 0;
    }

    for (int w = 0; w < num_walkable; w++) {
        min_shelter_dist[w] = INT_MAX;
        int idx = walk_to_cell[w];
        int r = idx / cols;
        int c = idx % cols;
        for (int d = 0; d < 4; d++) {
            int nr = r + DIR_DR[d];
            int nc = c + DIR_DC[d];
            if (nr < 0 || nr >= rows || nc < 0 || nc >= cols) {
                next_walk[w][d] = -1;
            } else {
                next_walk[w][d] = cell_to_walk[nr * cols + nc];
            }
        }
    }

    for (int s = 0; s < num_shelters; s++) {
        bfs_from_shelter(reg, shelters[s], bfs_dist, bfs_queue);
        for (int w = 0; w < num_walkable; w++) {
            int d = bfs_dist[walk_to_cell[w]];
            if (d < min_shelter_dist[w]) {
                min_shelter_dist[w] = d;
            }
        }
    }

    free(bfs_dist);
    free(bfs_queue);
    free(cell_to_walk);
    free(walk_to_cell);

    sort_state(&start, num_robots);
    int h0 = heuristic_cost(&start, num_robots, min_shelter_dist);
    if (h0 == 0 || h0 == INT_MAX) {
        free(next_walk);
        free(min_shelter_dist);
        free(occ_ver);
        return 0;
    }

    StateArena arena;
    IdHashSet visited;
    if (!arena_init(&arena, INITIAL_HASH_CAP) || !idhash_init(&visited, INITIAL_HASH_CAP)) {
        free(next_walk);
        free(min_shelter_dist);
        free(occ_ver);
        return 0;
    }

    size_t bucket_cap = (size_t)h0 + 64;
    Bucket *buckets = calloc(bucket_cap, sizeof(Bucket));
    if (buckets == NULL) {
        idhash_free(&visited);
        arena_free(&arena);
        free(next_walk);
        free(min_shelter_dist);
        free(occ_ver);
        return 0;
    }

    bool is_new = false;
    uint32_t start_id = idhash_get_or_insert(&visited, &arena, &start, num_robots, 0, &is_new);
    bucket_push(&buckets[h0], start_id);

    size_t cur_f = (size_t)h0;
    uint32_t ver_counter = 0;
    long long answer = 0;

    while (cur_f < bucket_cap) {
        if (buckets[cur_f].count == 0) {
            cur_f++;
            continue;
        }

        uint32_t id = buckets[cur_f].ids[--buckets[cur_f].count];
        uint32_t g = arena.g_cost[id];
        int h = heuristic_cost(&arena.states[id], num_robots, min_shelter_dist);

        /* Skip stale bucket entries if a shorter path was already found */
        if ((size_t)g + (size_t)h != cur_f) {
            continue;
        }

        /* Goal reached: every robot has distance 0 to a shelter simultaneously */
        if (h == 0) {
            answer = (long long)g;
            break;
        }

        State curr_st = arena.states[id];
        uint32_t next_g = g + 1;

        for (int dir = 0; dir < 4; dir++) {
            State next_st = step_broadcast(&curr_st, num_robots, dir, next_walk, occ_ver, &ver_counter);
            int next_h = heuristic_cost(&next_st, num_robots, min_shelter_dist);
            if (next_h == INT_MAX) {
                continue;
            }

            uint32_t next_id = idhash_get_or_insert(&visited, &arena, &next_st, num_robots, next_g, &is_new);
            if (next_id == INVALID_ID) {
                continue;
            }

            if (!is_new && next_g >= arena.g_cost[next_id]) {
                continue;
            }
            arena.g_cost[next_id] = next_g;

            size_t next_f = (size_t)next_g + (size_t)next_h;
            if (next_f >= bucket_cap) {
                size_t new_cap = next_f + 128;
                Bucket *temp = realloc(buckets, new_cap * sizeof(Bucket));
                if (temp == NULL) {
                    goto cleanup;
                }
                memset(temp + bucket_cap, 0, (new_cap - bucket_cap) * sizeof(Bucket));
                buckets = temp;
                bucket_cap = new_cap;
            }

            bucket_push(&buckets[next_f], next_id);
        }
    }

cleanup:
    for (size_t i = 0; i < bucket_cap; i++) {
        free(buckets[i].ids);
    }
    free(buckets);
    idhash_free(&visited);
    arena_free(&arena);
    free(next_walk);
    free(min_shelter_dist);
    free(occ_ver);
    return answer;
}

/* Part 2: multiply minimum broadcast instructions across all regions */
long long solve_part2(const Region *regions, int region_count) {
    if (region_count <= 0) {
        return 0;
    }

    long long product = 1;
    for (int i = 0; i < region_count; i++) {
        product *= solve_region_part2(&regions[i]);
    }
    return product;
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    int region_count = 0;
    Region *regions = parse_regions(lines, line_count, &region_count);
    if (regions == NULL) {
        free_lines(lines, line_count);
        return 1;
    }

    long long part1 = solve_part1(regions, region_count);
    printf("Part 1: %lld\n", part1);
    fflush(stdout);

    long long part2 = solve_part2(regions, region_count);
    printf("Part 2: %lld\n", part2);

    free_regions(regions, region_count);
    free_lines(lines, line_count);
    return 0;
}
