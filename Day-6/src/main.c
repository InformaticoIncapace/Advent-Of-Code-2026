/*
 * Advent of Code 2026 - Day 6: Obscured Airfield
 *
 * Reconstructs a square grid of airfield lights from an undirected wire list:
 * - Part 1: finds the ID of the light at the exact center of the grid.
 * - Part 2: aligns the reconstructed grid to real-world coordinates using three
 *           reference lights (1, 2, 3) and finds the coordinates of light 2026.
 */

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024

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
    char **lines = malloc(capacity * sizeof(char *));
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
            char **temp = realloc(lines, capacity * sizeof(char *));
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

/* Scans all lines to find the highest numeric light ID present in the input */
int find_max_light_id(char * const *lines, int line_count) {
    int max_id = 0;
    for (int i = 0; i < line_count; i++) {
        const char *p = lines[i];
        while (*p != '\0') {
            if (isdigit((unsigned char)*p)) {
                char *end = NULL;
                int val = (int)strtol(p, &end, 10);
                if (val > max_id) {
                    max_id = val;
                }
                p = end;
            } else {
                p++;
            }
        }
    }
    return max_id;
}

/* Returns the dense 0-based index for a light ID in O(1) time, registering it if new */
int get_or_add_light(int id, int *id_to_idx, int **ids, int (**neighbors)[4], int **degree,
                     int *num_lights, int *capacity) {
    if (id_to_idx[id] != -1) {
        return id_to_idx[id];
    }

    if (*num_lights == *capacity) {
        int new_cap = (*capacity) * 2;
        int *new_ids = realloc(*ids, new_cap * sizeof(int));
        int (*new_neighbors)[4] = realloc(*neighbors, new_cap * sizeof(*new_neighbors));
        int *new_degree = realloc(*degree, new_cap * sizeof(int));
        if (new_ids == NULL || new_neighbors == NULL || new_degree == NULL) {
            perror("Graph reallocation failed");
            exit(1);
        }
        memset(new_degree + *capacity, 0, (*capacity) * sizeof(int));
        *ids = new_ids;
        *neighbors = new_neighbors;
        *degree = new_degree;
        *capacity = new_cap;
    }

    int idx = (*num_lights)++;
    id_to_idx[id] = idx;
    (*ids)[idx] = id;
    (*degree)[idx] = 0;
    return idx;
}

/* Adds an undirected wire between u and v if not already recorded */
void add_edge(int (*neighbors)[4], int *degree, int u, int v) {
    for (int i = 0; i < degree[u]; i++) {
        if (neighbors[u][i] == v) {
            return;
        }
    }
    neighbors[u][degree[u]++] = v;
    neighbors[v][degree[v]++] = u;
}

/*
 * Parses the wire manual once and unfolds the lights into a side x side grid.
 * Populates *out_grid (mapping (r * side + c) -> real light ID) and *out_side.
 * Caller must free *out_grid. Returns true on success.
 */
bool build_light_grid(char * const *lines, int line_count, int **out_grid, int *out_side) {
    int max_id = find_max_light_id(lines, line_count);
    int *id_to_idx = malloc((max_id + 1) * sizeof(int));
    if (id_to_idx == NULL) {
        perror("Lookup table allocation failed");
        return false;
    }
    for (int i = 0; i <= max_id; i++) {
        id_to_idx[i] = -1;
    }

    int capacity = 64;
    int num_lights = 0;
    int *ids = malloc(capacity * sizeof(int));
    int (*neighbors)[4] = malloc(capacity * sizeof(*neighbors));
    int *degree = calloc(capacity, sizeof(int));
    if (ids == NULL || neighbors == NULL || degree == NULL) {
        perror("Graph allocation failed");
        free(id_to_idx);
        free(ids);
        free(neighbors);
        free(degree);
        return false;
    }

    /* Parse all "u-v1,v2,..." connections */
    for (int i = 0; i < line_count; i++) {
        char *dash = strchr(lines[i], '-');
        if (dash == NULL) {
            continue;
        }

        int left_id = (int)strtol(lines[i], NULL, 10);
        int u = get_or_add_light(left_id, id_to_idx, &ids, &neighbors, &degree,
                                 &num_lights, &capacity);

        char *ptr = dash + 1;
        while (ptr != NULL) {
            int right_id = (int)strtol(ptr, NULL, 10);
            int v = get_or_add_light(right_id, id_to_idx, &ids, &neighbors, &degree,
                                     &num_lights, &capacity);
            add_edge(neighbors, degree, u, v);

            char *comma = strchr(ptr, ',');
            if (comma == NULL) {
                break;
            }
            ptr = comma + 1;
        }
    }

    /* Compute side length N where N * N == num_lights */
    int side = 0;
    for (int s = 1; s * s <= num_lights; s++) {
        if (s * s == num_lights) {
            side = s;
            break;
        }
    }

    int *grid = malloc(side * side * sizeof(int));
    bool *placed = calloc(num_lights, sizeof(bool));
    if (grid == NULL || placed == NULL) {
        perror("Grid allocation failed");
        free(id_to_idx);
        free(ids);
        free(neighbors);
        free(degree);
        free(grid);
        free(placed);
        return false;
    }

    /* Pick any corner (degree 2) as (0, 0) and place its two orthogonal neighbors */
    int corner = 0;
    for (int i = 0; i < num_lights; i++) {
        if (degree[i] == 2) {
            corner = i;
            break;
        }
    }

    int n1 = neighbors[corner][0];
    int n2 = neighbors[corner][1];

    grid[0 * side + 0] = corner;
    placed[corner] = true;

    grid[0 * side + 1] = n1;
    placed[n1] = true;

    grid[1 * side + 0] = n2;
    placed[n2] = true;

    /* Fill top border (row 0, columns 2 .. side - 1) */
    for (int c = 1; c < side - 1; c++) {
        int curr = grid[0 * side + c];
        for (int j = 0; j < degree[curr]; j++) {
            int next = neighbors[curr][j];
            if (!placed[next] && degree[next] < 4) {
                grid[0 * side + (c + 1)] = next;
                placed[next] = true;
                break;
            }
        }
    }

    /* Fill left border (column 0, rows 2 .. side - 1) */
    for (int r = 1; r < side - 1; r++) {
        int curr = grid[r * side + 0];
        for (int j = 0; j < degree[curr]; j++) {
            int next = neighbors[curr][j];
            if (!placed[next] && degree[next] < 4) {
                grid[(r + 1) * side + 0] = next;
                placed[next] = true;
                break;
            }
        }
    }

    /* Fill interior cells (r, c) by finding the common unplaced neighbor of (r-1, c) and (r, c-1) */
    for (int r = 1; r < side; r++) {
        for (int c = 1; c < side; c++) {
            int up = grid[(r - 1) * side + c];
            int left = grid[r * side + (c - 1)];

            for (int j = 0; j < degree[up]; j++) {
                int cand = neighbors[up][j];
                if (placed[cand]) {
                    continue;
                }
                for (int k = 0; k < degree[left]; k++) {
                    if (neighbors[left][k] == cand) {
                        grid[r * side + c] = cand;
                        placed[cand] = true;
                        break;
                    }
                }
                if (placed[cand]) {
                    break;
                }
            }
        }
    }

    /* Convert internal indices in grid to real light IDs */
    for (int i = 0; i < side * side; i++) {
        grid[i] = ids[grid[i]];
    }

    free(id_to_idx);
    free(ids);
    free(neighbors);
    free(degree);
    free(placed);

    *out_grid = grid;
    *out_side = side;
    return true;
}

