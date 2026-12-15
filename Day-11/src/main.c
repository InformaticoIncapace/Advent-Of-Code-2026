/*
 * Advent of Code 2026 - Day 11: Sprawling Warehouse
 *
 * Models the warehouse logistics accumulator assembly language:
 * - Part 1: executes the parsed program forward starting with acc = 2026 to
 *           determine the resulting location ID.
 * - Part 2: propagates disjoint sorted integer intervals backward from
 *           acc = 2026 in linear O(N * K) time via order-preserving preimages
 *           and two-pointer interval coalescing, counting all valid IDs.
 */

#include <ctype.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 256
#define TARGET_ITEM_ID INT64_C(2026)

enum {
    OP_ADD = 0, /* acc = acc + X */
    OP_SUB = 1  /* acc = X - acc */
};

enum {
    COND_NONE = 0, /* unconditional */
    COND_LT   = 1, /* if acc < Y */
    COND_GT   = 2  /* if acc > Y */
};

/* Cache-friendly 24-byte instruction representation */
typedef struct {
    int64_t x;
    int64_t y;
    uint8_t op;
    uint8_t cond;
} Instruction;

/* Closed integer interval [l, r] of valid accumulator values */
typedef struct {
    int64_t l;
    int64_t r;
} Interval;

/* Dynamic buffer of sorted, disjoint closed intervals */
typedef struct {
    Interval *data;
    int count;
    int cap;
} IntervalVec;

/*
 * Streams instructions directly from file into a contiguous Instruction array,
 * avoiding intermediate per-line heap string allocations.
 */
static Instruction *load_program(const char *filename, int *out_count) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        perror("Error opening input file");
        return NULL;
    }

    int cap = 128;
    int count = 0;
    Instruction *prog = malloc((size_t)cap * sizeof(Instruction));
    if (prog == NULL) {
        perror("Instruction buffer allocation failed");
        fclose(file);
        return NULL;
    }

    char line[MAX_LINE_LEN];
    int line_num = 0;

    while (fgets(line, sizeof(line), file) != NULL) {
        line_num++;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') {
            continue;
        }

        if (count == cap) {
            cap *= 2;
            Instruction *temp = realloc(prog, (size_t)cap * sizeof(Instruction));
            if (temp == NULL) {
                perror("Instruction buffer reallocation failed");
                free(prog);
                fclose(file);
                return NULL;
            }
            prog = temp;
        }

        Instruction *ins = &prog[count];
        char *endptr = NULL;

        if (strncmp(line, "acc = acc + ", 12) == 0) {
            ins->op = OP_ADD;
            ins->x = (int64_t)strtoll(line + 12, &endptr, 10);
        } else if (strncmp(line, "acc = ", 6) == 0) {
            ins->op = OP_SUB;
            ins->x = (int64_t)strtoll(line + 6, &endptr, 10);
            if (strncmp(endptr, " - acc", 6) == 0) {
                endptr += 6;
            }
        } else {
            fprintf(stderr, "Syntax error at line %d: %s\n", line_num, line);
            free(prog);
            fclose(file);
            return NULL;
        }

        while (*endptr != '\0' && isspace((unsigned char)*endptr)) {
            endptr++;
        }

        if (*endptr == '\0') {
            ins->cond = COND_NONE;
            ins->y = 0;
        } else if (strncmp(endptr, "if acc < ", 9) == 0) {
            ins->cond = COND_LT;
            ins->y = (int64_t)strtoll(endptr + 9, NULL, 10);
        } else if (strncmp(endptr, "if acc > ", 9) == 0) {
            ins->cond = COND_GT;
            ins->y = (int64_t)strtoll(endptr + 9, NULL, 10);
        } else {
            fprintf(stderr, "Condition error at line %d: %s\n", line_num, line);
            free(prog);
            fclose(file);
            return NULL;
        }

        count++;
    }

    fclose(file);
    *out_count = count;
    return prog;
}

/* Part 1: forward execution starting from TARGET_ITEM_ID */
static int64_t solve_part1(const Instruction *prog, int count) {
    int64_t acc = TARGET_ITEM_ID;

    for (int i = 0; i < count; i++) {
        const Instruction *ins = &prog[i];

        if (ins->cond == COND_LT && !(acc < ins->y)) {
            continue;
        }
        if (ins->cond == COND_GT && !(acc > ins->y)) {
            continue;
        }

        acc = (ins->op == OP_ADD) ? (acc + ins->x) : (ins->x - acc);
    }

    return acc;
}

static bool ivec_init(IntervalVec *v, int initial_cap) {
    v->data = malloc((size_t)initial_cap * sizeof(Interval));
    if (v->data == NULL) {
        return false;
    }
    v->count = 0;
    v->cap = initial_cap;
    return true;
}

static void ivec_free(IntervalVec *v) {
    free(v->data);
    v->data = NULL;
    v->count = 0;
    v->cap = 0;
}

static inline bool ivec_push(IntervalVec *v, int64_t l, int64_t r) {
    if (l > r) {
        return true;
    }
    if (v->count == v->cap) {
        int new_cap = v->cap * 2;
        Interval *temp = realloc(v->data, (size_t)new_cap * sizeof(Interval));
        if (temp == NULL) {
            return false;
        }
        v->data = temp;
        v->cap = new_cap;
    }
    v->data[v->count].l = l;
    v->data[v->count].r = r;
    v->count++;
    return true;
}

