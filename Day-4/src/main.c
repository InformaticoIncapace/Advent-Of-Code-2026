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

/* Stores all barcodes in a single contiguous buffer to minimize heap allocations */
typedef struct {
    char *data;       /* Contiguous concatenated characters (not null-terminated per line) */
    int *offsets;     /* Start index of each barcode inside 'data' */
    int *lengths;     /* Length of each barcode */
    int count;        /* Total number of barcodes */
    size_t total_len; /* Total characters across all barcodes */
} BarcodeList;

/* Reads all non-empty barcode lines into a flat BarcodeList structure */
bool read_barcodes(const char *filename, BarcodeList *list) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return false;
    }

    int line_cap = 32;
    size_t data_cap = 1024;
    list->count = 0;
    list->total_len = 0;
    list->offsets = malloc((size_t)line_cap * sizeof(int));
    list->lengths = malloc((size_t)line_cap * sizeof(int));
    list->data = malloc(data_cap * sizeof(char));

    if (list->offsets == NULL || list->lengths == NULL || list->data == NULL) {
        perror("Initial barcode list allocation failed");
        free(list->offsets);
        free(list->lengths);
        free(list->data);
        fclose(file);
        return false;
    }

    char buffer[MAX_LINE_LEN];
    while (fgets(buffer, sizeof(buffer), file) != NULL) {
        buffer[strcspn(buffer, "\r\n")] = '\0';

        int len = (int)strlen(buffer);
        if (len == 0) {
            continue;
        }

        if (list->count == line_cap) {
            line_cap *= 2;
            int *new_offsets = realloc(list->offsets, (size_t)line_cap * sizeof(int));
            int *new_lengths = realloc(list->lengths, (size_t)line_cap * sizeof(int));
            if (new_offsets == NULL || new_lengths == NULL) {
                perror("Barcode metadata reallocation failed");
                free(new_offsets ? new_offsets : list->offsets);
                free(new_lengths ? new_lengths : list->lengths);
                free(list->data);
                fclose(file);
                return false;
            }
            list->offsets = new_offsets;
            list->lengths = new_lengths;
        }

        while (list->total_len + (size_t)len > data_cap) {
            data_cap *= 2;
            char *new_data = realloc(list->data, data_cap * sizeof(char));
            if (new_data == NULL) {
                perror("Barcode data reallocation failed");
                free(list->offsets);
                free(list->lengths);
                free(list->data);
                fclose(file);
                return false;
            }
            list->data = new_data;
        }

        list->offsets[list->count] = (int)list->total_len;
        list->lengths[list->count] = len;
        memcpy(list->data + list->total_len, buffer, (size_t)len);

        list->total_len += (size_t)len;
        list->count++;
    }

    fclose(file);
    return true;
}

/* Frees all buffers owned by a BarcodeList */
void free_barcode_list(BarcodeList *list) {
    free(list->offsets);
    free(list->lengths);
    free(list->data);
}

/*
 * Finds the shortest repeating period for a barcode of given length, treating '?' as a wildcard.
 * Uses a sequential scan with a pattern buffer (no strided memory jumps or modulo instructions).
 */
int find_min_instructions(const char *barcode, int length) {
    char *pattern = malloc((size_t)length * sizeof(char));
    if (pattern == NULL) {
        perror("Pattern buffer allocation failed");
        return length;
    }

    for (int period = 1; period <= length; period++) {
        memset(pattern, 0, (size_t)period);
        bool valid = true;
        int pos = 0;

        for (int i = 0; i < length; i++) {
            char ch = barcode[i];
            if (ch != '?') {
                if (pattern[pos] == '\0') {
                    pattern[pos] = ch;
                } else if (pattern[pos] != ch) {
                    valid = false;
                    break;
                }
            }

            pos++;
            if (pos == period) {
                pos = 0;
            }
        }

        if (valid) {
            free(pattern);
            return period;
        }
    }

    free(pattern);
    return length;
}

/* Part 1: sum the minimum required instructions across all individual barcodes */
long long solve_part1(const BarcodeList *list) {
    long long total_instructions = 0;

    for (int i = 0; i < list->count; i++) {
        total_instructions += find_min_instructions(list->data + list->offsets[i],
                                                    list->lengths[i]);
    }

    return total_instructions;
}

/* Part 2: evaluate the concatenated giant barcode already stored contiguously in list->data */
long long solve_part2(const BarcodeList *list) {
    return find_min_instructions(list->data, (int)list->total_len);
}

int main(void) {
    BarcodeList list = {0};
    if (!read_barcodes("input.txt", &list)) {
        return 1;
    }

    printf("Part 1: %lld\n", solve_part1(&list));
    printf("Part 2: %lld\n", solve_part2(&list));

    free_barcode_list(&list);
    return 0;
}
