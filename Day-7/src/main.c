/*
 * Advent of Code 2026 - Day 7: Lava Flows
 *
 * Resolves 2D coordinates defined by absolute positions, relative offsets,
 * and midpoints via bidirectional propagation and Gauss-Jordan elimination:
 * - Part 1: finds the (X, Y) coordinates of the SHOVEL location.
 * - Part 2: solves the coupled linear system to find the coordinates of X.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE_LEN 1024

/* Represents a named 2D point on the map */
typedef struct {
    char name[32];
    long long x;
    long long y;
    bool resolved;
} Location;

/* Represents a single linear equation linking up to three locations */
typedef struct {
    int type;       /* 1 = "at", 2 = "from", 3 = "between" */
    int target;     /* index in locs of the left-hand side location */
    int src1;       /* index in locs of first right-hand side location */
    int src2;       /* index in locs of second right-hand side location */
    long long dx;   /* absolute X (type 1) or X offset (type 2) */
    long long dy;   /* absolute Y (type 1) or Y offset (type 2) */
} Rule;

/* Returns the absolute value of a double */
static inline double abs_double(double val) {
    return (val < 0.0) ? -val : val;
}

/* Rounds a floating-point coordinate to the nearest 64-bit signed integer */
static inline long long round_to_ll(double val) {
    return (val >= 0.0) ? (long long)(val + 0.5) : (long long)(val - 0.5);
}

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

