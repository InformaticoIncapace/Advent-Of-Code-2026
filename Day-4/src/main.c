/*
 * Advent of Code 2026 - Day 4: Perilous Pier
 *
 * Analyzes damaged container barcodes consisting of 6 colors ('r', 'o', 'y', 'g', 'b', 'v')
 * and illegible characters ('?'):
 * - Part 1: finds the minimum repeating instruction sequence length for each barcode
 *           and sums them across the entire list.
 * - Part 2: concatenates all lines into a single barcode and finds its minimum
 *           repeating instruction sequence length.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024

/*
 * Reads all non-empty lines from a file into a dynamically allocated array of strings.
 * Stores the total number of lines in *out_count. Caller must free with free_barcodes().
 */
char **read_barcodes(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 16;
    int count = 0;
    char **barcodes = malloc(capacity * sizeof(char *));
    if (barcodes == NULL) {
        perror("Initial barcodes allocation failed");
        fclose(file);
        return NULL;
    }

    char buffer[MAX_LINE_LEN];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        /* Strip trailing '\r' and '\n' */
        buffer[strcspn(buffer, "\r\n")] = '\0';

        size_t line_length = strlen(buffer);
        if (line_length == 0) {
            continue; /* Skip empty trailing lines */
        }

        if (count == capacity) {
            capacity *= 2;
            char **temp = realloc(barcodes, capacity * sizeof(char *));
            if (temp == NULL) {
                perror("Barcodes reallocation failed");
                for (int i = 0; i < count; i++) {
                    free(barcodes[i]);
                }
                free(barcodes);
                fclose(file);
                return NULL;
            }
            barcodes = temp;
        }

        /* Allocate exact space for each barcode since lengths can vary */
        barcodes[count] = malloc((line_length + 1) * sizeof(char));
        if (barcodes[count] == NULL) {
            perror("Barcode string allocation failed");
            for (int i = 0; i < count; i++) {
                free(barcodes[i]);
            }
            free(barcodes);
            fclose(file);
            return NULL;
        }

        memcpy(barcodes[count], buffer, line_length + 1);
        count++;
    }

    fclose(file);
    *out_count = count;
    return barcodes;
}

/* Frees every barcode string and then the array of string pointers */
void free_barcodes(char **barcodes, int count) {
    if (barcodes == NULL) {
        return;
    }
    for (int i = 0; i < count; i++) {
        free(barcodes[i]);
    }
    free(barcodes);
}

/*
 * Finds the fewest number of instructions (minimum period) needed to print
 * a single barcode, treating '?' as matching any color.
 */
int find_min_instructions(const char *barcode) {
    int barcode_length = (int)strlen(barcode);

    /* Try every candidate sequence length (period) from 1 up to barcode_length */
    for (int period = 1; period <= barcode_length; period++) {
        bool is_valid_period = true;

        for (int offset = 0; offset < period; offset++) {
            char expected_color = '\0';

            for (int index = offset; index < barcode_length; index += period) {
                if (barcode[index] == '?') {
                    continue;
                } else if (expected_color == '\0') {
                    expected_color = barcode[index];
                } else if (barcode[index] != expected_color) {
                    is_valid_period = false;
                    break;
                }
            }

            if (!is_valid_period) {
                break;
            }
        }

        if (is_valid_period) {
            return period;
        }
    }

    return barcode_length;
}

/* Part 1: sum the minimum required instructions across all barcodes */
long solve_part1(char * const *barcodes, int count) {
    long total_instructions = 0;

    for (int i = 0; i < count; i++) {
        total_instructions += find_min_instructions(barcodes[i]);
    }

    return total_instructions;
}

/* Part 2: concatenate all lines into one single barcode and find its minimum period */
long solve_part2(char * const *barcodes, int count) {
    size_t total_length = 0;

    for (int i = 0; i < count; i++) {
        total_length += strlen(barcodes[i]);
    }

    char *giant_barcode = malloc((total_length + 1) * sizeof(char));
    if (giant_barcode == NULL) {
        perror("Giant barcode allocation failed");
        return 0;
    }

    size_t write_pos = 0;
    for (int i = 0; i < count; i++) {
        size_t line_length = strlen(barcodes[i]);
        memcpy(&giant_barcode[write_pos], barcodes[i], line_length);
        write_pos += line_length;
    }
    giant_barcode[total_length] = '\0';

    long min_instructions = find_min_instructions(giant_barcode);
    free(giant_barcode);

    return min_instructions;
}

int main(void) {
    int count = 0;
    char **barcodes = read_barcodes("input.txt", &count);
    if (barcodes == NULL) {
        return 1;
    }

    printf("Part 1: %ld\n", solve_part1(barcodes, count));
    printf("Part 2: %ld\n", solve_part2(barcodes, count));

    free_barcodes(barcodes, count);
    return 0;
}
