#include "trace.h"

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>

void dfa_trace_init(DfaTrace *trace) {
    if (trace == NULL) {
        return;
    }

    trace->steps = NULL;
    trace->count = 0;
    trace->capacity = 0;
}

void dfa_trace_free(DfaTrace *trace) {
    if (trace == NULL) {
        return;
    }

    free(trace->steps);
    trace->steps = NULL;
    trace->count = 0;
    trace->capacity = 0;
}

bool dfa_trace_record(size_t from_state,
                      char symbol,
                      int to_state,
                      size_t position,
                      void *user_data) {
    DfaTrace *trace = (DfaTrace *)user_data;

    if (trace == NULL) {
        return false;
    }

    if (trace->count == trace->capacity) {
        size_t new_cap = (trace->capacity == 0) ? 16 : trace->capacity * 2;
        DfaTraceStep *new_steps;

        if (new_cap < trace->capacity || new_cap > SIZE_MAX / sizeof(*new_steps)) {
            return false;
        }

        new_steps = realloc(trace->steps, new_cap * sizeof(*new_steps));
        if (new_steps == NULL) {
            return false;
        }

        trace->steps = new_steps;
        trace->capacity = new_cap;
    }

    trace->steps[trace->count].from_state = from_state;
    trace->steps[trace->count].to_state = to_state;
    trace->steps[trace->count].symbol = symbol;
    trace->steps[trace->count].position = position;
    trace->count++;

    return true;
}

void dfa_trace_print(FILE *out,
                     FILE *err_out,
                     const Dfa *dfa,
                     const char *input,
                     const DfaTrace *trace,
                     const DfaResult *result,
                     bool show_trace) {
    size_t i;

    if (out == NULL || err_out == NULL || dfa == NULL || input == NULL || result == NULL) {
        return;
    }

    if (show_trace && trace != NULL) {
        const char *init_name = dfa_state_name(dfa, dfa_initial_state(dfa));
        fprintf(out, "Initial state: %s\n", init_name != NULL ? init_name : "<unknown>");

        if (input[0] == '\0') {
            fprintf(out, "(empty input)\n");
        } else {
            for (i = 0; i < trace->count; ++i) {
                const DfaTraceStep *step = &trace->steps[i];
                const char *from_name = dfa_state_name(dfa, step->from_state);
                const char *to_name = (step->to_state == DFA_NO_TRANSITION)
                                          ? "<undefined>"
                                          : dfa_state_name(dfa, (size_t)step->to_state);

                fprintf(out,
                        "%s --(%c)--> %s\n",
                        from_name != NULL ? from_name : "<unknown>",
                        step->symbol,
                        to_name != NULL ? to_name : "<unknown>");
            }
        }
    }

    if (result->status == DFA_STATUS_INVALID_SYMBOL) {
        unsigned char sym = (unsigned char)result->invalid_symbol;
        if (err_out != out) {
            fflush(out);
        }
        if (isprint(sym)) {
            fprintf(err_out,
                    "Error: invalid symbol '%c' at index %zu (not in alphabet)\n",
                    result->invalid_symbol,
                    result->error_pos);
        } else {
            fprintf(err_out,
                    "Error: invalid symbol 0x%02X at index %zu (not in alphabet)\n",
                    (unsigned int)sym,
                    result->error_pos);
        }
    } else if (result->status == DFA_STATUS_REJECTED_NO_TRANSITION) {
        const char *state_name = dfa_state_name(dfa, result->final_state);
        if (err_out != out) {
            fflush(out);
        }
        fprintf(err_out,
                "Error: no transition from state '%s' on symbol '%c' at index %zu\n",
                state_name != NULL ? state_name : "<unknown>",
                result->invalid_symbol,
                result->error_pos);
    }

    if (result->status == DFA_STATUS_ACCEPTED) {
        fprintf(out, "ACCEPTED\n");
    } else {
        fprintf(out, "REJECTED\n");
    }
}
