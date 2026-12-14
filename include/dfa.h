#ifndef DFA_TRACE_DFA_H
#define DFA_TRACE_DFA_H

#include <stdbool.h>
#include <stddef.h>

#define DFA_NO_TRANSITION (-1)

typedef enum DfaStatus {
    DFA_STATUS_ACCEPTED = 0,
    DFA_STATUS_REJECTED,
    DFA_STATUS_REJECTED_NO_TRANSITION,
    DFA_STATUS_INVALID_SYMBOL
} DfaStatus;

typedef struct DfaResult {
    DfaStatus status;
    size_t final_state;
    size_t steps_executed;
    char invalid_symbol;
    size_t error_pos;
} DfaResult;

typedef struct Dfa {
    char **state_names;
    size_t num_states;
    size_t states_cap;
    bool *is_accept;
    char *alphabet;
    size_t num_symbols;
    size_t symbols_cap;
    int symbol_map[256];
    size_t initial_state;
    bool has_initial;
    int *transitions;
} Dfa;

typedef bool (*DfaStepFn)(size_t from_state,
                          char symbol,
                          int to_state,
                          size_t position,
                          void *user_data);

Dfa *dfa_create(void);
void dfa_destroy(Dfa *dfa);

bool dfa_add_state(Dfa *dfa, const char *name, size_t *out_index);
bool dfa_add_symbol(Dfa *dfa, char symbol, size_t *out_index);
bool dfa_finalize_table(Dfa *dfa);

bool dfa_set_initial(Dfa *dfa, size_t state_index);
bool dfa_set_accept(Dfa *dfa, size_t state_index, bool accept);
int dfa_add_transition(Dfa *dfa, size_t from_state, char symbol, size_t to_state);

int dfa_find_state(const Dfa *dfa, const char *name);
int dfa_find_symbol(const Dfa *dfa, char symbol);

const char *dfa_state_name(const Dfa *dfa, size_t index);
size_t dfa_state_count(const Dfa *dfa);
size_t dfa_symbol_count(const Dfa *dfa);
size_t dfa_initial_state(const Dfa *dfa);
bool dfa_is_accept_state(const Dfa *dfa, size_t index);

bool dfa_find_missing_transition(const Dfa *dfa, size_t *out_state, char *out_symbol);
bool dfa_is_total(const Dfa *dfa);

bool dfa_simulate(const Dfa *dfa,
                  const char *input,
                  DfaResult *result,
                  DfaStepFn on_step,
                  void *user_data);

#endif /* DFA_TRACE_DFA_H */
