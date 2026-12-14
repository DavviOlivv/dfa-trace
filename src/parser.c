#include "parser.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct RawTransition {
    char *from;
    char *to;
    char symbol;
    size_t line;
} RawTransition;

typedef struct RawSpec {
    bool has_states;
    char *states_val;
    size_t states_line;

    bool has_alphabet;
    char *alphabet_val;
    size_t alphabet_line;

    bool has_initial;
    char *initial_val;
    size_t initial_line;

    bool has_accept;
    char *accept_val;
    size_t accept_line;

    bool has_transitions;
    size_t transitions_line;

    RawTransition *transitions;
    size_t num_transitions;
    size_t transitions_cap;
} RawSpec;

static void set_error(ParserError *err, ParserErrorCode code, size_t line, const char *fmt, ...) {
    va_list args;

    if (err == NULL) {
        return;
    }

    err->code = code;
    err->line = line;

    va_start(args, fmt);
    vsnprintf(err->message, sizeof(err->message), fmt, args);
    va_end(args);
}

static char *dup_range(const char *start, size_t len) {
    char *out = malloc(len + 1);
    if (out == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(out, start, len);
    }
    out[len] = '\0';
    return out;
}

static void trim_span(const char *str, size_t len, const char **out_start, size_t *out_len) {
    size_t start = 0;
    size_t end = len;

    while (start < end && isspace((unsigned char)str[start])) {
        start++;
    }
    while (end > start && isspace((unsigned char)str[end - 1])) {
        end--;
    }

    *out_start = str + start;
    *out_len = end - start;
}

static bool has_internal_whitespace(const char *s, size_t len) {
    size_t i;
    for (i = 0; i < len; ++i) {
        if (isspace((unsigned char)s[i])) {
            return true;
        }
    }
    return false;
}

static bool is_valid_state_token(const char *s, size_t len) {
    size_t i;
    if (len == 0) {
        return false;
    }
    for (i = 0; i < len; ++i) {
        unsigned char uc = (unsigned char)s[i];
        if (uc > 127 || !isprint(uc) || isspace(uc) || uc == ',' || uc == '#' || uc == ':') {
            return false;
        }
        if (i + 1 < len && s[i] == '-' && s[i + 1] == '>') {
            return false;
        }
    }
    return true;
}

static bool is_valid_alphabet_symbol(char c) {
    unsigned char uc = (unsigned char)c;
    if (uc > 127 || !isprint(uc) || isspace(uc) || c == ',' || c == '#') {
        return false;
    }
    return true;
}

static void raw_spec_free(RawSpec *spec) {
    size_t i;

    if (spec == NULL) {
        return;
    }

    free(spec->states_val);
    free(spec->alphabet_val);
    free(spec->initial_val);
    free(spec->accept_val);

    if (spec->transitions != NULL) {
        for (i = 0; i < spec->num_transitions; ++i) {
            free(spec->transitions[i].from);
            free(spec->transitions[i].to);
        }
        free(spec->transitions);
    }
}

static bool match_section_prefix(const char *line,
                                 size_t len,
                                 const char *key,
                                 const char **out_rest,
                                 size_t *out_rest_len) {
    size_t key_len = strlen(key);
    const char *trimmed;
    size_t trimmed_len;

    if (len <= key_len) {
        return false;
    }
    if (strncmp(line, key, key_len) != 0 || line[key_len] != ':') {
        return false;
    }

    trim_span(line + key_len + 1, len - key_len - 1, &trimmed, &trimmed_len);
    *out_rest = trimmed;
    *out_rest_len = trimmed_len;
    return true;
}

