/*
 * Advent of Code 2026 - Day 1: Dusty Shed
 *
 * Analyzes a list of container IDs to compute their frequency distribution:
 * - Part 1: calculates the product of the 3 most frequent IDs.
 * - Part 2: calculates the product of the 3 least frequent IDs.
 */

#include <stdio.h>
#include <stdlib.h>

/* Associates each distinct ID with the number of containers it appears in */
typedef struct {
    int value;
    int count;
} Frequency;

/*
 * Comparator for qsort on raw integer IDs (ascending order).
 * Uses relational comparisons instead of subtraction to avoid signed integer overflow.
 */
int compare_int(const void *a, const void *b) {
    int val_a = *(const int *)a;
    int val_b = *(const int *)b;
    return (val_a > val_b) - (val_a < val_b);
}

/*
 * Part 1 comparator: sorts by frequency DESCENDING (most common first).
 * Breaks ties by sorting IDs in ascending order for deterministic output.
 */
int compare_most_frequent(const void *a, const void *b) {
    const Frequency *fa = (const Frequency *)a;
    const Frequency *fb = (const Frequency *)b;

    if (fa->count != fb->count) {
        return (fb->count > fa->count) - (fb->count < fa->count);
    }
    return (fa->value > fb->value) - (fa->value < fb->value);
}

/*
 * Part 2 comparator: sorts by frequency ASCENDING (least common first).
 * Breaks ties by sorting IDs in ascending order.
 */
int compare_least_frequent(const void *a, const void *b) {
    const Frequency *fa = (const Frequency *)a;
    const Frequency *fb = (const Frequency *)b;

    if (fa->count != fb->count) {
        return (fa->count > fb->count) - (fa->count < fb->count);
    }
    return (fa->value > fb->value) - (fa->value < fb->value);
}

/*
 * Reads all integers from a file into a dynamically growing array (capacity doubling).
 * Returns a pointer to the allocated buffer (caller must free) and stores the total
 * element count in *count.
 */
int *read_ints_from_file(const char *filename, int *count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 16;
    int n = 0;
    int *data = malloc(capacity * sizeof(int));
    if (data == NULL) {
        perror("Initial memory allocation failed");
        fclose(file);
        return NULL;
    }

    int number;
    while (fscanf(file, "%d", &number) == 1) {
        if (n == capacity) {
            capacity *= 2;
            /* Use a temporary pointer so 'data' is not lost if realloc fails */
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
Frequency *compute_frequencies(int arr[], int n, int *distinct_count) {
    qsort(arr, n, sizeof(int), compare_int);

    Frequency *freq = malloc(n * sizeof(Frequency));
    if (freq == NULL) {
        perror("Frequency array memory allocation failed");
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

/* Part 1: returns the product of the 3 most frequent IDs */
long long solve_part1(Frequency *freq, int distinct_count) {
    qsort(freq, distinct_count, sizeof(Frequency), compare_most_frequent);

    int limit = (distinct_count < 3) ? distinct_count : 3;
    long long product = 1; /* long long prevents overflow when multiplying large IDs */

    for (int i = 0; i < limit; i++) {
        product *= freq[i].value;
    }
    return product;
}

/* Part 2: returns the product of the 3 least frequent IDs */
long long solve_part2(Frequency *freq, int distinct_count) {
    qsort(freq, distinct_count, sizeof(Frequency), compare_least_frequent);

    int limit = (distinct_count < 3) ? distinct_count : 3;
    long long product = 1;

    for (int i = 0; i < limit; i++) {
        product *= freq[i].value;
    }
    return product;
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
    free(data); /* Raw array is no longer needed once frequencies are computed */

    if (freq == NULL) {
        return 1;
    }

    printf("Part 1: %lld\n", solve_part1(freq, distinct_count));
    printf("Part 2: %lld\n", solve_part2(freq, distinct_count));

    free(freq);
    return 0;
}