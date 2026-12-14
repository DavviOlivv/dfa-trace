#include "dfa.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char *c17_strdup(const char *s) {
    size_t len;
    char *copy;

    if (s == NULL) {
        return NULL;
    }

    len = strlen(s);
    copy = malloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, s, len + 1);
    return copy;
}

Dfa *dfa_create(void) {
    Dfa *dfa = calloc(1, sizeof(*dfa));
    size_t i;

    if (dfa == NULL) {
        return NULL;
    }

    for (i = 0; i < 256; ++i) {
        dfa->symbol_map[i] = -1;
    }

    return dfa;
}

void dfa_destroy(Dfa *dfa) {
    size_t i;

    if (dfa == NULL) {
        return;
    }

    if (dfa->state_names != NULL) {
        for (i = 0; i < dfa->num_states; ++i) {
            free(dfa->state_names[i]);
        }
        free(dfa->state_names);
    }

    free(dfa->is_accept);
    free(dfa->alphabet);
    free(dfa->transitions);
    free(dfa);
}

int dfa_find_state(const Dfa *dfa, const char *name) {
    size_t i;

    if (dfa == NULL || name == NULL) {
        return -1;
    }

    for (i = 0; i < dfa->num_states; ++i) {
        if (strcmp(dfa->state_names[i], name) == 0) {
            return (int)i;
        }
    }

    return -1;
}

int dfa_find_symbol(const Dfa *dfa, char symbol) {
    if (dfa == NULL) {
        return -1;
    }

    return dfa->symbol_map[(unsigned char)symbol];
}

bool dfa_add_state(Dfa *dfa, const char *name, size_t *out_index) {
    char *name_copy;

    if (dfa == NULL || name == NULL || name[0] == '\0') {
        return false;
    }

    if (dfa->transitions != NULL) {
        return false;
    }

    if (dfa_find_state(dfa, name) >= 0) {
        return false;
    }

    if (dfa->num_states >= (size_t)INT_MAX) {
        return false;
    }

    if (dfa->num_states == dfa->states_cap) {
        size_t new_cap = (dfa->states_cap == 0) ? 8 : dfa->states_cap * 2;
        char **new_names;
        bool *new_accept;

        if (new_cap < dfa->states_cap || new_cap > SIZE_MAX / sizeof(*new_names)) {
            return false;
        }

        new_names = realloc(dfa->state_names, new_cap * sizeof(*new_names));
        if (new_names == NULL) {
            return false;
        }
        /* Keep num_states and states_cap unchanged if the second realloc fails;
         * state_names still holds all existing pointers and is freed in dfa_destroy. */
        dfa->state_names = new_names;

        new_accept = realloc(dfa->is_accept, new_cap * sizeof(*new_accept));
        if (new_accept == NULL) {
            return false;
        }
        dfa->is_accept = new_accept;
        dfa->states_cap = new_cap;
    }

    name_copy = c17_strdup(name);
    if (name_copy == NULL) {
        return false;
    }

    dfa->state_names[dfa->num_states] = name_copy;
    dfa->is_accept[dfa->num_states] = false;

    if (out_index != NULL) {
        *out_index = dfa->num_states;
    }

    dfa->num_states++;
    return true;
}

bool dfa_add_symbol(Dfa *dfa, char symbol, size_t *out_index) {
    unsigned char uc = (unsigned char)symbol;

    if (dfa == NULL || dfa->transitions != NULL) {
        return false;
    }

    if (dfa->symbol_map[uc] >= 0) {
        return false;
    }

    if (dfa->num_symbols >= 256) {
        return false;
    }

    if (dfa->num_symbols == dfa->symbols_cap) {
        size_t new_cap = (dfa->symbols_cap == 0) ? 8 : dfa->symbols_cap * 2;
        char *new_alpha;

        if (new_cap > 256) {
            new_cap = 256;
        }
        if (new_cap <= dfa->symbols_cap) {
            return false;
        }

        new_alpha = realloc(dfa->alphabet, new_cap * sizeof(*new_alpha));
        if (new_alpha == NULL) {
            return false;
        }

        dfa->alphabet = new_alpha;
        dfa->symbols_cap = new_cap;
    }

    dfa->alphabet[dfa->num_symbols] = symbol;
    dfa->symbol_map[uc] = (int)dfa->num_symbols;

    if (out_index != NULL) {
        *out_index = dfa->num_symbols;
    }

    dfa->num_symbols++;
    return true;
}