static bool append_raw_transition(RawSpec *spec,
                                  const char *from_s,
                                  size_t from_len,
                                  char symbol,
                                  const char *to_s,
                                  size_t to_len,
                                  size_t line_no,
                                  ParserError *err) {
    char *from_copy;
    char *to_copy;

    if (spec->num_transitions == spec->transitions_cap) {
        size_t new_cap = (spec->transitions_cap == 0) ? 16 : spec->transitions_cap * 2;
        RawTransition *new_arr;

        if (new_cap < spec->transitions_cap || new_cap > SIZE_MAX / sizeof(*new_arr)) {
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory while storing transitions");
            return false;
        }

        new_arr = realloc(spec->transitions, new_cap * sizeof(*new_arr));
        if (new_arr == NULL) {
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory while storing transitions");
            return false;
        }
        spec->transitions = new_arr;
        spec->transitions_cap = new_cap;
    }

    from_copy = dup_range(from_s, from_len);
    to_copy = dup_range(to_s, to_len);
    if (from_copy == NULL || to_copy == NULL) {
        free(from_copy);
        free(to_copy);
        set_error(err, PARSER_ERR_OOM, line_no, "out of memory while storing transition states");
        return false;
    }

    spec->transitions[spec->num_transitions].from = from_copy;
    spec->transitions[spec->num_transitions].to = to_copy;
    spec->transitions[spec->num_transitions].symbol = symbol;
    spec->transitions[spec->num_transitions].line = line_no;
    spec->num_transitions++;
    return true;
}

static const char *find_arrow(const char *s, size_t len) {
    size_t i;
    if (len < 2) {
        return NULL;
    }
    for (i = 0; i + 1 < len; ++i) {
        if (s[i] == '-' && s[i + 1] == '>') {
            return s + i;
        }
    }
    return NULL;
}

static bool parse_transition_line(RawSpec *spec,
                                  const char *line,
                                  size_t len,
                                  size_t line_no,
                                  ParserError *err) {
    const char *arrow;
    const char *comma;
    const char *from_tok;
    size_t from_len;
    const char *sym_tok;
    size_t sym_len;
    const char *to_tok;
    size_t to_len;
    size_t lhs_len;
    size_t rhs_len;

    arrow = find_arrow(line, len);
    if (arrow == NULL ||
        find_arrow(arrow + 2, len - (size_t)(arrow - line) - 2) != NULL) {
        set_error(err,
                  PARSER_ERR_SYNTAX,
                  line_no,
                  "invalid transition syntax on line %zu (expected '<from>, <symbol> -> <to>')",
                  line_no);
        return false;
    }

    lhs_len = (size_t)(arrow - line);
    rhs_len = len - lhs_len - 2;

    comma = memchr(line, ',', lhs_len);
    if (comma == NULL ||
        memchr(comma + 1, ',', lhs_len - (size_t)(comma - line) - 1) != NULL) {
        set_error(err,
                  PARSER_ERR_SYNTAX,
                  line_no,
                  "invalid transition syntax on line %zu (expected '<from>, <symbol> -> <to>')",
                  line_no);
        return false;
    }

    trim_span(line, (size_t)(comma - line), &from_tok, &from_len);
    trim_span(comma + 1, lhs_len - (size_t)(comma - line) - 1, &sym_tok, &sym_len);
    trim_span(arrow + 2, rhs_len, &to_tok, &to_len);

    if (!is_valid_state_token(from_tok, from_len) || !is_valid_state_token(to_tok, to_len)) {
        set_error(err,
                  PARSER_ERR_INVALID_STATE,
                  line_no,
                  "invalid or empty state name in transition on line %zu",
                  line_no);
        return false;
    }

    if (sym_len != 1 || !is_valid_alphabet_symbol(sym_tok[0])) {
        set_error(err,
                  PARSER_ERR_INVALID_SYMBOL,
                  line_no,
                  "invalid symbol in transition on line %zu (must be a single printable ASCII character)",
                  line_no);
        return false;
    }

    return append_raw_transition(spec, from_tok, from_len, sym_tok[0], to_tok, to_len, line_no, err);
}

