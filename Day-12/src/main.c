/*
 * Advent of Code 2026 - Day 12: Unfathomable Workshop
 *
 * Computes the shortest path across a recursively expanded warpspace workshop:
 * - Part 1: performs hierarchical graph renormalization across 8 recursive
 *           expansions of room 'T' (level 9 overall). At each level, rooms
 *           maintain outer boundary ports strictly sorted by (side, offset),
 *           stitch adjacent sub-rooms via a linear two-pointer scan, compute
 *           all-pairs boundary distances using binary-heap Dijkstra on a sparse
 *           adjacency list, and prune dead-end ports.
 * - Part 2: final celebratory star awarded upon collecting all 23 prior stars.
 */

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 256
#define MAX_ROOMS 128
#define EXPANSIONS_PART1 8
#define INF_DIST (INT64_MAX / 4)

enum {
    SIDE_NORTH = 0,
    SIDE_SOUTH = 1,
    SIDE_WEST  = 2,
    SIDE_EAST  = 3
};

/* Blueprint of a single room type in both recursive and mundane modes */
typedef struct {
    char name;
    int size;
    char *recursive_grid; /* size * size room characters */
    char *mundane_grid;   /* size * size '#' or '.' tiles */
} RoomBlueprint;

/* Single doorway opening along one outer wall of a room at a given level */
typedef struct {
    int side;
    int64_t offset;
} BoundaryPort;

/*
 * Compressed boundary-port shortest-path representation of a room at level L.
 * Ports are invariant-sorted by (side, offset) for linear neighbor stitching.
 */
typedef struct {
    int port_count;
    int port_cap;
    BoundaryPort *ports;
    int64_t *dist; /* port_count * port_count all-pairs shortest distances */
} RoomLevelModel;

/* Binary min-heap entry for sparse Dijkstra */
typedef struct {
    int64_t dist;
    int vertex;
} HeapNode;

/*
 * Reads all non-empty lines from a file into a dynamically allocated array.
 * Stores total line count in *out_count. Caller must free with free_lines().
 */
static char **read_lines(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening input file");
        return NULL;
    }

    int capacity = 128;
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
        if (buffer[0] == '\0') {
            continue;
        }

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

        size_t len = strlen(buffer);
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
static void free_lines(char **lines, int count) {
    if (lines == NULL) {
        return;
    }
    for (int i = 0; i < count; i++) {
        free(lines[i]);
    }
    free(lines);
}

/* Parses room definitions from non-empty input lines */
static RoomBlueprint *parse_blueprints(
    char * const *lines,
    int line_count,
    int *out_room_count,
    int char_to_id[256]
) {
    for (int i = 0; i < 256; i++) {
        char_to_id[i] = -1;
    }

    if (line_count <= 0) {
        return NULL;
    }

    RoomBlueprint *rooms = calloc(MAX_ROOMS, sizeof(RoomBlueprint));
    if (rooms == NULL) {
        perror("RoomBlueprint allocation failed");
        return NULL;
    }

    int count = 0;
    int idx = 0;

    while (idx < line_count) {
        const char *hdr = lines[idx];
        if (strncmp(hdr, "Room \"", 6) != 0 || strlen(hdr) < 9 || hdr[7] != '"') {
            fprintf(stderr, "Unexpected header at line %d: %s\n", idx + 1, hdr);
            goto fail;
        }
        if (count >= MAX_ROOMS) {
            fprintf(stderr, "Exceeded MAX_ROOMS (%d)\n", MAX_ROOMS);
            goto fail;
        }

        char room_name = hdr[6];
        idx++;

        if (idx >= line_count) {
            fprintf(stderr, "Truncated room definition for '%c'\n", room_name);
            goto fail;
        }

        int k = (int)strlen(lines[idx]);
        if (idx + 2 * k > line_count) {
            fprintf(stderr, "Insufficient grid rows for room '%c'\n", room_name);
            goto fail;
        }

        rooms[count].name = room_name;
        rooms[count].size = k;
        rooms[count].recursive_grid = malloc((size_t)(k * k) * sizeof(char));
        rooms[count].mundane_grid = malloc((size_t)(k * k) * sizeof(char));
        if (rooms[count].recursive_grid == NULL || rooms[count].mundane_grid == NULL) {
            perror("Room grid allocation failed");
            goto fail;
        }

        for (int r = 0; r < k; r++) {
            memcpy(rooms[count].recursive_grid + r * k, lines[idx + r], (size_t)k);
        }
        idx += k;

        for (int r = 0; r < k; r++) {
            memcpy(rooms[count].mundane_grid + r * k, lines[idx + r], (size_t)k);
        }
        idx += k;

        char_to_id[(unsigned char)room_name] = count;
        count++;
    }

    *out_room_count = count;
    return rooms;

fail:
    for (int i = 0; i <= count && i < MAX_ROOMS; i++) {
        free(rooms[i].recursive_grid);
        free(rooms[i].mundane_grid);
    }
    free(rooms);
    return NULL;
}