bool dfa_finalize_table(Dfa *dfa) {
    size_t total_cells;
    size_t i;

    if (dfa == NULL || dfa->num_states == 0 || dfa->num_symbols == 0) {
        return false;
    }

    if (dfa->transitions != NULL) {
        return false;
    }

    if (dfa->num_states > SIZE_MAX / dfa->num_symbols) {
        return false;
    }
    total_cells = dfa->num_states * dfa->num_symbols;

    if (total_cells > SIZE_MAX / sizeof(*dfa->transitions)) {
        return false;
    }

    dfa->transitions = malloc(total_cells * sizeof(*dfa->transitions));
    if (dfa->transitions == NULL) {
        return false;
    }

    for (i = 0; i < total_cells; ++i) {
        dfa->transitions[i] = DFA_NO_TRANSITION;
    }

    return true;
}

bool dfa_set_initial(Dfa *dfa, size_t state_index) {
    if (dfa == NULL || state_index >= dfa->num_states) {
        return false;
    }

    dfa->initial_state = state_index;
    dfa->has_initial = true;
    return true;
}

bool dfa_set_accept(Dfa *dfa, size_t state_index, bool accept) {
    if (dfa == NULL || state_index >= dfa->num_states) {
        return false;
    }

    dfa->is_accept[state_index] = accept;
    return true;
}

int dfa_add_transition(Dfa *dfa, size_t from_state, char symbol, size_t to_state) {
    int sym_idx;
    size_t cell;

    if (dfa == NULL || dfa->transitions == NULL) {
        return -1;
    }

    if (from_state >= dfa->num_states || to_state >= dfa->num_states) {
        return -1;
    }

    sym_idx = dfa_find_symbol(dfa, symbol);
    if (sym_idx < 0) {
        return -1;
    }

    cell = from_state * dfa->num_symbols + (size_t)sym_idx;
    if (dfa->transitions[cell] != DFA_NO_TRANSITION) {
        return -2;
    }

    dfa->transitions[cell] = (int)to_state;
    return 0;
}

const char *dfa_state_name(const Dfa *dfa, size_t index) {
    if (dfa == NULL || index >= dfa->num_states) {
        return NULL;
    }

    return dfa->state_names[index];
}

size_t dfa_state_count(const Dfa *dfa) {
    if (dfa == NULL) {
        return 0;
    }
    return dfa->num_states;
}

size_t dfa_symbol_count(const Dfa *dfa) {
    if (dfa == NULL) {
        return 0;
    }
    return dfa->num_symbols;
}

size_t dfa_initial_state(const Dfa *dfa) {
    if (dfa == NULL) {
        return 0;
    }
    return dfa->initial_state;
}

bool dfa_is_accept_state(const Dfa *dfa, size_t index) {
    if (dfa == NULL || index >= dfa->num_states) {
        return false;
    }
    return dfa->is_accept[index];
}

bool dfa_find_missing_transition(const Dfa *dfa, size_t *out_state, char *out_symbol) {
    size_t s;
    size_t sym;

    if (dfa == NULL || dfa->transitions == NULL) {
        return true;
    }

    for (s = 0; s < dfa->num_states; ++s) {
        for (sym = 0; sym < dfa->num_symbols; ++sym) {
            if (dfa->transitions[s * dfa->num_symbols + sym] == DFA_NO_TRANSITION) {
                if (out_state != NULL) {
                    *out_state = s;
                }
                if (out_symbol != NULL) {
                    *out_symbol = dfa->alphabet[sym];
                }
                return true;
            }
        }
    }

    return false;
}

bool dfa_is_total(const Dfa *dfa) {
    return !dfa_find_missing_transition(dfa, NULL, NULL);
}

bool dfa_simulate(const Dfa *dfa,
                  const char *input,
                  DfaResult *result,
                  DfaStepFn on_step,
                  void *user_data) {
    size_t current;
    size_t pos;

    if (dfa == NULL || input == NULL || result == NULL ||
        !dfa->has_initial || dfa->transitions == NULL) {
        return false;
    }

    current = dfa->initial_state;
    pos = 0;

    result->steps_executed = 0;
    result->invalid_symbol = '\0';
    result->error_pos = 0;

    while (input[pos] != '\0') {
        char ch = input[pos];
        int sym_idx = dfa_find_symbol(dfa, ch);
        int next_state;

        if (sym_idx < 0) {
            result->status = DFA_STATUS_INVALID_SYMBOL;
            result->final_state = current;
            result->invalid_symbol = ch;
            result->error_pos = pos;
            return true;
        }

        next_state = dfa->transitions[current * dfa->num_symbols + (size_t)sym_idx];
        if (on_step != NULL) {
            if (!on_step(current, ch, next_state, pos, user_data)) {
                return false;
            }
        }

        if (next_state == DFA_NO_TRANSITION) {
            result->status = DFA_STATUS_REJECTED_NO_TRANSITION;
            result->final_state = current;
            result->invalid_symbol = ch;
            result->error_pos = pos;
            return true;
        }

        current = (size_t)next_state;
        result->steps_executed++;
        pos++;
    }

    result->final_state = current;
    result->status = dfa->is_accept[current] ? DFA_STATUS_ACCEPTED : DFA_STATUS_REJECTED;
    return true;
}
