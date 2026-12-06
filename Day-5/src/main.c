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
    Button *buttons = malloc(capacity * sizeof(Button));
    if (buttons == NULL) {
        perror("Initial buttons allocation failed");
        fclose(file);
        return NULL;
    }

    char token[64];
    while (fscanf(file, "%63s", token) == 1) {
        int len = (int)strlen(token);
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
            sscanf(inner + 1, "%lld", &btn.arg_a);
        } else if (inner[0] == '/') {
            btn.type = BTN_DIV;
            sscanf(inner + 1, "%lld", &btn.arg_a);
        } else if (sscanf(inner, "%lld->%lld", &btn.arg_a, &btn.arg_b) == 2) {
            btn.type = BTN_REPLACE;
        } else {
            btn.type = BTN_APPEND;
            sscanf(inner, "%lld", &btn.arg_a);
        }

        if (count == capacity) {
            capacity *= 2;
            Button *temp = realloc(buttons, capacity * sizeof(Button));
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

/* Replaces all occurrences of target_num with replacement_num inside value */
long long apply_replace(long long value, long long target_num, long long replacement_num) {
    char value_str[32];
    char target_str[32];
    char replacement_str[32];
    char result_str[64];

    snprintf(value_str, sizeof(value_str), "%lld", value);
    snprintf(target_str, sizeof(target_str), "%lld", target_num);
    snprintf(replacement_str, sizeof(replacement_str), "%lld", replacement_num);

    int target_len = (int)strlen(target_str);
    int i = 0;
    int k = 0;

    while (value_str[i] != '\0') {
        bool match = true;
        for (int j = 0; j < target_len; j++) {
            if (value_str[i + j] != target_str[j]) {
                match = false;
                break;
            }
        }

        if (match) {
            for (int j = 0; replacement_str[j] != '\0'; j++) {
                result_str[k++] = replacement_str[j];
            }
            i += target_len;
        } else {
            result_str[k++] = value_str[i++];
        }
    }
    result_str[k] = '\0';

    long long result = 0;
    sscanf(result_str, "%lld", &result);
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
            if (btn.arg_a == 0) {
                return 0;
            }
            return value / btn.arg_a;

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

/* Checks whether value is already stored in array */
bool already_found(const long long *array, int count, long long value) {
    for (int i = 0; i < count; i++) {
        if (array[i] == value) {
            return true;
        }
    }
    return false;
}

/* Part 1: sum all distinct numbers reachable from 0 in at most 3 button presses */
long long solve_part1(const Button *buttons, int button_count) {
    int max_states = 1 + button_count +
                     button_count * button_count +
                     button_count * button_count * button_count;

    long long *seen = malloc(max_states * sizeof(long long));
    if (seen == NULL) {
        perror("Seen states allocation failed");
        return 0;
    }

    int seen_count = 0;
    long long sum = 0;

    /* 0 button presses gives 0 */
    seen[seen_count++] = 0;
    sum += 0;

    for (int b1 = 0; b1 < button_count; b1++) {
        long long v1 = press_button(0, buttons[b1]);
        if (!already_found(seen, seen_count, v1)) {
            seen[seen_count++] = v1;
            sum += v1;
        }

        for (int b2 = 0; b2 < button_count; b2++) {
            long long v2 = press_button(v1, buttons[b2]);
            if (!already_found(seen, seen_count, v2)) {
                seen[seen_count++] = v2;
                sum += v2;
            }

            for (int b3 = 0; b3 < button_count; b3++) {
                long long v3 = press_button(v2, buttons[b3]);
                if (!already_found(seen, seen_count, v3)) {
                    seen[seen_count++] = v3;
                    sum += v3;
                }
            }
        }
    }

    free(seen);
    return sum;
}

/* Part 2: sum all distinct numbers reachable from 0 within the 4-digit screen limit */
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

            if (next > 9999) {
                continue;
            } else if (!visited[next]) {
                visited[next] = true;
                queue[tail++] = (int)next;
            }
        }
    }

    long long sum = 0;
    for (int i = 0; i <= 9999; i++) {
        if (visited[i]) {
            sum += i;
        }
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