static void free_blueprints(RoomBlueprint *rooms, int room_count) {
    if (rooms == NULL) {
        return;
    }
    for (int i = 0; i < room_count; i++) {
        free(rooms[i].recursive_grid);
        free(rooms[i].mundane_grid);
    }
    free(rooms);
}

static void free_models(RoomLevelModel *models, int room_count) {
    if (models == NULL) {
        return;
    }
    for (int i = 0; i < room_count; i++) {
        free(models[i].ports);
        free(models[i].dist);
    }
    free(models);
}

static bool model_add_port(RoomLevelModel *m, int side, int64_t offset) {
    if (m->port_count == m->port_cap) {
        int new_cap = (m->port_cap == 0) ? 8 : (m->port_cap * 2);
        BoundaryPort *temp = realloc(m->ports, (size_t)new_cap * sizeof(BoundaryPort));
        if (temp == NULL) {
            return false;
        }
        m->ports = temp;
        m->port_cap = new_cap;
    }
    m->ports[m->port_count].side = side;
    m->ports[m->port_count].offset = offset;
    m->port_count++;
    return true;
}

/* Builds level-0 (mundane mode) all-pairs boundary port distances for all rooms */
static RoomLevelModel *build_base_models(const RoomBlueprint *rooms, int room_count) {
    static const int dr[4] = { -1, 1, 0, 0 };
    static const int dc[4] = { 0, 0, -1, 1 };

    RoomLevelModel *models = calloc((size_t)room_count, sizeof(RoomLevelModel));
    if (models == NULL) {
        return NULL;
    }

    for (int rid = 0; rid < room_count; rid++) {
        int k = rooms[rid].size;
        const char *grid = rooms[rid].mundane_grid;
        RoomLevelModel *m = &models[rid];

        int *port_cells = malloc((size_t)(4 * k) * sizeof(int));
        if (port_cells == NULL) {
            free_models(models, room_count);
            return NULL;
        }
        int pcount = 0;

        /* Collect ports in canonical (SIDE_NORTH, SIDE_SOUTH, SIDE_WEST, SIDE_EAST) order */
        for (int c = 0; c < k; c++) {
            if (grid[0 * k + c] == '.') {
                model_add_port(m, SIDE_NORTH, c);
                port_cells[pcount++] = 0 * k + c;
            }
        }
        for (int c = 0; c < k; c++) {
            if (grid[(k - 1) * k + c] == '.') {
                model_add_port(m, SIDE_SOUTH, c);
                port_cells[pcount++] = (k - 1) * k + c;
            }
        }
        for (int r = 0; r < k; r++) {
            if (grid[r * k + 0] == '.') {
                model_add_port(m, SIDE_WEST, r);
                port_cells[pcount++] = r * k + 0;
            }
        }
        for (int r = 0; r < k; r++) {
            if (grid[r * k + (k - 1)] == '.') {
                model_add_port(m, SIDE_EAST, r);
                port_cells[pcount++] = r * k + (k - 1);
            }
        }

        m->dist = malloc((size_t)(pcount * pcount) * sizeof(int64_t));
        int *bfs_dist = malloc((size_t)(k * k) * sizeof(int));
        int *queue = malloc((size_t)(k * k) * sizeof(int));
        if (!m->dist || !bfs_dist || !queue) {
            free(port_cells);
            free(bfs_dist);
            free(queue);
            free_models(models, room_count);
            return NULL;
        }

        for (int i = 0; i < pcount; i++) {
            memset(bfs_dist, -1, (size_t)(k * k) * sizeof(int));

            int head = 0;
            int tail = 0;
            int start = port_cells[i];
            bfs_dist[start] = 0;
            queue[tail++] = start;

            while (head < tail) {
                int curr = queue[head++];
                int r = curr / k;
                int c = curr % k;
                int nd = bfs_dist[curr] + 1;

                for (int d = 0; d < 4; d++) {
                    int nr = r + dr[d];
                    int nc = c + dc[d];
                    if (nr < 0 || nr >= k || nc < 0 || nc >= k) {
                        continue;
                    }
                    int nidx = nr * k + nc;
                    if (grid[nidx] == '.' && bfs_dist[nidx] == -1) {
                        bfs_dist[nidx] = nd;
                        queue[tail++] = nidx;
                    }
                }
            }

            for (int j = 0; j < pcount; j++) {
                int d = bfs_dist[port_cells[j]];
                m->dist[i * pcount + j] = (d < 0) ? INF_DIST : (int64_t)d;
            }
        }

        free(port_cells);
        free(bfs_dist);
        free(queue);
    }

    return models;
}