/* Part 1: return the ID of the light at the exact center of the grid */
long long solve_part1(const int *grid, int side) {
    int center = side / 2;
    return grid[center * side + center];
}

/* Part 2: align the grid using reference lights 1, 2, 3 and find coordinates of light 2026 */
void solve_part2(const int *grid, int side, long long *out_x, long long *out_y) {
    /* Reference coordinates from the puzzle instructions */
    const int ref_ids[3] = {1, 2, 3};
    const long long ref_x[3] = {47, 29, 56};
    const long long ref_y[3] = {30, 59, 35};
    const int target_id = 2026;

    int ref_r[3] = {0};
    int ref_c[3] = {0};
    int target_r = 0;
    int target_c = 0;

    /* Locate the canonical (r, c) positions of lights 1, 2, 3, and 2026 in one scan */
    for (int r = 0; r < side; r++) {
        for (int c = 0; c < side; c++) {
            int id = grid[r * side + c];
            for (int k = 0; k < 3; k++) {
                if (id == ref_ids[k]) {
                    ref_r[k] = r;
                    ref_c[k] = c;
                }
            }
            if (id == target_id) {
                target_r = r;
                target_c = c;
            }
        }
    }

    /* Solve the 2x2 affine basis vectors (u, v) via Cramer's rule */
    long long dr2 = ref_r[1] - ref_r[0];
    long long dc2 = ref_c[1] - ref_c[0];
    long long dr3 = ref_r[2] - ref_r[0];
    long long dc3 = ref_c[2] - ref_c[0];

    long long dx2 = ref_x[1] - ref_x[0];
    long long dy2 = ref_y[1] - ref_y[0];
    long long dx3 = ref_x[2] - ref_x[0];
    long long dy3 = ref_y[2] - ref_y[0];

    long long det = dr2 * dc3 - dc2 * dr3;
    long long num_ux = dx2 * dc3 - dc2 * dx3;
    long long num_vx = dr2 * dx3 - dx2 * dr3;
    long long num_uy = dy2 * dc3 - dc2 * dy3;
    long long num_vy = dr2 * dy3 - dy2 * dr3;

    long long dr_t = target_r - ref_r[0];
    long long dc_t = target_c - ref_c[0];

    *out_x = ref_x[0] + (dr_t * num_ux + dc_t * num_vx) / det;
    *out_y = ref_y[0] + (dr_t * num_uy + dc_t * num_vy) / det;
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    int *grid = NULL;
    int side = 0;
    if (!build_light_grid(lines, line_count, &grid, &side)) {
        free_lines(lines, line_count);
        return 1;
    }

    long long part2_x = 0;
    long long part2_y = 0;
    solve_part2(grid, side, &part2_x, &part2_y);

    printf("Part 1: %lld\n", solve_part1(grid, side));
    printf("Part 2: %lld,%lld\n", part2_x, part2_y);

    free(grid);
    free_lines(lines, line_count);
    return 0;
}