static bool parse_states_section(Dfa *dfa, const char *val, size_t line_no, ParserError *err) {
    const char *p = val;

    if (val[0] == '\0') {
        set_error(err, PARSER_ERR_INVALID_STATE, line_no, "states list on line %zu cannot be empty", line_no);
        return false;
    }

    for (;;) {
        const char *comma = strchr(p, ',');
        size_t seg_len = (comma != NULL) ? (size_t)(comma - p) : strlen(p);
        const char *tok;
        size_t tok_len;
        char *name;

        trim_span(p, seg_len, &tok, &tok_len);
        if (!is_valid_state_token(tok, tok_len)) {
            set_error(err,
                      PARSER_ERR_INVALID_STATE,
                      line_no,
                      "invalid or empty state name in 'states' on line %zu",
                      line_no);
            return false;
        }

        name = dup_range(tok, tok_len);
        if (name == NULL) {
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory reading states");
            return false;
        }

        if (dfa_find_state(dfa, name) >= 0) {
            set_error(err,
                      PARSER_ERR_DUPLICATE_STATE,
                      line_no,
                      "duplicate state '%.64s' in 'states' on line %zu",
                      name,
                      line_no);
            free(name);
            return false;
        }

        if (!dfa_add_state(dfa, name, NULL)) {
            free(name);
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory adding state");
            return false;
        }
        free(name);

        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }

    return true;
}

static bool parse_alphabet_section(Dfa *dfa, const char *val, size_t line_no, ParserError *err) {
    const char *p = val;

    if (val[0] == '\0') {
        set_error(err, PARSER_ERR_INVALID_SYMBOL, line_no, "alphabet on line %zu cannot be empty", line_no);
        return false;
    }

    for (;;) {
        const char *comma = strchr(p, ',');
        size_t seg_len = (comma != NULL) ? (size_t)(comma - p) : strlen(p);
        const char *tok;
        size_t tok_len;

        trim_span(p, seg_len, &tok, &tok_len);
        if (tok_len != 1 || !is_valid_alphabet_symbol(tok[0])) {
            set_error(err,
                      PARSER_ERR_INVALID_SYMBOL,
                      line_no,
                      "invalid symbol in 'alphabet' on line %zu (each symbol must be a single printable ASCII character)",
                      line_no);
            return false;
        }

        if (dfa_find_symbol(dfa, tok[0]) >= 0) {
            set_error(err,
                      PARSER_ERR_DUPLICATE_SYMBOL,
                      line_no,
                      "duplicate symbol '%c' in 'alphabet' on line %zu",
                      tok[0],
                      line_no);
            return false;
        }

        if (!dfa_add_symbol(dfa, tok[0], NULL)) {
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory adding alphabet symbol");
            return false;
        }

        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }

    return true;
}

static bool parse_initial_section(Dfa *dfa, const char *val, size_t line_no, ParserError *err) {
    size_t len = strlen(val);
    int idx;

    if (len == 0 || has_internal_whitespace(val, len) || strchr(val, ',') != NULL) {
        set_error(err,
                  PARSER_ERR_SYNTAX,
                  line_no,
                  "'initial' on line %zu must name exactly one state",
                  line_no);
        return false;
    }

    idx = dfa_find_state(dfa, val);
    if (idx < 0) {
        set_error(err,
                  PARSER_ERR_UNKNOWN_STATE,
                  line_no,
                  "initial state '%.64s' on line %zu is not declared in 'states'",
                  val,
                  line_no);
        return false;
    }

    if (!dfa_set_initial(dfa, (size_t)idx)) {
        set_error(err, PARSER_ERR_OOM, line_no, "failed to set initial state");
        return false;
    }

    return true;
}

