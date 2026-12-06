/*
 * Advent of Code 2026 - Day 5: Rhythmic Factory
 *
 * Simulates a microwave with non-standard buttons to find reachable numbers from 0:
 * - Part 1: sums all distinct numbers reachable in at most 3 button presses.
 * - Part 2: sums all distinct numbers reachable in any number of presses within
 *           the 4-digit screen limit (0 to 9999).
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    BTN_APPEND,  /* [A]    */
    BTN_MUL,     /* [*A]   */
    BTN_DIV,     /* [/A]   */
    BTN_REPLACE, /* [A->B] */
    BTN_OCT,     /* [oct]  */
    BTN_BKSP     /* [bksp] */
} ButtonType;

typedef struct {
    ButtonType type;
    long long arg_a;
    long long arg_b;
} Button;

/*
 * Reads all [button] tokens from the input file into a dynamically allocated array.
 * Stores the total button count in *out_count. Caller must free the returned pointer.
 */
Button *read_buttons(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening file");
        return NULL;
    }

    int capacity = 16;
    int count = 0;
    Button *buttons = malloc((size_t)capacity * sizeof(Button));
    if (buttons == NULL) {
        perror("Initial buttons allocation failed");
        fclose(file);
        return NULL;
    }

    char token[64];
    while (fscanf(file, "%63s", token) == 1) {
        size_t len = strlen(token);
        if (len < 3 || token[0] != '[' || token[len - 1] != ']') {
            continue;
        }

        /* Strip surrounding '[' and ']' */
        token[len - 1] = '\0';
        char *inner = token + 1;

        Button btn = {0};
        if (strcmp(inner, "oct") == 0) {
            btn.type = BTN_OCT;
        } else if (strcmp(inner, "bksp") == 0) {
            btn.type = BTN_BKSP;
        } else if (inner[0] == '*') {
            btn.type = BTN_MUL;
            btn.arg_a = strtoll(inner + 1, NULL, 10);
        } else if (inner[0] == '/') {
            btn.type = BTN_DIV;
            btn.arg_a = strtoll(inner + 1, NULL, 10);
        } else {
            char *arrow = strstr(inner, "->");
            if (arrow != NULL) {
                *arrow = '\0';
                btn.type = BTN_REPLACE;
                btn.arg_a = strtoll(inner, NULL, 10);
                btn.arg_b = strtoll(arrow + 2, NULL, 10);
            } else {
                btn.type = BTN_APPEND;
                btn.arg_a = strtoll(inner, NULL, 10);
            }
        }

        if (count == capacity) {
            capacity *= 2;
            Button *temp = realloc(buttons, (size_t)capacity * sizeof(Button));
            if (temp == NULL) {
                perror("Buttons reallocation failed");
                free(buttons);
                fclose(file);
                return NULL;
            }
            buttons = temp;
        }

        buttons[count++] = btn;
    }

    fclose(file);
    *out_count = count;
    return buttons;
}

/* Extracts base-10 digits of 'num' from most-significant to least-significant */
int extract_digits(long long num, int *digits) {
    if (num == 0) {
        digits[0] = 0;
        return 1;
    }

    int temp[24];
    int len = 0;
    while (num > 0) {
        temp[len++] = (int)(num % 10);
        num /= 10;
    }

    for (int i = 0; i < len; i++) {
        digits[i] = temp[len - 1 - i];
    }
    return len;
}

/*
 * Replaces all non-overlapping occurrences of target_num with replacement_num
 * using integer digit arrays (avoids snprintf/sscanf overhead in hot loops).
 */