/* Searches 'locs' for 'name' and returns its index, or -1 if not found */
int find_location_index(const Location *locs, int loc_count, const char *name) {
    for (int i = 0; i < loc_count; i++) {
        if (strcmp(locs[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

/* Returns the index of 'name' in 'locs', creating a new unresolved entry if absent */
int get_or_add_location(Location *locs, int *loc_count, const char *name) {
    int existing = find_location_index(locs, *loc_count, name);
    if (existing != -1) {
        return existing;
    }

    int idx = (*loc_count)++;
    strcpy(locs[idx].name, name);
    locs[idx].x = 0;
    locs[idx].y = 0;
    locs[idx].resolved = false;
    return idx;
}

/*
 * Parses all instructions into a Location array (*out_locs) and a Rule array (returned).
 * Caller must free both the returned Rule* pointer and *out_locs.
 */
Rule *parse_instructions(char * const *lines, int line_count,
                         Location **out_locs, int *out_loc_count, int *out_rule_count) {
    int max_locs = line_count * 3 + 4;
    Location *locs = malloc((size_t)max_locs * sizeof(Location));
    Rule *rules = malloc((size_t)line_count * sizeof(Rule));
    if (locs == NULL || rules == NULL) {
        perror("Memory allocation failed during parsing");
        free(locs);
        free(rules);
        return NULL;
    }

    int loc_count = 0;
    int rule_count = 0;

    for (int i = 0; i < line_count; i++) {
        char target[32];
        char src1[32];
        char src2[32];
        long long val_x = 0;
        long long val_y = 0;

        if (sscanf(lines[i], "%31s is at %lld,%lld", target, &val_x, &val_y) == 3) {
            int u = get_or_add_location(locs, &loc_count, target);
            locs[u].x = val_x;
            locs[u].y = val_y;
            locs[u].resolved = true;

            rules[rule_count].type = 1;
            rules[rule_count].target = u;
            rules[rule_count].src1 = -1;
            rules[rule_count].src2 = -1;
            rules[rule_count].dx = val_x;
            rules[rule_count].dy = val_y;
            rule_count++;
        } else if (sscanf(lines[i], "%31s is %lld,%lld from %31s", target, &val_x, &val_y, src1) == 4) {
            int u = get_or_add_location(locs, &loc_count, target);
            int v1 = get_or_add_location(locs, &loc_count, src1);

            rules[rule_count].type = 2;
            rules[rule_count].target = u;
            rules[rule_count].src1 = v1;
            rules[rule_count].src2 = -1;
            rules[rule_count].dx = val_x;
            rules[rule_count].dy = val_y;
            rule_count++;
        } else if (sscanf(lines[i], "%31s is between %31s and %31s", target, src1, src2) == 3) {
            int u = get_or_add_location(locs, &loc_count, target);
            int v1 = get_or_add_location(locs, &loc_count, src1);
            int v2 = get_or_add_location(locs, &loc_count, src2);

            rules[rule_count].type = 3;
            rules[rule_count].target = u;
            rules[rule_count].src1 = v1;
            rules[rule_count].src2 = v2;
            rules[rule_count].dx = 0;
            rules[rule_count].dy = 0;
            rule_count++;
        }
    }

    *out_locs = locs;
    *out_loc_count = loc_count;
    *out_rule_count = rule_count;
    return rules;
}

/*
 * Repeatedly sweeps through all rules, solving equations both forward and backward
 * whenever only a single unknown remains in an equation.
 */
void resolve_all_locations(Location *locs, const Rule *rules, int rule_count) {
    bool progress = true;

    while (progress) {
        progress = false;

        for (int i = 0; i < rule_count; i++) {
            int t = rules[i].target;
            int s1 = rules[i].src1;
            int s2 = rules[i].src2;

            if (rules[i].type == 2) {
                /* Forward: target = src1 + (dx, dy) */
                if (locs[s1].resolved && !locs[t].resolved) {
                    locs[t].x = locs[s1].x + rules[i].dx;
                    locs[t].y = locs[s1].y + rules[i].dy;
                    locs[t].resolved = true;
                    progress = true;
                } else if (locs[t].resolved && !locs[s1].resolved) {
                    /* Backward: src1 = target - (dx, dy) */
                    locs[s1].x = locs[t].x - rules[i].dx;
                    locs[s1].y = locs[t].y - rules[i].dy;
                    locs[s1].resolved = true;
                    progress = true;
                }
            } else if (rules[i].type == 3) {
                /* Forward: target = (src1 + src2) / 2 */
                if (locs[s1].resolved && locs[s2].resolved && !locs[t].resolved) {
                    locs[t].x = (locs[s1].x + locs[s2].x) / 2;
                    locs[t].y = (locs[s1].y + locs[s2].y) / 2;
                    locs[t].resolved = true;
                    progress = true;
                } else if (locs[t].resolved && locs[s1].resolved && !locs[s2].resolved) {
                    /* Backward 1: src2 = 2 * target - src1 */
                    locs[s2].x = 2 * locs[t].x - locs[s1].x;
                    locs[s2].y = 2 * locs[t].y - locs[s1].y;
                    locs[s2].resolved = true;
                    progress = true;
                } else if (locs[t].resolved && locs[s2].resolved && !locs[s1].resolved) {
                    /* Backward 2: src1 = 2 * target - src2 */
                    locs[s1].x = 2 * locs[t].x - locs[s2].x;
                    locs[s1].y = 2 * locs[t].y - locs[s2].y;
                    locs[s1].resolved = true;
                    progress = true;
                }
            }
        }
    }
}

/*
 * Solves a coupled system of linear equations around 'target_idx' by extracting
 * its connected component via BFS and applying Gauss-Jordan elimination on a flat
 * 1D augmented matrix (variable column 0 corresponds to 'target_idx').
 */
void solve_coupled_system(Location *locs, int loc_count,
                          const Rule *rules, int rule_count, int target_idx) {
    if (target_idx < 0 || locs[target_idx].resolved) {
        return;
    }

    int *var_id = malloc((size_t)loc_count * sizeof(int));
    int *queue = malloc((size_t)loc_count * sizeof(int));
    bool *rule_used = calloc((size_t)rule_count, sizeof(bool));
    if (var_id == NULL || queue == NULL || rule_used == NULL) {
        perror("Linear solver buffer allocation failed");
        free(var_id);
        free(queue);
        free(rule_used);
        return;
    }

    for (int i = 0; i < loc_count; i++) {
        var_id[i] = -1;
    }

    /* 1. BFS to gather all unresolved unknowns and equations in target_idx's component */
    var_id[target_idx] = 0;
    int comp_vars = 1;
    int head = 0;
    int tail = 0;
    queue[tail++] = target_idx;

    while (head < tail) {
        int u = queue[head++];

        for (int r = 0; r < rule_count; r++) {
            if (rule_used[r] || rules[r].type == 1) {
                continue;
            }

            int participants[3] = {rules[r].target, rules[r].src1, rules[r].src2};
            bool touches_u = false;
            for (int k = 0; k < 3; k++) {
                if (participants[k] == u) {
                    touches_u = true;
                    break;
                }
            }

            if (!touches_u) {
                continue;
            }

            rule_used[r] = true;
            for (int k = 0; k < 3; k++) {
                int p = participants[k];
                if (p != -1 && !locs[p].resolved && var_id[p] == -1) {
                    var_id[p] = comp_vars++;
                    queue[tail++] = p;
                }
            }
        }
    }

    int comp_rules = 0;
    for (int r = 0; r < rule_count; r++) {
        if (rule_used[r]) {
            comp_rules++;
        }
    }

    if (comp_rules == 0) {
        free(var_id);
        free(queue);
        free(rule_used);
        return;
    }

    /*
     * 2. Build flat augmented matrix:
     *    columns [0 .. comp_vars - 1] = coefficients of unresolved variables
     *    column  [comp_vars]          = right-hand side constant for X
     *    column  [comp_vars + 1]      = right-hand side constant for Y
     */
    int cols = comp_vars + 2;
    double *mat = calloc((size_t)comp_rules * (size_t)cols, sizeof(double));
    if (mat == NULL) {
        perror("Matrix allocation failed");
        free(var_id);
        free(queue);
        free(rule_used);
        return;
    }

    #define MAT(r, c) mat[(size_t)(r) * (size_t)cols + (size_t)(c)]

    int row = 0;
    for (int r = 0; r < rule_count; r++) {
        if (!rule_used[r]) {
            continue;
        }

        int t = rules[r].target;
        int s1 = rules[r].src1;
        int s2 = rules[r].src2;

        if (rules[r].type == 2) {
            /* Equation: target - src1 = (dx, dy) */
            if (!locs[t].resolved) {
                MAT(row, var_id[t]) += 1.0;
            } else {
                MAT(row, comp_vars) -= (double)locs[t].x;
                MAT(row, comp_vars + 1) -= (double)locs[t].y;
            }

            if (!locs[s1].resolved) {
                MAT(row, var_id[s1]) -= 1.0;
            } else {
                MAT(row, comp_vars) += (double)locs[s1].x;
                MAT(row, comp_vars + 1) += (double)locs[s1].y;
            }

            MAT(row, comp_vars) += (double)rules[r].dx;
            MAT(row, comp_vars + 1) += (double)rules[r].dy;
        } else if (rules[r].type == 3) {
            /* Equation: 2 * target - src1 - src2 = (0, 0) */
            if (!locs[t].resolved) {
                MAT(row, var_id[t]) += 2.0;
            } else {
                MAT(row, comp_vars) -= 2.0 * (double)locs[t].x;
                MAT(row, comp_vars + 1) -= 2.0 * (double)locs[t].y;
            }

            if (!locs[s1].resolved) {
                MAT(row, var_id[s1]) -= 1.0;
            } else {
                MAT(row, comp_vars) += (double)locs[s1].x;
                MAT(row, comp_vars + 1) += (double)locs[s1].y;
            }

            if (!locs[s2].resolved) {
                MAT(row, var_id[s2]) -= 1.0;
            } else {
                MAT(row, comp_vars) += (double)locs[s2].x;
                MAT(row, comp_vars + 1) += (double)locs[s2].y;
            }
        }

        row++;
    }

    /* 3. Gauss-Jordan elimination with partial pivoting */
    int pivot_row = 0;
    for (int col = 0; col < comp_vars && pivot_row < comp_rules; col++) {
        int best = pivot_row;
        double best_abs = abs_double(MAT(best, col));
        for (int r = pivot_row + 1; r < comp_rules; r++) {
            double v = abs_double(MAT(r, col));
            if (v > best_abs) {
                best_abs = v;
                best = r;
            }
        }

        if (best_abs < 1e-9) {
            continue;
        }

        if (best != pivot_row) {
            for (int c = col; c < cols; c++) {
                double tmp = MAT(pivot_row, c);
                MAT(pivot_row, c) = MAT(best, c);
                MAT(best, c) = tmp;
            }
        }

        double pivot_val = MAT(pivot_row, col);
        for (int c = col; c < cols; c++) {
            MAT(pivot_row, c) /= pivot_val;
        }

        for (int r = 0; r < comp_rules; r++) {
            if (r == pivot_row) {
                continue;
            }
            double factor = MAT(r, col);
            if (abs_double(factor) < 1e-12) {
                continue;
            }
            for (int c = col; c < cols; c++) {
                MAT(r, c) -= factor * MAT(pivot_row, c);
            }
        }

        pivot_row++;
    }

    /* 4. Extract solved coordinates for variable 0 (target_idx) if uniquely determined */
    if (pivot_row > 0 && abs_double(MAT(0, 0) - 1.0) < 1e-6) {
        bool unique = true;
        for (int c = 1; c < comp_vars; c++) {
            if (abs_double(MAT(0, c)) > 1e-6) {
                unique = false;
                break;
            }
        }
        if (unique) {
            locs[target_idx].x = round_to_ll(MAT(0, comp_vars));
            locs[target_idx].y = round_to_ll(MAT(0, comp_vars + 1));
            locs[target_idx].resolved = true;
        }
    }

    #undef MAT

    free(mat);
    free(var_id);
    free(queue);
    free(rule_used);
}

/* Part 1: retrieve the resolved (X, Y) coordinates of SHOVEL */
void solve_part1(const Location *locs, int loc_count, long long *out_x, long long *out_y) {
    int idx = find_location_index(locs, loc_count, "SHOVEL");
    if (idx != -1 && locs[idx].resolved) {
        *out_x = locs[idx].x;
        *out_y = locs[idx].y;
    }
}

/* Part 2: solve the coupled equation system for X and retrieve its (X, Y) coordinates */
void solve_part2(Location *locs, int loc_count, const Rule *rules, int rule_count,
                 long long *out_x, long long *out_y) {
    int idx = find_location_index(locs, loc_count, "X");
    if (idx == -1) {
        return;
    }

    solve_coupled_system(locs, loc_count, rules, rule_count, idx);

    if (locs[idx].resolved) {
        *out_x = locs[idx].x;
        *out_y = locs[idx].y;
    }
}

int main(void) {
    int line_count = 0;
    char **lines = read_lines("input.txt", &line_count);
    if (lines == NULL) {
        return 1;
    }

    Location *locs = NULL;
    int loc_count = 0;
    int rule_count = 0;
    Rule *rules = parse_instructions(lines, line_count, &locs, &loc_count, &rule_count);
    if (rules == NULL) {
        free_lines(lines, line_count);
        return 1;
    }

    resolve_all_locations(locs, rules, rule_count);

    long long part1_x = 0;
    long long part1_y = 0;
    long long part2_x = 0;
    long long part2_y = 0;

    solve_part1(locs, loc_count, &part1_x, &part1_y);
    solve_part2(locs, loc_count, rules, rule_count, &part2_x, &part2_y);

    printf("Part 1: %lld,%lld\n", part1_x, part1_y);
    printf("Part 2: %lld,%lld\n", part2_x, part2_y);

    free(rules);
    free(locs);
    free_lines(lines, line_count);
    return 0;
}