static inline void heap_push(HeapNode *heap, int *heap_size, int64_t dist, int vertex) {
    int idx = (*heap_size)++;
    while (idx > 0) {
        int parent = (idx - 1) >> 1;
        if (heap[parent].dist <= dist) {
            break;
        }
        heap[idx] = heap[parent];
        idx = parent;
    }
    heap[idx].dist = dist;
    heap[idx].vertex = vertex;
}

static inline HeapNode heap_pop(HeapNode *heap, int *heap_size) {
    HeapNode top = heap[0];
    int n = --(*heap_size);
    if (n > 0) {
        HeapNode last = heap[n];
        int idx = 0;
        while (true) {
            int left = (idx << 1) + 1;
            if (left >= n) {
                break;
            }
            int right = left + 1;
            int smallest = (right < n && heap[right].dist < heap[left].dist) ? right : left;
            if (last.dist <= heap[smallest].dist) {
                break;
            }
            heap[idx] = heap[smallest];
            idx = smallest;
        }
        heap[idx] = last;
    }
    return top;
}

/* Finds the contiguous range [start, end) of ports belonging to a given side */
static inline void get_side_range(const RoomLevelModel *m, int side, int *out_start, int *out_end) {
    int i = 0;
    while (i < m->port_count && m->ports[i].side < side) {
        i++;
    }
    *out_start = i;
    while (i < m->port_count && m->ports[i].side == side) {
        i++;
    }
    *out_end = i;
}

