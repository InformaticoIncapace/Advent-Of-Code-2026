/*
 * Advent of Code 2026 - Day 1: Dusty Shed
 *
 * Analyzes a list of container IDs to compute their frequency distribution:
 * - Part 1: calculates the product of the 3 most frequent IDs.
 * - Part 2: calculates the product of the 3 least frequent IDs.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

/* Associates each distinct ID with the number of containers it appears in */
typedef struct {
    int value;
    int count;
} Frequency;

/*
 * Comparator for qsort on raw integer IDs (ascending order).
 * Uses relational comparisons instead of subtraction to avoid signed overflow.
 */
int compare_int(const void *a, const void *b) {
    int val_a = *(const int *)a;
    int val_b = *(const int *)b;
    return (val_a > val_b) - (val_a < val_b);
}

/*
 * Reads all integers from a file into a dynamically growing array.
 * Stores the total element count in *count. Caller must free the returned pointer.
 */
int *read_ints_from_file(const char *filename, int *count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 64;
    int n = 0;
    int *data = malloc(capacity * sizeof(int));
    if (data == NULL) {
        perror("Initial memory allocation failed");
        fclose(file);
        return NULL;
    }

    int number = 0;
    while (fscanf(file, "%d", &number) == 1) {
        if (n == capacity) {
            capacity *= 2;
            int *temp = realloc(data, capacity * sizeof(int));
            if (temp == NULL) {
                perror("Memory reallocation failed");
                free(data);
                fclose(file);
                return NULL;
            }
            data = temp;
        }
        data[n++] = number;
    }

    fclose(file);
    *count = n;
    return data;
}

/*
 * Sorts the raw array in O(N log N) and groups adjacent identical elements into
 * a compact array of Frequency structs, storing its length in *distinct_count.
 */
Frequency *compute_frequencies(int *arr, int n, int *distinct_count) {
    qsort(arr, n, sizeof(int), compare_int);

    Frequency *freq = malloc(n * sizeof(Frequency));
    if (freq == NULL) {
        perror("Frequency array allocation failed");
        return NULL;
    }

    int distinct = 0;
    freq[0].value = arr[0];
    freq[0].count = 1;

    for (int i = 1; i < n; i++) {
        if (arr[i] == arr[i - 1]) {
            freq[distinct].count++;
        } else {
            distinct++;
            freq[distinct].value = arr[i];
            freq[distinct].count = 1;
        }
    }

    *distinct_count = distinct + 1;
    return freq;
}

/* Returns true if 'a' ranks higher than 'b' for Part 1 (highest count, lowest ID on ties) */
bool is_better_most_frequent(Frequency a, Frequency b) {
    if (a.count != b.count) {
        return a.count > b.count;
    }
    return a.value < b.value;
}

/* Returns true if 'a' ranks higher than 'b' for Part 2 (lowest count, lowest ID on ties) */
bool is_better_least_frequent(Frequency a, Frequency b) {
    if (a.count != b.count) {
        return a.count < b.count;
    }
    return a.value < b.value;
}

/*
 * Finds both the 3 most frequent and 3 least frequent IDs in a single O(D) linear scan,
 * avoiding two extra O(D log D) sorts.
 */
void solve_both_parts(const Frequency *freq, int distinct_count,
                      long long *out_part1, long long *out_part2) {
    int limit = (distinct_count < 3) ? distinct_count : 3;
    Frequency top[3];
    Frequency bottom[3];
    int top_size = 0;
    int bottom_size = 0;

    for (int i = 0; i < distinct_count; i++) {
        Frequency curr = freq[i];

        /* Insert into top 3 most frequent */
        int pos = top_size;
        while (pos > 0 && is_better_most_frequent(curr, top[pos - 1])) {
            if (pos < 3) {
                top[pos] = top[pos - 1];
            }
            pos--;
        }
        if (pos < 3) {
            top[pos] = curr;
            if (top_size < 3) {
                top_size++;
            }
        }

        /* Insert into bottom 3 least frequent */
        pos = bottom_size;
        while (pos > 0 && is_better_least_frequent(curr, bottom[pos - 1])) {
            if (pos < 3) {
                bottom[pos] = bottom[pos - 1];
            }
            pos--;
        }
        if (pos < 3) {
            bottom[pos] = curr;
            if (bottom_size < 3) {
                bottom_size++;
            }
        }
    }

    long long prod_most = 1;
    long long prod_least = 1;
    for (int i = 0; i < limit; i++) {
        prod_most *= top[i].value;
        prod_least *= bottom[i].value;
    }

    *out_part1 = prod_most;
    *out_part2 = prod_least;
}

int main(void) {
    int n = 0;
    int *data = read_ints_from_file("input.txt", &n);
    if (data == NULL) {
        return 1;
    }

    if (n == 0) {
        printf("No numbers found in file.\n");
        free(data);
        return 0;
    }

    int distinct_count = 0;
    Frequency *freq = compute_frequencies(data, n, &distinct_count);
    free(data);

    if (freq == NULL) {
        return 1;
    }

    long long part1 = 0;
    long long part2 = 0;
    solve_both_parts(freq, distinct_count, &part1, &part2);

    printf("Part 1: %lld\n", part1);
    printf("Part 2: %lld\n", part2);

    free(freq);
    return 0;
}
