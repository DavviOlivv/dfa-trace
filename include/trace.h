#ifndef DFA_TRACE_TRACE_H
#define DFA_TRACE_TRACE_H

#include "dfa.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct DfaTraceStep {
    size_t from_state;
    int to_state;
    char symbol;
    size_t position;
} DfaTraceStep;

typedef struct DfaTrace {
    DfaTraceStep *steps;
    size_t count;
    size_t capacity;
} DfaTrace;

void dfa_trace_init(DfaTrace *trace);
void dfa_trace_free(DfaTrace *trace);

bool dfa_trace_record(size_t from_state,
                      char symbol,
                      int to_state,
                      size_t position,
                      void *user_data);

void dfa_trace_print(FILE *out,
                     FILE *err_out,
                     const Dfa *dfa,
                     const char *input,
                     const DfaTrace *trace,
                     const DfaResult *result,
                     bool show_trace);

#endif /* DFA_TRACE_TRACE_H */
