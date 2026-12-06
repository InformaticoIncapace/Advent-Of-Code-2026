/*
 * Advent of Code 2026 - Day 3: Foggy Forest
 *
 * Analyzes a 2D forest map ('.' = ground, '#' = tree) to detect square formations:
 * - Part 1: counts grid-aligned squares with trees ('#') at all four corners.
 * - Part 2: counts all squares (including rotated ones) with trees ('#') at all four corners.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024

/*
 * Reads a 2D character grid from a file into a single contiguous 1D buffer
 * (indexed via row * cols + col) for cache-friendly random access.
 * Caller must free the returned pointer.
 */
char *read_flat_grid(const char *filename, int *out_rows, int *out_cols) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int row_capacity = 32;
    int rows = 0;
    int cols = 0;
    char *grid = NULL;

    char buffer[MAX_LINE_LEN];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        buffer[strcspn(buffer, "\r\n")] = '\0';

        int len = (int)strlen(buffer);
        if (len == 0) {
            continue;
        }

        if (rows == 0) {
            cols = len;
            grid = malloc((size_t)row_capacity * cols * sizeof(char));
            if (grid == NULL) {
                perror("Initial grid allocation failed");
                fclose(file);
                return NULL;
            }
        } else if (rows == row_capacity) {
            row_capacity *= 2;
            char *temp = realloc(grid, (size_t)row_capacity * cols * sizeof(char));
            if (temp == NULL) {
                perror("Grid reallocation failed");
                free(grid);
                fclose(file);
                return NULL;
            }
            grid = temp;
        }

        memcpy(grid + (size_t)rows * cols, buffer, (size_t)cols);
        rows++;
    }

    fclose(file);
    *out_rows = rows;
    *out_cols = cols;
    return grid;
}

/*
 * Part 1: counts all axis-aligned squares with '#' at all 4 corners.
 * Anchors each square at its top-left vertex (row, col) and tests valid side lengths.
 */
long long solve_part1(const char *grid, int rows, int cols) {
    long long count = 0;

    for (int row = 0; row < rows - 1; row++) {
        const char *top_row = grid + (size_t)row * cols;

        for (int col = 0; col < cols - 1; col++) {
            if (top_row[col] != '#') {
                continue;
            }

            int max_side = rows - 1 - row;
            if (cols - 1 - col < max_side) {
                max_side = cols - 1 - col;
            }

            for (int side = 1; side <= max_side; side++) {
                const char *bot_row = grid + (size_t)(row + side) * cols;
                if (top_row[col + side] == '#' &&
                    bot_row[col] == '#' &&
                    bot_row[col + side] == '#') {
                    count++;
                }
            }
        }
    }

    return count;
}

/*
 * Part 2: counts all squares (axis-aligned and rotated) with '#' at all 4 corners.
 * Anchors each square at its topmost vertex A(row, col) with side vector (dr, dc)
 * where dr >= 0 and dc > 0, tightening loop bounds so all 4 vertices stay strictly
 * inside the grid without inner bounds checks.
 */
long long solve_part2(const char *grid, int rows, int cols) {
    long long count = 0;

    for (int row = 0; row < rows; row++) {
        const char *row_a = grid + (size_t)row * cols;

        for (int col = 0; col < cols; col++) {
            if (row_a[col] != '#') {
                continue;
            }

            /* Corner D has column (col - dr) >= 0 and row (row + dc) < rows */
            int max_dr = rows - 1 - row;
            if (col < max_dr) {
                max_dr = col;
            }

            for (int dr = 0; dr <= max_dr; dr++) {
                const char *row_b = grid + (size_t)(row + dr) * cols;

                /* Corner C has row (row + dr + dc) < rows and Corner B has col (col + dc) < cols */
                int max_dc = rows - 1 - row - dr;
                if (cols - 1 - col < max_dc) {
                    max_dc = cols - 1 - col;
                }

                for (int dc = 1; dc <= max_dc; dc++) {
                    if (row_b[col + dc] != '#') {
                        continue;
                    }

                    const char *row_d = grid + (size_t)(row + dc) * cols;
                    const char *row_c = grid + (size_t)(row + dr + dc) * cols;

                    if (row_d[col - dr] == '#' &&
                        row_c[col + dc - dr] == '#') {
                        count++;
                    }
                }
            }
        }
    }

    return count;
}

int main(void) {
    int rows = 0;
    int cols = 0;
    char *grid = read_flat_grid("input.txt", &rows, &cols);
    if (grid == NULL) {
        return 1;
    }

    printf("Part 1: %lld\n", solve_part1(grid, rows, cols));
    printf("Part 2: %lld\n", solve_part2(grid, rows, cols));

    free(grid);
    return 0;
}