static bool parse_accept_section(Dfa *dfa, const char *val, size_t line_no, ParserError *err) {
    const char *p = val;

    if (val[0] == '\0') {
        return true;
    }

    for (;;) {
        const char *comma = strchr(p, ',');
        size_t seg_len = (comma != NULL) ? (size_t)(comma - p) : strlen(p);
        const char *tok;
        size_t tok_len;
        char *name;
        int idx;

        trim_span(p, seg_len, &tok, &tok_len);
        if (!is_valid_state_token(tok, tok_len)) {
            set_error(err,
                      PARSER_ERR_INVALID_STATE,
                      line_no,
                      "invalid or empty state name in 'accept' on line %zu",
                      line_no);
            return false;
        }

        name = dup_range(tok, tok_len);
        if (name == NULL) {
            set_error(err, PARSER_ERR_OOM, line_no, "out of memory reading accept states");
            return false;
        }

        idx = dfa_find_state(dfa, name);
        if (idx < 0) {
            set_error(err,
                      PARSER_ERR_UNKNOWN_STATE,
                      line_no,
                      "accept state '%.64s' on line %zu is not declared in 'states'",
                      name,
                      line_no);
            free(name);
            return false;
        }
        free(name);

        if (!dfa_set_accept(dfa, (size_t)idx, true)) {
            set_error(err, PARSER_ERR_OOM, line_no, "failed to set accept state");
            return false;
        }

        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }

    return true;
}

static bool build_dfa_from_spec(const RawSpec *spec, Dfa **out_dfa, ParserError *err) {
    Dfa *dfa = NULL;
    size_t i;

    if (!spec->has_states) {
        set_error(err, PARSER_ERR_MISSING_SECTION, 0, "missing required section 'states:'");
        return false;
    }
    if (!spec->has_alphabet) {
        set_error(err, PARSER_ERR_MISSING_SECTION, 0, "missing required section 'alphabet:'");
        return false;
    }
    if (!spec->has_initial) {
        set_error(err, PARSER_ERR_MISSING_SECTION, 0, "missing required section 'initial:'");
        return false;
    }
    if (!spec->has_accept) {
        set_error(err, PARSER_ERR_MISSING_SECTION, 0, "missing required section 'accept:'");
        return false;
    }
    if (!spec->has_transitions) {
        set_error(err, PARSER_ERR_MISSING_SECTION, 0, "missing required section 'transitions:'");
        return false;
    }

    dfa = dfa_create();
    if (dfa == NULL) {
        set_error(err, PARSER_ERR_OOM, 0, "out of memory allocating DFA");
        return false;
    }

    if (!parse_states_section(dfa, spec->states_val, spec->states_line, err) ||
        !parse_alphabet_section(dfa, spec->alphabet_val, spec->alphabet_line, err)) {
        goto fail;
    }

    if (!dfa_finalize_table(dfa)) {
        set_error(err, PARSER_ERR_OOM, 0, "out of memory allocating transition table");
        goto fail;
    }

    if (!parse_initial_section(dfa, spec->initial_val, spec->initial_line, err) ||
        !parse_accept_section(dfa, spec->accept_val, spec->accept_line, err)) {
        goto fail;
    }

    for (i = 0; i < spec->num_transitions; ++i) {
        const RawTransition *rt = &spec->transitions[i];
        int from_idx = dfa_find_state(dfa, rt->from);
        int to_idx = dfa_find_state(dfa, rt->to);
        int sym_idx = dfa_find_symbol(dfa, rt->symbol);
        int rc;

        if (from_idx < 0) {
            set_error(err,
                      PARSER_ERR_UNKNOWN_STATE,
                      rt->line,
                      "transition source state '%.64s' on line %zu is not declared in 'states'",
                      rt->from,
                      rt->line);
            goto fail;
        }

        if (to_idx < 0) {
            set_error(err,
                      PARSER_ERR_UNKNOWN_STATE,
                      rt->line,
                      "transition target state '%.64s' on line %zu is not declared in 'states'",
                      rt->to,
                      rt->line);
            goto fail;
        }

        if (sym_idx < 0) {
            set_error(err,
                      PARSER_ERR_UNKNOWN_SYMBOL,
                      rt->line,
                      "transition symbol '%c' on line %zu is not in 'alphabet'",
                      rt->symbol,
                      rt->line);
            goto fail;
        }

        rc = dfa_add_transition(dfa, (size_t)from_idx, rt->symbol, (size_t)to_idx);
        if (rc == -2) {
            set_error(err,
                      PARSER_ERR_DUPLICATE_TRANSITION,
                      rt->line,
                      "non-deterministic duplicate transition for (%.64s, %c) on line %zu",
                      rt->from,
                      rt->symbol,
                      rt->line);
            goto fail;
        }
        if (rc != 0) {
            set_error(err, PARSER_ERR_SYNTAX, rt->line, "failed to add transition on line %zu", rt->line);
            goto fail;
        }
    }

    *out_dfa = dfa;
    return true;

fail:
    dfa_destroy(dfa);
    return false;
}