/* Advances all room models from level L-1 to level L via sparse Dijkstra renormalization */
static RoomLevelModel *step_renormalization(
    const RoomBlueprint *rooms,
    int room_count,
    const int char_to_id[256],
    const RoomLevelModel *prev,
    int64_t prev_side_len
) {
    RoomLevelModel *next = calloc((size_t)room_count, sizeof(RoomLevelModel));
    if (next == NULL) {
        return NULL;
    }

    for (int rid = 0; rid < room_count; rid++) {
        int k = rooms[rid].size;
        const char *tgrid = rooms[rid].recursive_grid;

        int *cell_base = malloc((size_t)(k * k) * sizeof(int));
        int *cell_sub_id = malloc((size_t)(k * k) * sizeof(int));
        if (cell_base == NULL || cell_sub_id == NULL) {
            free(cell_base);
            free(cell_sub_id);
            free_models(next, room_count);
            return NULL;
        }

        int total_v = 0;
        size_t max_edges = 0;
        for (int gr = 0; gr < k; gr++) {
            for (int gc = 0; gc < k; gc++) {
                int idx = gr * k + gc;
                int sid = char_to_id[(unsigned char)tgrid[idx]];
                int pc = prev[sid].port_count;
                cell_sub_id[idx] = sid;
                cell_base[idx] = total_v;
                total_v += pc;
                max_edges += (size_t)pc * (size_t)pc + (size_t)pc;
            }
        }

        if (total_v == 0) {
            free(cell_base);
            free(cell_sub_id);
            continue;
        }

        /* Collect outer boundary ports in canonical (side, offset) order without sorting */
        RoomLevelModel raw = { 0 };
        int *raw_v = malloc((size_t)total_v * sizeof(int));
        if (raw_v == NULL) {
            free(cell_base);
            free(cell_sub_id);
            free_models(next, room_count);
            return NULL;
        }

        /* North: gr = 0, gc = 0 .. k-1 */
        for (int gc = 0; gc < k; gc++) {
            int idx = 0 * k + gc;
            const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
            int base = cell_base[idx];
            int s0, s1;
            get_side_range(sm, SIDE_NORTH, &s0, &s1);
            for (int p = s0; p < s1; p++) {
                raw_v[raw.port_count] = base + p;
                model_add_port(&raw, SIDE_NORTH, (int64_t)gc * prev_side_len + sm->ports[p].offset);
            }
        }
        /* South: gr = k-1, gc = 0 .. k-1 */
        for (int gc = 0; gc < k; gc++) {
            int idx = (k - 1) * k + gc;
            const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
            int base = cell_base[idx];
            int s0, s1;
            get_side_range(sm, SIDE_SOUTH, &s0, &s1);
            for (int p = s0; p < s1; p++) {
                raw_v[raw.port_count] = base + p;
                model_add_port(&raw, SIDE_SOUTH, (int64_t)gc * prev_side_len + sm->ports[p].offset);
            }
        }
        /* West: gc = 0, gr = 0 .. k-1 */
        for (int gr = 0; gr < k; gr++) {
            int idx = gr * k + 0;
            const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
            int base = cell_base[idx];
            int s0, s1;
            get_side_range(sm, SIDE_WEST, &s0, &s1);
            for (int p = s0; p < s1; p++) {
                raw_v[raw.port_count] = base + p;
                model_add_port(&raw, SIDE_WEST, (int64_t)gr * prev_side_len + sm->ports[p].offset);
            }
        }
        /* East: gc = k-1, gr = 0 .. k-1 */
        for (int gr = 0; gr < k; gr++) {
            int idx = gr * k + (k - 1);
            const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
            int base = cell_base[idx];
            int s0, s1;
            get_side_range(sm, SIDE_EAST, &s0, &s1);
            for (int p = s0; p < s1; p++) {
                raw_v[raw.port_count] = base + p;
                model_add_port(&raw, SIDE_EAST, (int64_t)gr * prev_side_len + sm->ports[p].offset);
            }
        }

        int rc = raw.port_count;
        if (rc == 0) {
            free(raw.ports);
            free(raw_v);
            free(cell_base);
            free(cell_sub_id);
            continue;
        }

        /* Build sparse CSR-style adjacency list over total_v internal sub-room ports */
        int *head = malloc((size_t)total_v * sizeof(int));
        int *to = malloc(max_edges * sizeof(int));
        int64_t *weight = malloc(max_edges * sizeof(int64_t));
        int *next_edge = malloc(max_edges * sizeof(int));
        if (!head || !to || !weight || !next_edge) {
            free(head);
            free(to);
            free(weight);
            free(next_edge);
            free(raw.ports);
            free(raw_v);
            free(cell_base);
            free(cell_sub_id);
            free_models(next, room_count);
            return NULL;
        }

        memset(head, -1, (size_t)total_v * sizeof(int));
        int edge_count = 0;

        /* Internal sub-room traversal edges */
        for (int idx = 0; idx < k * k; idx++) {
            const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
            int base = cell_base[idx];
            int pc = sm->port_count;

            for (int p = 0; p < pc; p++) {
                int u = base + p;
                for (int q = 0; q < pc; q++) {
                    if (p == q) {
                        continue;
                    }
                    int64_t d = sm->dist[p * pc + q];
                    if (d < INF_DIST) {
                        to[edge_count] = base + q;
                        weight[edge_count] = d;
                        next_edge[edge_count] = head[u];
                        head[u] = edge_count++;
                    }
                }
            }
        }

        /* Linear two-pointer doorway stitching between adjacent sub-rooms */
        for (int gr = 0; gr < k; gr++) {
            for (int gc = 0; gc < k; gc++) {
                int idx = gr * k + gc;
                const RoomLevelModel *sm = &prev[cell_sub_id[idx]];
                int base = cell_base[idx];

                if (gc + 1 < k) {
                    int ridx = gr * k + (gc + 1);
                    const RoomLevelModel *rsm = &prev[cell_sub_id[ridx]];
                    int rbase = cell_base[ridx];

                    int p, p_end, q, q_end;
                    get_side_range(sm, SIDE_EAST, &p, &p_end);
                    get_side_range(rsm, SIDE_WEST, &q, &q_end);

                    while (p < p_end && q < q_end) {
                        if (sm->ports[p].offset < rsm->ports[q].offset) {
                            p++;
                        } else if (sm->ports[p].offset > rsm->ports[q].offset) {
                            q++;
                        } else {
                            int u = base + p;
                            int v = rbase + q;
                            to[edge_count] = v;
                            weight[edge_count] = 1;
                            next_edge[edge_count] = head[u];
                            head[u] = edge_count++;

                            to[edge_count] = u;
                            weight[edge_count] = 1;
                            next_edge[edge_count] = head[v];
                            head[v] = edge_count++;
                            p++;
                            q++;
                        }
                    }
                }

                if (gr + 1 < k) {
                    int didx = (gr + 1) * k + gc;
                    const RoomLevelModel *dsm = &prev[cell_sub_id[didx]];
                    int dbase = cell_base[didx];

                    int p, p_end, q, q_end;
                    get_side_range(sm, SIDE_SOUTH, &p, &p_end);
                    get_side_range(dsm, SIDE_NORTH, &q, &q_end);

                    while (p < p_end && q < q_end) {
                        if (sm->ports[p].offset < dsm->ports[q].offset) {
                            p++;
                        } else if (sm->ports[p].offset > dsm->ports[q].offset) {
                            q++;
                        } else {
                            int u = base + p;
                            int v = dbase + q;
                            to[edge_count] = v;
                            weight[edge_count] = 1;
                            next_edge[edge_count] = head[u];
                            head[u] = edge_count++;

                            to[edge_count] = u;
                            weight[edge_count] = 1;
                            next_edge[edge_count] = head[v];
                            head[v] = edge_count++;
                            p++;
                            q++;
                        }
                    }
                }
            }
        }

        /* Run binary-heap Dijkstra from each outer boundary port */
        int64_t *raw_dist = malloc((size_t)(rc * rc) * sizeof(int64_t));
        int64_t *d_arr = malloc((size_t)total_v * sizeof(int64_t));
        HeapNode *heap = malloc((max_edges + (size_t)total_v) * sizeof(HeapNode));
        bool *keep = calloc((size_t)rc, sizeof(bool));

        if (!raw_dist || !d_arr || !heap || !keep) {
            free(raw_dist);
            free(d_arr);
            free(heap);
            free(keep);
            free(head);
            free(to);
            free(weight);
            free(next_edge);
            free(raw.ports);
            free(raw_v);
            free(cell_base);
            free(cell_sub_id);
            free_models(next, room_count);
            return NULL;
        }

        for (int s = 0; s < rc; s++) {
            for (int v = 0; v < total_v; v++) {
                d_arr[v] = INF_DIST;
            }

            int heap_size = 0;
            int start_v = raw_v[s];
            d_arr[start_v] = 0;
            heap_push(heap, &heap_size, 0, start_v);

            while (heap_size > 0) {
                HeapNode cur = heap_pop(heap, &heap_size);
                if (cur.dist > d_arr[cur.vertex]) {
                    continue;
                }

                for (int e = head[cur.vertex]; e != -1; e = next_edge[e]) {
                    int nxt = to[e];
                    int64_t nd = cur.dist + weight[e];
                    if (nd < d_arr[nxt]) {
                        d_arr[nxt] = nd;
                        heap_push(heap, &heap_size, nd, nxt);
                    }
                }
            }

            for (int t = 0; t < rc; t++) {
                int64_t d = d_arr[raw_v[t]];
                raw_dist[s * rc + t] = d;
                if (s != t && d < INF_DIST) {
                    keep[s] = true;
                    keep[t] = true;
                }
            }
        }

        /* Retain only non-dead-end outer boundary ports (preserving sorted order) */
        int *old_to_new = malloc((size_t)rc * sizeof(int));
        int kept_count = 0;
        for (int i = 0; i < rc; i++) {
            if (keep[i]) {
                old_to_new[i] = kept_count++;
                model_add_port(&next[rid], raw.ports[i].side, raw.ports[i].offset);
            } else {
                old_to_new[i] = -1;
            }
        }

        if (kept_count > 0) {
            next[rid].dist = malloc((size_t)(kept_count * kept_count) * sizeof(int64_t));
            if (next[rid].dist == NULL) {
                free(old_to_new);
                free(raw_dist);
                free(d_arr);
                free(heap);
                free(keep);
                free(head);
                free(to);
                free(weight);
                free(next_edge);
                free(raw.ports);
                free(raw_v);
                free(cell_base);
                free(cell_sub_id);
                free_models(next, room_count);
                return NULL;
            }

            for (int i = 0; i < rc; i++) {
                if (!keep[i]) {
                    continue;
                }
                int ni = old_to_new[i];
                for (int j = 0; j < rc; j++) {
                    if (!keep[j]) {
                        continue;
                    }
                    int nj = old_to_new[j];
                    next[rid].dist[ni * kept_count + nj] = raw_dist[i * rc + j];
                }
            }
        }

        free(old_to_new);
        free(raw_dist);
        free(d_arr);
        free(heap);
        free(keep);
        free(head);
        free(to);
        free(weight);
        free(next_edge);
        free(raw.ports);
        free(raw_v);
        free(cell_base);
        free(cell_sub_id);
    }

    return next;
}

