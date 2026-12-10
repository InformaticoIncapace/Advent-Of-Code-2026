/*
 * Advent of Code 2026 - Day 8: Word Pass
 *
 * Extracts passwords from an iteratively extended seed string using O(1)
 * inverse triangular projection in pure 64-bit integer arithmetic:
 * - Part 1: extracts the password at the base start offset.
 * - Part 2: extracts the password at start + 100,000,000,000,000.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024
#define PART2_OFFSET 100000000000000LL

typedef struct {
    char seed[256];
    long long seed_len;
    long long start;
    long long length;
} PassConfig;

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

/* Parses seed, start position, and password length once from the input lines */
bool parse_config(char * const *lines, int line_count, PassConfig *out_cfg) {
    if (line_count < 3) {
        return false;
    }

    if (sscanf(lines[0], "Seed: %255s", out_cfg->seed) != 1 ||
        sscanf(lines[1], "Password start: %lld", &out_cfg->start) != 1 ||
        sscanf(lines[2], "Password length: %lld", &out_cfg->length) != 1) {
        return false;
    }

    out_cfg->seed_len = (long long)strlen(out_cfg->seed);
    return true;
}

/* Computes floor(sqrt(n)) in exact 64-bit integer arithmetic (no <math.h> needed) */
static uint64_t isqrt64(uint64_t n) {
    uint64_t root = 0;
    uint64_t bit = (uint64_t)1 << 62;

    while (bit > n) {
        bit >>= 2;
    }

    while (bit != 0) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }

    return root;
}

/* Traces any 0-based index back to its origin character in the initial seed */
char get_char_at(long long target_idx, const char *seed, long long seed_len) {
    while (target_idx >= seed_len) {
        long long y = target_idx - seed_len;
        uint64_t two_y = (uint64_t)(2 * y);
        uint64_t s = isqrt64(two_y);

        /* Step N satisfies N*(N-1)/2 <= y < N*(N+1)/2 */
        long long n = (s * (s + 1) <= two_y) ? (long long)(s + 1) : (long long)s;
        long long j = y - (n * (n - 1) / 2);

        target_idx = (2 * n - 2) - j;
    }

    return seed[target_idx];
}

/* Extracts cfg->length characters starting at (cfg->start + offset) into out_password */
void extract_password(const PassConfig *cfg, long long offset, char *out_password) {
    long long start_idx = (cfg->start + offset) - 1;

    for (long long i = 0; i < cfg->length; i++) {
        out_password[i] = get_char_at(start_idx + i, cfg->seed, cfg->seed_len);
    }

    out_password[cfg->length] = '\0';
}

/* Part 1: extract password at the initial start index */
void solve_part1(const PassConfig *cfg, char *out_password) {
    extract_password(cfg, 0, out_password);
}

/* Part 2: extract password after adding PART2_OFFSET to start */
void solve_part2(const PassConfig *cfg, char *out_password) {
    extract_password(cfg, PART2_OFFSET, out_password);
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    PassConfig cfg;
    if (!parse_config(lines, line_count, &cfg)) {
        fprintf(stderr, "Failed to parse puzzle input\n");
        free_lines(lines, line_count);
        return 1;
    }

    char part1_pass[128] = {0};
    char part2_pass[128] = {0};

    solve_part1(&cfg, part1_pass);
    solve_part2(&cfg, part2_pass);

    printf("Part 1: %s\n", part1_pass);
    printf("Part 2: %s\n", part2_pass);

    free_lines(lines, line_count);
    return 0;
}