static bool store_section_value(const char *name,
                                bool *has_flag,
                                char **val_slot,
                                size_t *line_slot,
                                const char *rest,
                                size_t rest_len,
                                size_t line_no,
                                ParserError *err) {
    if (*has_flag) {
        set_error(err,
                  PARSER_ERR_DUPLICATE_SECTION,
                  line_no,
                  "duplicate '%s:' section on line %zu",
                  name,
                  line_no);
        return false;
    }

    *val_slot = dup_range(rest, rest_len);
    if (*val_slot == NULL) {
        set_error(err, PARSER_ERR_OOM, line_no, "out of memory reading '%s:'", name);
        return false;
    }

    *has_flag = true;
    *line_slot = line_no;
    return true;
}

bool dfa_parse_string(const char *source, Dfa **out_dfa, ParserError *err) {
    RawSpec spec;
    const char *cursor;
    size_t line_no = 0;
    bool in_transitions = false;
    bool saw_content = false;
    bool ok = false;

    if (out_dfa == NULL) {
        return false;
    }
    *out_dfa = NULL;

    if (err != NULL) {
        err->code = PARSER_OK;
        err->line = 0;
        err->message[0] = '\0';
    }

    if (source == NULL) {
        set_error(err, PARSER_ERR_IO, 0, "null input specification");
        return false;
    }

    memset(&spec, 0, sizeof(spec));
    cursor = source;

    while (*cursor != '\0') {
        const char *line_end = strchr(cursor, '\n');
        size_t raw_len = (line_end != NULL) ? (size_t)(line_end - cursor) : strlen(cursor);
        const char *next_cursor = (line_end != NULL) ? (line_end + 1) : (cursor + raw_len);
        const char *hash;
        size_t clean_len;
        const char *trimmed;
        size_t trimmed_len;
        const char *rest;
        size_t rest_len;

        line_no++;
        if (raw_len > 0 && cursor[raw_len - 1] == '\r') {
            raw_len--;
        }

        hash = memchr(cursor, '#', raw_len);
        clean_len = (hash != NULL) ? (size_t)(hash - cursor) : raw_len;
        trim_span(cursor, clean_len, &trimmed, &trimmed_len);
        cursor = next_cursor;

        if (trimmed_len == 0) {
            continue;
        }

        saw_content = true;

        if (match_section_prefix(trimmed, trimmed_len, "states", &rest, &rest_len)) {
            if (!store_section_value("states",
                                     &spec.has_states,
                                     &spec.states_val,
                                     &spec.states_line,
                                     rest,
                                     rest_len,
                                     line_no,
                                     err)) {
                goto cleanup;
            }
            in_transitions = false;
        } else if (match_section_prefix(trimmed, trimmed_len, "alphabet", &rest, &rest_len)) {
            if (!store_section_value("alphabet",
                                     &spec.has_alphabet,
                                     &spec.alphabet_val,
                                     &spec.alphabet_line,
                                     rest,
                                     rest_len,
                                     line_no,
                                     err)) {
                goto cleanup;
            }
            in_transitions = false;
        } else if (match_section_prefix(trimmed, trimmed_len, "initial", &rest, &rest_len)) {
            if (!store_section_value("initial",
                                     &spec.has_initial,
                                     &spec.initial_val,
                                     &spec.initial_line,
                                     rest,
                                     rest_len,
                                     line_no,
                                     err)) {
                goto cleanup;
            }
            in_transitions = false;
        } else if (match_section_prefix(trimmed, trimmed_len, "accept", &rest, &rest_len)) {
            if (!store_section_value("accept",
                                     &spec.has_accept,
                                     &spec.accept_val,
                                     &spec.accept_line,
                                     rest,
                                     rest_len,
                                     line_no,
                                     err)) {
                goto cleanup;
            }
            in_transitions = false;
        } else if (match_section_prefix(trimmed, trimmed_len, "transitions", &rest, &rest_len)) {
            if (spec.has_transitions) {
                set_error(err, PARSER_ERR_DUPLICATE_SECTION, line_no, "duplicate 'transitions:' section on line %zu", line_no);
                goto cleanup;
            }
            if (rest_len != 0) {
                set_error(err, PARSER_ERR_SYNTAX, line_no, "unexpected text after 'transitions:' on line %zu", line_no);
                goto cleanup;
            }
            spec.has_transitions = true;
            spec.transitions_line = line_no;
            in_transitions = true;
        } else if (in_transitions) {
            if (!parse_transition_line(&spec, trimmed, trimmed_len, line_no, err)) {
                goto cleanup;
            }
        } else {
            set_error(err,
                      PARSER_ERR_SYNTAX,
                      line_no,
                      "unexpected line or unknown section on line %zu",
                      line_no);
            goto cleanup;
        }
    }

    if (!saw_content) {
        set_error(err, PARSER_ERR_EMPTY_FILE, 0, "DFA specification is empty");
        goto cleanup;
    }

    ok = build_dfa_from_spec(&spec, out_dfa, err);

cleanup:
    raw_spec_free(&spec);
    return ok;
}