long long apply_replace(long long value, long long target_num, long long replacement_num) {
    int val_digits[24];
    int tgt_digits[24];
    int rep_digits[24];

    int val_len = extract_digits(value, val_digits);
    int tgt_len = extract_digits(target_num, tgt_digits);
    int rep_len = extract_digits(replacement_num, rep_digits);

    long long result = 0;
    int i = 0;

    while (i < val_len) {
        bool match = (i + tgt_len <= val_len);
        for (int j = 0; match && j < tgt_len; j++) {
            if (val_digits[i + j] != tgt_digits[j]) {
                match = false;
            }
        }

        if (match) {
            for (int j = 0; j < rep_len; j++) {
                result = result * 10 + rep_digits[j];
            }
            i += tgt_len;
        } else {
            result = result * 10 + val_digits[i];
            i++;
        }
    }

    return result;
}

/* Applies a single button press to the current screen value */
long long press_button(long long value, Button btn) {
    switch (btn.type) {
        case BTN_APPEND: {
            if (value == 0) {
                return btn.arg_a;
            }
            long long multiplier = 10;
            while (multiplier <= btn.arg_a) {
                multiplier *= 10;
            }
            return value * multiplier + btn.arg_a;
        }

        case BTN_MUL:
            return value * btn.arg_a;

        case BTN_DIV:
            return (btn.arg_a == 0) ? 0 : (value / btn.arg_a);

        case BTN_REPLACE:
            return apply_replace(value, btn.arg_a, btn.arg_b);

        case BTN_OCT: {
            long long oct_value = 0;
            long long place = 1;
            while (value > 0) {
                oct_value += (value % 8) * place;
                value /= 8;
                place *= 10;
            }
            return oct_value;
        }

        case BTN_BKSP:
            return value / 10;
    }
    return value;
}

/* Comparator for qsort on long long values (ascending order) */
int compare_long_long(const void *a, const void *b) {
    long long val_a = *(const long long *)a;
    long long val_b = *(const long long *)b;
    return (val_a > val_b) - (val_a < val_b);
}

/*
 * Part 1: sum all distinct numbers reachable from 0 in at most 3 button presses.
 * Collects all states in O(B^3) and deduplicates via qsort in O(M log M).
 */
long long solve_part1(const Button *buttons, int button_count) {
    size_t b = (size_t)button_count;
    size_t max_states = 1 + b + b * b + b * b * b;

    long long *states = malloc(max_states * sizeof(long long));
    if (states == NULL) {
        perror("States allocation failed");
        return 0;
    }

    size_t count = 0;
    states[count++] = 0;

    for (int b1 = 0; b1 < button_count; b1++) {
        long long v1 = press_button(0, buttons[b1]);
        states[count++] = v1;

        for (int b2 = 0; b2 < button_count; b2++) {
            long long v2 = press_button(v1, buttons[b2]);
            states[count++] = v2;

            for (int b3 = 0; b3 < button_count; b3++) {
                states[count++] = press_button(v2, buttons[b3]);
            }
        }
    }

    qsort(states, count, sizeof(long long), compare_long_long);

    long long sum = 0;
    for (size_t i = 0; i < count; i++) {
        if (i == 0 || states[i] != states[i - 1]) {
            sum += states[i];
        }
    }

    free(states);
    return sum;
}

/* Part 2: BFS over [0..9999] to sum all numbers reachable in any number of presses */
long long solve_part2(const Button *buttons, int button_count) {
    bool visited[10000] = {false};
    int queue[10000];
    int head = 0;
    int tail = 0;

    visited[0] = true;
    queue[tail++] = 0;

    while (head < tail) {
        int current = queue[head++];

        for (int b = 0; b < button_count; b++) {
            long long next = press_button(current, buttons[b]);
            if (next <= 9999 && !visited[next]) {
                visited[next] = true;
                queue[tail++] = (int)next;
            }
        }
    }

    long long sum = 0;
    for (int i = 0; i < tail; i++) {
        sum += queue[i];
    }

    return sum;
}

int main(void) {
    int button_count = 0;
    Button *buttons = read_buttons("input.txt", &button_count);
    if (buttons == NULL) {
        return 1;
    }

    printf("Part 1: %lld\n", solve_part1(buttons, button_count));
    printf("Part 2: %lld\n", solve_part2(buttons, button_count));

    free(buttons);
    return 0;
}
