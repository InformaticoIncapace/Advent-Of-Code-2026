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
 * Reads the entire file content into a dynamically allocated string.
 * Returns a pointer to the buffer (caller must free), or NULL on failure.
 */
char *read_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    /* Determine file size by seeking to the end and back to the beginning */
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    /* Allocate memory for all characters plus 1 byte for the '\0' terminator */
    char *robot_program = malloc(size + 1);
    if (robot_program == NULL) {
        perror("Memory allocation failed");
        fclose(file);
        return NULL;
    }

    /*
     * Use the actual byte count returned by fread to place '\0':
     * prevents trailing garbage on Windows caused by '\r\n' -> '\n' translation.
     */
    size_t bytes_read = fread(robot_program, 1, size, file);
    robot_program[bytes_read] = '\0';

    fclose(file);
    return robot_program;
}

/* Maps a color character to its cyclic index (0..5) */
int color_to_index(char c) {
    switch (c) {
        case 'r': return 0;
        case 'o': return 1;
        case 'y': return 2;
        case 'g': return 3;
        case 'b': return 4;
        case 'v': return 5;
        default:  return -1; /* Handles '\n' or any invalid characters */
    }
}

/*
 * Part 1: traverses the string via pointer and accumulates step distances.
 * The robot always starts at 'r' (0) and moves strictly forward in the 6-color cycle.
 */
long solve_part1(const char *input) {
    const char *ptr = input;
    int current_pos = 0;
    long total_distance = 0;

    while (*ptr != '\0') {
        int next_pos = color_to_index(*ptr);
        if (next_pos == -1) {
            break;
        }

        /* Modular arithmetic to compute forward steps in the cycle (0..5) */
        int distance = (next_pos - current_pos + 6) % 6;

        /* If target color matches current color, the robot completes a full 6-step loop */
        if (distance == 0) {
            distance = 6;
        }

        current_pos = next_pos;
        total_distance += distance;
        ptr++;
    }

    return total_distance;
}

/*
 * Part 2: frequency-based greedy strategy.
 * Instead of permuting the string, counts available instructions per color
 * and picks the one yielding the longest step (from 6 down to 1) at each move.
 */
long solve_part2(const char *input) {
    int inventory[6] = {0};
    long total_instructions = 0;

    /* 1. Build the inventory of available instructions per color */
    const char *ptr = input;
    while (*ptr != '\0') {
        int color = color_to_index(*ptr);
        if (color == -1) {
            break;
        }
        inventory[color]++;
        total_instructions++;
        ptr++;
    }

    /* 2. Simulate the path always choosing the maximum possible distance */
    int current_pos = 0;
    long total_distance = 0;

    for (long step = 0; step < total_instructions; step++) {
        for (int d = 6; d >= 1; d--) {
            /* Compute which color lies exactly 'd' steps ahead */
            int target = (current_pos + d) % 6;

            if (inventory[target] > 0) {
                inventory[target]--;
                total_distance += d;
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

    printf("Part 1: %ld\n", solve_part1(input));
    printf("Part 2: %ld\n", solve_part2(input));

    /* Free the buffer dynamically allocated in read_file */
    free(input);
    return 0;
}