/* Appends [l, r] to out, coalescing with the last interval if overlapping/adjacent */
static inline bool ivec_push_coalesced(IntervalVec *out, int64_t l, int64_t r) {
    if (out->count > 0 && l <= out->data[out->count - 1].r + 1) {
        if (r > out->data[out->count - 1].r) {
            out->data[out->count - 1].r = r;
        }
        return true;
    }
    return ivec_push(out, l, r);
}

/* Merges two sorted, disjoint IntervalVecs into out with adjacent coalescing */
static bool merge_sorted_intervals(const IntervalVec *a, const IntervalVec *b, IntervalVec *out) {
    out->count = 0;
    int i = 0;
    int j = 0;

    while (i < a->count && j < b->count) {
        Interval pick;
        if (a->data[i].l <= b->data[j].l) {
            pick = a->data[i++];
        } else {
            pick = b->data[j++];
        }
        if (!ivec_push_coalesced(out, pick.l, pick.r)) {
            return false;
        }
    }

    while (i < a->count) {
        if (!ivec_push_coalesced(out, a->data[i].l, a->data[i].r)) {
            return false;
        }
        i++;
    }

    while (j < b->count) {
        if (!ivec_push_coalesced(out, b->data[j].l, b->data[j].r)) {
            return false;
        }
        j++;
    }

    return true;
}

/* Part 2: linear-time backward interval propagation from final acc == 2026 */
static int64_t solve_part2(const Instruction *prog, int count) {
    if (count <= 0) {
        return 0;
    }

    IntervalVec curr, next, branch_true, branch_false;
    if (!ivec_init(&curr, 64) ||
        !ivec_init(&next, 64) ||
        !ivec_init(&branch_true, 64) ||
        !ivec_init(&branch_false, 64)) {
        ivec_free(&curr);
        ivec_free(&next);
        ivec_free(&branch_true);
        ivec_free(&branch_false);
        return 0;
    }

    ivec_push(&curr, TARGET_ITEM_ID, TARGET_ITEM_ID);

    for (int i = count - 1; i >= 0; i--) {
        const Instruction *ins = &prog[i];
        branch_true.count = 0;
        branch_false.count = 0;

        /* Branch 1: condition succeeded -> invert affine transformation in sorted order */
        if (ins->op == OP_ADD) {
            for (int k = 0; k < curr.count; k++) {
                int64_t tl = curr.data[k].l - ins->x;
                int64_t tr = curr.data[k].r - ins->x;

                if (ins->cond == COND_LT && tr > ins->y - 1) {
                    tr = ins->y - 1;
                } else if (ins->cond == COND_GT && tl < ins->y + 1) {
                    tl = ins->y + 1;
                }

                if (!ivec_push(&branch_true, tl, tr)) {
                    goto fail;
                }
            }
        } else {
            /* X - acc reverses order, so iterate backward to keep branch_true sorted */
            for (int k = curr.count - 1; k >= 0; k--) {
                int64_t tl = ins->x - curr.data[k].r;
                int64_t tr = ins->x - curr.data[k].l;

                if (ins->cond == COND_LT && tr > ins->y - 1) {
                    tr = ins->y - 1;
                } else if (ins->cond == COND_GT && tl < ins->y + 1) {
                    tl = ins->y + 1;
                }

                if (!ivec_push(&branch_true, tl, tr)) {
                    goto fail;
                }
            }
        }

        /* Branch 2: condition failed -> identity map restricted to complement domain */
        if (ins->cond != COND_NONE) {
            for (int k = 0; k < curr.count; k++) {
                int64_t fl = curr.data[k].l;
                int64_t fr = curr.data[k].r;

                if (ins->cond == COND_LT && fl < ins->y) {
                    fl = ins->y;
                } else if (ins->cond == COND_GT && fr > ins->y) {
                    fr = ins->y;
                }

                if (!ivec_push(&branch_false, fl, fr)) {
                    goto fail;
                }
            }
        }

        if (!merge_sorted_intervals(&branch_true, &branch_false, &next)) {
            goto fail;
        }

        IntervalVec tmp = curr;
        curr = next;
        next = tmp;
    }

    int64_t total_ids = 0;
    for (int k = 0; k < curr.count; k++) {
        total_ids += curr.data[k].r - curr.data[k].l + 1;
    }

    ivec_free(&curr);
    ivec_free(&next);
    ivec_free(&branch_true);
    ivec_free(&branch_false);
    return total_ids;

fail:
    ivec_free(&curr);
    ivec_free(&next);
    ivec_free(&branch_true);
    ivec_free(&branch_false);
    return 0;
}

int main(void) {
    int count = 0;
    Instruction *prog = load_program("input.txt", &count);
    if (prog == NULL) {
        return 1;
    }

    int64_t part1 = solve_part1(prog, count);
    printf("Part 1: %" PRId64 "\n", part1);
    fflush(stdout);

    int64_t part2 = solve_part2(prog, count);
    printf("Part 2: %" PRId64 "\n", part2);

    free(prog);
    return 0;
}
