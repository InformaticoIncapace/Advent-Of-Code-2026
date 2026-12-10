/*
 * Advent of Code 2026 - Day 9: Peaceful Parlor
 *
 * Deduces damaged PCB trace shapes on a 2D grid and computes total print time:
 * - Part 1: resolves uniquely forced traces via iterative constraint propagation.
 * - Part 2: finds the unique full repair forming a single closed loop using
 *           constraint propagation, Disjoint Set Union (DSU) sub-loop pruning,
 *           and Minimum Remaining Values (MRV) backtracking.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024

enum {
    DIR_UP    = 1,
    DIR_DOWN  = 2,
    DIR_LEFT  = 4,
    DIR_RIGHT = 8
};

typedef struct {
    int rows;
    int cols;
    int total_traces;
    void *mem;
    int *parent;
    int *comp_size;
    char *grid;
} BoardState;

/*
 * Reads all non-empty lines from a file into a dynamically allocated array of strings.
 * Stores the total line count in *out_count. Caller must free with free_lines().
 */
char **read_lines(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 16;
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
        if (len == 0) {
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

static int base_print_time(char ch) {
    switch (ch) {
        case '|': return 2;
        case '-': return 3;
        case 'F': return 5;
        case '7': return 7;
        case 'L': return 11;
        case 'J': return 13;
        default:  return 0;
    }
}

static char mask_to_tile(int mask) {
    switch (mask) {
        case DIR_UP | DIR_DOWN:    return '|';
        case DIR_LEFT | DIR_RIGHT: return '-';
        case DIR_DOWN | DIR_RIGHT: return 'F';
        case DIR_DOWN | DIR_LEFT:  return '7';
        case DIR_UP | DIR_RIGHT:   return 'L';
        case DIR_UP | DIR_LEFT:    return 'J';
        default:                   return '.';
    }
}

static int tile_to_mask(char ch) {
    switch (ch) {
        case '|': return DIR_UP | DIR_DOWN;
        case '-': return DIR_LEFT | DIR_RIGHT;
        case 'F': return DIR_DOWN | DIR_RIGHT;
        case '7': return DIR_DOWN | DIR_LEFT;
        case 'L': return DIR_UP | DIR_RIGHT;
        case 'J': return DIR_UP | DIR_LEFT;
        default:  return 0;
    }
}

static long long compute_print_time(const char *grid, int rows, int cols) {
    long long sum = 0;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int t = base_print_time(grid[r * cols + c]);
            if (t > 0) {
                sum += (long long)t * (1LL + r + 1000LL * c);
            }
        }
    }
    return sum;
}

static bool board_alloc(BoardState *st, int rows, int cols) {
    size_t n = (size_t)(rows * cols);
    size_t bytes = 2 * n * sizeof(int) + n * sizeof(char);

    st->rows = rows;
    st->cols = cols;
    st->total_traces = 0;
    st->mem = malloc(bytes);
    if (st->mem == NULL) {
        return false;
    }

    st->parent = (int *)st->mem;
    st->comp_size = st->parent + n;
    st->grid = (char *)(st->comp_size + n);
    return true;
}

static bool board_clone(BoardState *dst, const BoardState *src) {
    size_t n = (size_t)(src->rows * src->cols);
    size_t bytes = 2 * n * sizeof(int) + n * sizeof(char);

    if (!board_alloc(dst, src->rows, src->cols)) {
        return false;
    }
    dst->total_traces = src->total_traces;
    memcpy(dst->mem, src->mem, bytes);
    return true;
}

static void board_free(BoardState *st) {
    free(st->mem);
    st->mem = NULL;
}

static int dsu_find(int *parent, int x) {
    int root = x;
    while (parent[root] != root) {
        root = parent[root];
    }
    while (parent[x] != root) {
        int next = parent[x];
        parent[x] = root;
        x = next;
    }
    return root;
}

