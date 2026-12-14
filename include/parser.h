#ifndef DFA_TRACE_PARSER_H
#define DFA_TRACE_PARSER_H

#include "dfa.h"

#include <stdbool.h>
#include <stddef.h>

typedef enum ParserErrorCode {
    PARSER_OK = 0,
    PARSER_ERR_IO,
    PARSER_ERR_EMPTY_FILE,
    PARSER_ERR_SYNTAX,
    PARSER_ERR_DUPLICATE_SECTION,
    PARSER_ERR_MISSING_SECTION,
    PARSER_ERR_INVALID_STATE,
    PARSER_ERR_DUPLICATE_STATE,
    PARSER_ERR_INVALID_SYMBOL,
    PARSER_ERR_DUPLICATE_SYMBOL,
    PARSER_ERR_UNKNOWN_STATE,
    PARSER_ERR_UNKNOWN_SYMBOL,
    PARSER_ERR_DUPLICATE_TRANSITION,
    PARSER_ERR_OOM
} ParserErrorCode;

typedef struct ParserError {
    ParserErrorCode code;
    size_t line;
    char message[256];
} ParserError;

bool dfa_parse_file(const char *path, Dfa **out_dfa, ParserError *err);
bool dfa_parse_string(const char *source, Dfa **out_dfa, ParserError *err);

#endif /* DFA_TRACE_PARSER_H */