/* Part 1: minimum steps from leftmost column to rightmost column after 8 expansions of 'T' */
static int64_t solve_part1(
    const RoomBlueprint *rooms,
    int room_count,
    const int char_to_id[256]
) {
    int root_id = char_to_id[(unsigned char)'T'];
    if (root_id < 0) {
        fprintf(stderr, "Room 'T' not found in schematic\n");
        return 0;
    }

    RoomLevelModel *curr = build_base_models(rooms, room_count);
    if (curr == NULL) {
        return 0;
    }

    int64_t side_len = rooms[root_id].size;

    /* 0 expansions = level 1 (25x25); 8 expansions = level 9 (5^10 x 5^10) */
    for (int level = 1; level <= EXPANSIONS_PART1 + 1; level++) {
        RoomLevelModel *next = step_renormalization(rooms, room_count, char_to_id, curr, side_len);
        free_models(curr, room_count);
        if (next == NULL) {
            return 0;
        }
        curr = next;
        side_len *= (int64_t)rooms[root_id].size;
    }

    const RoomLevelModel *top = &curr[root_id];
    int w0, w1, e0, e1;
    get_side_range(top, SIDE_WEST, &w0, &w1);
    get_side_range(top, SIDE_EAST, &e0, &e1);

    int pc = top->port_count;
    int64_t best = INF_DIST;
    for (int i = w0; i < w1; i++) {
        for (int j = e0; j < e1; j++) {
            int64_t d = top->dist[i * pc + j];
            if (d < best) {
                best = d;
            }
        }
    }

    free_models(curr, room_count);
    return (best == INF_DIST) ? 0 : best;
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    int char_to_id[256];
    int room_count = 0;
    RoomBlueprint *rooms = parse_blueprints(lines, line_count, &room_count, char_to_id);
    free_lines(lines, line_count);
    if (rooms == NULL) {
        return 1;
    }

    int64_t part1 = solve_part1(rooms, room_count, char_to_id);
    printf("Part 1: %" PRId64 "\n", part1);
    printf("Part 2: All 24 stars collected!\n");

    free_blueprints(rooms, room_count);
    return 0;
}
