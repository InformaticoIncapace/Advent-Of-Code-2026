/*
 * Advent of Code 2026 - Day 2: Fulminating Farmland
 *
 * Computes the total distance traveled by a robot along a cyclic sequence
 * of 6 colors: r (0), o (1), y (2), g (3), b (4), v (5).
 * - Part 1: executes instructions in the exact order given in the input.
 * - Part 2: rearranges instructions greedily to maximize distance at each step.
 */

#include <stdio.h>
#include <stdlib.h>

/*
 * Reads the entire file content into a single null-terminated buffer in O(N).
 * Caller must free the returned pointer.
 */
char *read_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        perror("Error seeking file");
        fclose(file);
        return NULL;
    }

    long size = ftell(file);
    if (size < 0) {
        perror("Error determining file size");
        fclose(file);
        return NULL;
    }
    rewind(file);

    char *buffer = malloc((size_t)size + 1);
    if (buffer == NULL) {
        perror("Memory allocation failed");
        fclose(file);
        return NULL;
    }

    /* Use actual bytes_read to place '\0' safely across CRLF/LF line endings */
    size_t bytes_read = fread(buffer, 1, (size_t)size, file);
    buffer[bytes_read] = '\0';

    fclose(file);
    return buffer;
}

/* Maps a color character to its cyclic index (0..5), or -1 on delimiter/invalid char */
int color_to_index(char c) {
    switch (c) {
        case 'r': return 0;
        case 'o': return 1;
        case 'y': return 2;
        case 'g': return 3;
        case 'b': return 4;
        case 'v': return 5;
        default:  return -1;
    }
}

/*
 * Part 1: single O(N) pass accumulating forward cyclic step distances starting from 'r' (0).
 * Moving to the same color completes a full 6-step loop.
 */
long long solve_part1(const char *input) {
    int current_pos = 0;
    long long total_distance = 0;

    for (const char *ptr = input; *ptr != '\0'; ptr++) {
        int next_pos = color_to_index(*ptr);
        if (next_pos == -1) {
            break;
        }

        int distance = (next_pos - current_pos + 6) % 6;
        if (distance == 0) {
            distance = 6;
        }

        current_pos = next_pos;
        total_distance += distance;
    }

    return total_distance;
}

/*
 * Part 2: O(N) frequency-based greedy simulation.
 * Counts available instructions per color and always picks the reachable color
 * yielding the largest forward step (from 6 down to 1).
 */
long long solve_part2(const char *input) {
    long long inventory[6] = {0};
    long long total_instructions = 0;

    for (const char *ptr = input; *ptr != '\0'; ptr++) {
        int color = color_to_index(*ptr);
        if (color == -1) {
            break;
        }
        inventory[color]++;
        total_instructions++;
    }

    int current_pos = 0;
    long long total_distance = 0;

    for (long long step = 0; step < total_instructions; step++) {
        for (int dist = 6; dist >= 1; dist--) {
            int target = (current_pos + dist) % 6;
            if (inventory[target] > 0) {
                inventory[target]--;
                total_distance += dist;
                current_pos = target;
                break;
            }
        }
    }

    return total_distance;
}

int main(void) {
    char *input = read_file("input.txt");
    if (input == NULL) {
        return 1;
    }

    printf("Part 1: %lld\n", solve_part1(input));
    printf("Part 2: %lld\n", solve_part2(input));

    free(input);
    return 0;
}
