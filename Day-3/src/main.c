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
 * Reads a 2D character grid from a file into a dynamically allocated array of strings.
 * Stores dimensions in *out_rows and *out_cols. Caller must free with free_grid().
 */
char **read_grid(const char *filename, int *out_rows, int *out_cols) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 16;
    int rows = 0;
    int cols = 0;
    char **grid = malloc(capacity * sizeof(char *));
    if (grid == NULL) {
        perror("Initial grid allocation failed");
        fclose(file);
        return NULL;
    }

    char buffer[MAX_LINE_LEN];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        /* Strip trailing '\r' and '\n' */
        buffer[strcspn(buffer, "\r\n")] = '\0';

        int len = (int)strlen(buffer);
        if (len == 0) {
            continue; /* Skip empty trailing lines */
        }

        if (rows == 0) {
            cols = len;
        }

        if (rows == capacity) {
            capacity *= 2;
            char **temp = realloc(grid, capacity * sizeof(char *));
            if (temp == NULL) {
                perror("Grid reallocation failed");
                for (int i = 0; i < rows; i++) {
                    free(grid[i]);
                }
                free(grid);
                fclose(file);
                return NULL;
            }
            grid = temp;
        }

        grid[rows] = malloc((cols + 1) * sizeof(char));
        if (grid[rows] == NULL) {
            perror("Row allocation failed");
            for (int i = 0; i < rows; i++) {
                free(grid[i]);
            }
            free(grid);
            fclose(file);
            return NULL;
        }

        memcpy(grid[rows], buffer, cols + 1);
        rows++;
    }

    fclose(file);
    *out_rows = rows;
    *out_cols = cols;
    return grid;
}

/* Frees every row string and then the array of row pointers */
void free_grid(char **grid, int rows) {
    if (grid == NULL) {
        return;
    }
    for (int i = 0; i < rows; i++) {
        free(grid[i]);
    }
    free(grid);
}

/* Checks whether coordinates (row, col) lie within the grid boundaries */
int in_bounds(int row, int col, int rows, int cols) {
    return row >= 0 && row < rows && col >= 0 && col < cols;
}

/*
 * Part 1: counts all grid-aligned squares with '#' at all 4 corners.
 * Anchors each square by its top-left corner (row, col) and tests every valid side length.
 */
long solve_part1(char * const *grid, int rows, int cols) {
    long count = 0;

    for (int row = 0; row < rows - 1; row++) {
        for (int col = 0; col < cols - 1; col++) {
            if (grid[row][col] != '#') {
                continue;
            }

            for (int side = 1; row + side < rows && col + side < cols; side++) {
                if (grid[row][col + side] == '#' &&
                    grid[row + side][col] == '#' &&
                    grid[row + side][col + side] == '#') {
                    count++;
                }
            }
        }
    }

    return count;
}

/*
 * Part 2: counts all squares (axis-aligned and rotated) with '#' at all 4 corners.
 * Anchors each square at its topmost vertex A(row, col) and generates the side vector
 * (delta_row, delta_col) with delta_row >= 0 and delta_col > 0 to avoid duplicate counts.
 * Rotating (delta_row, delta_col) 90 degrees clockwise yields (delta_col, -delta_row).
 */
long solve_part2(char * const *grid, int rows, int cols) {
    long count = 0;

    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            if (grid[row][col] != '#') {
                continue;
            }

            for (int delta_row = 0; row + delta_row < rows; delta_row++) {
                for (int delta_col = 1; col + delta_col < cols; delta_col++) {
                    int corner_b_row = row + delta_row;
                    int corner_b_col = col + delta_col;

                    int corner_d_row = row + delta_col;
                    int corner_d_col = col - delta_row;

                    int corner_c_row = row + delta_row + delta_col;
                    int corner_c_col = col + delta_col - delta_row;

                    if (!in_bounds(corner_b_row, corner_b_col, rows, cols) ||
                        !in_bounds(corner_d_row, corner_d_col, rows, cols) ||
                        !in_bounds(corner_c_row, corner_c_col, rows, cols)) {
                        continue;
                    }

                    if (grid[corner_b_row][corner_b_col] == '#' &&
                        grid[corner_d_row][corner_d_col] == '#' &&
                        grid[corner_c_row][corner_c_col] == '#') {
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
    char **grid = read_grid("input.txt", &rows, &cols);
    if (grid == NULL) {
        return 1;
    }

    printf("Part 1: %ld\n", solve_part1(grid, rows, cols));
    printf("Part 2: %ld\n", solve_part2(grid, rows, cols));

    free_grid(grid, rows);
    return 0;
}