static int dsu_find_const(const int *parent, int x) {
    while (parent[x] != x) {
        x = parent[x];
    }
    return x;
}

static bool dsu_connect(BoardState *st, int idx1, int idx2) {
    int r1 = dsu_find(st->parent, idx1);
    int r2 = dsu_find(st->parent, idx2);

    if (r1 == r2) {
        return st->comp_size[r1] == st->total_traces;
    }

    st->parent[r2] = r1;
    st->comp_size[r1] += st->comp_size[r2];
    return true;
}

/* Checks if placing 'tile' at (r, c) is locally and topologically valid without mutating st */
static bool can_place_tile(const BoardState *st, int r, int c, char tile) {
    static const int dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
    static const int opp[4]  = { DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT };
    static const int dr[4]   = { -1, 1, 0, 0 };
    static const int dc[4]   = { 0, 0, -1, 1 };

    int mask = tile_to_mask(tile);
    int idx = r * st->cols + c;
    int self_root = dsu_find_const(st->parent, idx);
    int open_roots[2];
    int open_count = 0;

    for (int d = 0; d < 4; d++) {
        if ((mask & dirs[d]) == 0) {
            continue;
        }

        int nr = r + dr[d];
        int nc = c + dc[d];
        if (nr < 0 || nr >= st->rows || nc < 0 || nc >= st->cols) {
            return false;
        }

        int nidx = nr * st->cols + nc;
        char nb = st->grid[nidx];
        if (nb == '#') {
            return false;
        }

        if (nb != '.') {
            if ((tile_to_mask(nb) & opp[d]) == 0) {
                return false;
            }
        } else {
            int nroot = dsu_find_const(st->parent, nidx);
            if (nroot == self_root && st->comp_size[self_root] < st->total_traces) {
                return false;
            }
            open_roots[open_count++] = nroot;
        }
    }

    /* If connecting two open neighbors that already belong to the same chain, check full loop */
    if (open_count == 2 && open_roots[0] == open_roots[1]) {
        if (st->comp_size[open_roots[0]] + 1 < st->total_traces) {
            return false;
        }
    }

    return true;
}

/* Places 'tile' at (r, c) and updates DSU connectivity */
static bool place_tile(BoardState *st, int r, int c, char tile) {
    static const int dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
    static const int opp[4]  = { DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT };
    static const int dr[4]   = { -1, 1, 0, 0 };
    static const int dc[4]   = { 0, 0, -1, 1 };

    int mask = tile_to_mask(tile);
    int idx = r * st->cols + c;

    for (int d = 0; d < 4; d++) {
        if ((mask & dirs[d]) == 0) {
            continue;
        }

        int nr = r + dr[d];
        int nc = c + dc[d];
        if (nr < 0 || nr >= st->rows || nc < 0 || nc >= st->cols) {
            return false;
        }

        int nidx = nr * st->cols + nc;
        char nb = st->grid[nidx];
        if (nb == '#') {
            return false;
        }

        if (nb != '.') {
            if ((tile_to_mask(nb) & opp[d]) == 0) {
                return false;
            }
        } else {
            if (!dsu_connect(st, idx, nidx)) {
                return false;
            }
        }
    }

    st->grid[idx] = tile;
    return true;
}