bool dfa_parse_file(const char *path, Dfa **out_dfa, ParserError *err) {
    FILE *fp = NULL;
    char *buffer = NULL;
    size_t len = 0;
    size_t cap = 4096;
    char chunk[4096];
    size_t nread;
    bool ok = false;

    if (out_dfa == NULL) {
        return false;
    }
    *out_dfa = NULL;

    if (err != NULL) {
        err->code = PARSER_OK;
        err->line = 0;
        err->message[0] = '\0';
    }

    if (path == NULL || path[0] == '\0') {
        set_error(err, PARSER_ERR_IO, 0, "invalid file path");
        return false;
    }

    fp = fopen(path, "rb");
    if (fp == NULL) {
        set_error(err, PARSER_ERR_IO, 0, "cannot open '%.128s': %s", path, strerror(errno));
        return false;
    }

    buffer = malloc(cap);
    if (buffer == NULL) {
        set_error(err, PARSER_ERR_OOM, 0, "out of memory reading file");
        goto cleanup;
    }

    errno = 0;
    while ((nread = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (memchr(chunk, '\0', nread) != NULL) {
            set_error(err, PARSER_ERR_SYNTAX, 0, "binary NUL byte found in '%.128s'", path);
            goto cleanup;
        }

        if (nread > SIZE_MAX - 1 - len) {
            set_error(err, PARSER_ERR_OOM, 0, "file too large to fit in memory");
            goto cleanup;
        }

        while (cap - len - 1 < nread) {
            size_t new_cap;
            char *new_buf;

            if (cap > SIZE_MAX / 2) {
                set_error(err, PARSER_ERR_OOM, 0, "file too large to fit in memory");
                goto cleanup;
            }
            new_cap = cap * 2;

            new_buf = realloc(buffer, new_cap);
            if (new_buf == NULL) {
                set_error(err, PARSER_ERR_OOM, 0, "out of memory reading file");
                goto cleanup;
            }
            buffer = new_buf;
            cap = new_cap;
        }

        memcpy(buffer + len, chunk, nread);
        len += nread;
    }

    if (ferror(fp)) {
        const char *reason = (errno != 0) ? strerror(errno) : "I/O error";
        set_error(err, PARSER_ERR_IO, 0, "read error while reading '%.128s': %s", path, reason);
        goto cleanup;
    }

    if (len == 0) {
        set_error(err, PARSER_ERR_EMPTY_FILE, 0, "DFA file '%.128s' is empty", path);
        goto cleanup;
    }

    buffer[len] = '\0';
    ok = dfa_parse_string(buffer, out_dfa, err);

cleanup:
    if (fp != NULL) {
        fclose(fp);
    }
    free(buffer);
    return ok;
}