/* Iterative fixed-point constraint propagation with sub-loop avoidance */
static bool propagate(BoardState *st) {
    static const int dirs[4] = { DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT };
    static const int opp[4]  = { DIR_DOWN, DIR_UP, DIR_RIGHT, DIR_LEFT };
    static const int dr[4]   = { -1, 1, 0, 0 };
    static const int dc[4]   = { 0, 0, -1, 1 };

    bool progress = true;
    while (progress) {
        progress = false;

        for (int r = 0; r < st->rows; r++) {
            for (int c = 0; c < st->cols; c++) {
                int idx = r * st->cols + c;
                if (st->grid[idx] != '.') {
                    continue;
                }

                int req_mask = 0;
                int forb_mask = 0;
                int req_count = 0;
                int forb_count = 0;
                int self_root = dsu_find(st->parent, idx);

                for (int d = 0; d < 4; d++) {
                    int nr = r + dr[d];
                    int nc = c + dc[d];

                    if (nr < 0 || nr >= st->rows || nc < 0 || nc >= st->cols) {
                        forb_mask |= dirs[d];
                        forb_count++;
                        continue;
                    }

                    int nidx = nr * st->cols + nc;
                    char nb = st->grid[nidx];

                    if (nb == '#') {
                        forb_mask |= dirs[d];
                        forb_count++;
                    } else if (nb != '.') {
                        if ((tile_to_mask(nb) & opp[d]) != 0) {
                            req_mask |= dirs[d];
                            req_count++;
                        } else {
                            forb_mask |= dirs[d];
                            forb_count++;
                        }
                    } else {
                        int nroot = dsu_find(st->parent, nidx);
                        if (nroot == self_root && st->comp_size[self_root] < st->total_traces) {
                            forb_mask |= dirs[d];
                            forb_count++;
                        }
                    }
                }

                if (req_count > 2 || forb_count > 2) {
                    return false;
                }

                if (req_count == 2) {
                    if (!place_tile(st, r, c, mask_to_tile(req_mask))) {
                        return false;
                    }
                    progress = true;
                } else if (forb_count == 2) {
                    if (!place_tile(st, r, c, mask_to_tile((~forb_mask) & 0xF))) {
                        return false;
                    }
                    progress = true;
                }
            }
        }
    }

    return true;
}

/* Backtracking search picking the most constrained damaged cell first (MRV) */
static bool solve_dfs(BoardState *st) {
    static const char candidates[6] = { '|', '-', 'F', '7', 'L', 'J' };

    if (!propagate(st)) {
        return false;
    }

    int best_r = -1;
    int best_c = -1;
    int best_count = 7;
    char best_opts[6] = {0};
    int first_trace = -1;

    for (int r = 0; r < st->rows; r++) {
        for (int c = 0; c < st->cols; c++) {
            int idx = r * st->cols + c;
            char ch = st->grid[idx];

            if (ch != '#' && first_trace == -1) {
                first_trace = idx;
            }
            if (ch != '.') {
                continue;
            }

            char opts[6];
            int count = 0;
            for (int k = 0; k < 6; k++) {
                if (can_place_tile(st, r, c, candidates[k])) {
                    opts[count++] = candidates[k];
                }
            }

            if (count == 0) {
                return false;
            }

            if (count < best_count) {
                best_count = count;
                best_r = r;
                best_c = c;
                memcpy(best_opts, opts, (size_t)count);
                if (best_count == 1) {
                    break;
                }
            }
        }
        if (best_count == 1) {
            break;
        }
    }

    /* Base case: all damaged traces resolved; verify single giant closed loop */
    if (best_r == -1) {
        if (first_trace == -1) {
            return true;
        }
        int root = dsu_find(st->parent, first_trace);
        return st->comp_size[root] == st->total_traces;
    }

    for (int k = 0; k < best_count; k++) {
        BoardState child;
        if (!board_clone(&child, st)) {
            return false;
        }

        if (place_tile(&child, best_r, best_c, best_opts[k]) && solve_dfs(&child)) {
            memcpy(st->grid, child.grid, (size_t)(st->rows * st->cols));
            board_free(&child);
            return true;
        }

        board_free(&child);
    }

    return false;
}

/* Part 1: deduce uniquely determined traces via local propagation */
long long solve_part1(char * const *lines, int line_count) {
    if (line_count <= 0) {
        return 0;
    }

    int rows = line_count;
    int cols = (int)strlen(lines[0]);

    char *grid = malloc((size_t)(rows * cols) * sizeof(char));
    if (grid == NULL) {
        perror("Grid allocation failed");
        return 0;
    }

    for (int r = 0; r < rows; r++) {
        memcpy(grid + r * cols, lines[r], (size_t)cols);
    }

    bool progress = true;
    while (progress) {
        progress = false;

        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (grid[r * cols + c] != '.') {
                    continue;
                }

                int req_mask = 0;
                int forb_mask = 0;
                int req_count = 0;
                int forb_count = 0;

                if (r == 0) {
                    forb_mask |= DIR_UP;
                    forb_count++;
                } else {
                    char up = grid[(r - 1) * cols + c];
                    if (up == '|' || up == 'F' || up == '7') {
                        req_mask |= DIR_UP;
                        req_count++;
                    } else if (up != '.') {
                        forb_mask |= DIR_UP;
                        forb_count++;
                    }
                }

                if (r == rows - 1) {
                    forb_mask |= DIR_DOWN;
                    forb_count++;
                } else {
                    char down = grid[(r + 1) * cols + c];
                    if (down == '|' || down == 'L' || down == 'J') {
                        req_mask |= DIR_DOWN;
                        req_count++;
                    } else if (down != '.') {
                        forb_mask |= DIR_DOWN;
                        forb_count++;
                    }
                }

                if (c == 0) {
                    forb_mask |= DIR_LEFT;
                    forb_count++;
                } else {
                    char left = grid[r * cols + (c - 1)];
                    if (left == '-' || left == 'F' || left == 'L') {
                        req_mask |= DIR_LEFT;
                        req_count++;
                    } else if (left != '.') {
                        forb_mask |= DIR_LEFT;
                        forb_count++;
                    }
                }

                if (c == cols - 1) {
                    forb_mask |= DIR_RIGHT;
                    forb_count++;
                } else {
                    char right = grid[r * cols + (c + 1)];
                    if (right == '-' || right == '7' || right == 'J') {
                        req_mask |= DIR_RIGHT;
                        req_count++;
                    } else if (right != '.') {
                        forb_mask |= DIR_RIGHT;
                        forb_count++;
                    }
                }

                if (req_count == 2) {
                    grid[r * cols + c] = mask_to_tile(req_mask);
                    progress = true;
                } else if (forb_count == 2) {
                    grid[r * cols + c] = mask_to_tile((~forb_mask) & 0xF);
                    progress = true;
                }
            }
        }
    }

    long long result = compute_print_time(grid, rows, cols);
    free(grid);
    return result;
}

/* Part 2: deduce all damaged traces to form a single closed circuit */
long long solve_part2(char * const *lines, int line_count) {
    if (line_count <= 0) {
        return 0;
    }

    int rows = line_count;
    int cols = (int)strlen(lines[0]);
    int n = rows * cols;

    BoardState st;
    if (!board_alloc(&st, rows, cols)) {
        perror("BoardState allocation failed");
        return 0;
    }

    for (int i = 0; i < n; i++) {
        st.parent[i] = i;
        st.comp_size[i] = 1;
    }

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            char ch = lines[r][c];
            if (ch == '#') {
                st.grid[r * cols + c] = '#';
            } else {
                st.grid[r * cols + c] = '.';
                st.total_traces++;
            }
        }
    }

    if ((st.total_traces % 2) != 0) {
        board_free(&st);
        return 0;
    }

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            char ch = lines[r][c];
            if (ch != '#' && ch != '.') {
                if (!place_tile(&st, r, c, ch)) {
                    board_free(&st);
                    return 0;
                }
            }
        }
    }

    long long result = 0;
    if (solve_dfs(&st)) {
        result = compute_print_time(st.grid, rows, cols);
    }

    board_free(&st);
    return result;
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    long long part1 = solve_part1(lines, line_count);
    long long part2 = solve_part2(lines, line_count);

    printf("Part 1: %lld\n", part1);
    printf("Part 2: %lld\n", part2);

    free_lines(lines, line_count);
    return 0;
}
