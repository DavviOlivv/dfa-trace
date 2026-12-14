#include "cli.h"
#include "dfa.h"
#include "parser.h"
#include "trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond)                                                              \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            fprintf(stderr, "FAIL [%s:%d]: assertion failed: %s\n",                    \
                    __FILE__, __LINE__, #cond);                                        \
            return 1;                                                                  \
        }                                                                              \
    } while (0)

#define ASSERT_EQ(actual, expected)                                                    \
    do {                                                                               \
        long long a_val = (long long)(actual);                                         \
        long long e_val = (long long)(expected);                                       \
        if (a_val != e_val) {                                                          \
            fprintf(stderr, "FAIL [%s:%d]: expected %lld, got %lld (%s)\n",            \
                    __FILE__, __LINE__, e_val, a_val, #actual);                        \
            return 1;                                                                  \
        }                                                                              \
    } while (0)

#define ASSERT_STR_EQ(actual, expected)                                                \
    do {                                                                               \
        const char *a_str = (actual);                                                  \
        const char *e_str = (expected);                                                \
        if (a_str == NULL || e_str == NULL || strcmp(a_str, e_str) != 0) {             \
            fprintf(stderr, "FAIL [%s:%d]: expected \"%s\", got \"%s\"\n",             \
                    __FILE__, __LINE__,                                                \
                    e_str != NULL ? e_str : "(null)",                                  \
                    a_str != NULL ? a_str : "(null)");                                 \
            return 1;                                                                  \
        }                                                                              \
    } while (0)

#define RUN_TEST(fn)                                                                   \
    do {                                                                               \
        g_tests_run++;                                                                 \
        if ((fn)() != 0) {                                                             \
            g_tests_failed++;                                                          \
        }                                                                              \
    } while (0)

static int test_bin_even(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;

    ASSERT_TRUE(dfa_parse_file("examples/bin_even.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(dfa_is_total(dfa));
    ASSERT_EQ(dfa_state_count(dfa), 3);
    ASSERT_EQ(dfa_symbol_count(dfa), 2);

    ASSERT_TRUE(dfa_simulate(dfa, "0", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "10", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "1010", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "1", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    ASSERT_TRUE(dfa_simulate(dfa, "101", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    ASSERT_TRUE(dfa_simulate(dfa, "", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    dfa_destroy(dfa);
    return 0;
}

static int test_bin_mod3_and_trace(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;
    DfaTrace trace;

    ASSERT_TRUE(dfa_parse_file("examples/bin_mod3.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(dfa_is_total(dfa));

    {
        const char *accepted[] = {"", "0", "00", "11", "110", "1001", "1111"};
        size_t i;
        for (i = 0; i < sizeof(accepted) / sizeof(accepted[0]); ++i) {
            ASSERT_TRUE(dfa_simulate(dfa, accepted[i], &res, NULL, NULL));
            ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);
        }
    }

    {
        const char *rejected[] = {"1", "10", "100", "101", "111"};
        size_t i;
        for (i = 0; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
            ASSERT_TRUE(dfa_simulate(dfa, rejected[i], &res, NULL, NULL));
            ASSERT_EQ(res.status, DFA_STATUS_REJECTED);
        }
    }

    dfa_trace_init(&trace);
    ASSERT_TRUE(dfa_simulate(dfa, "110", &res, dfa_trace_record, &trace));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);
    ASSERT_EQ(res.steps_executed, 3);
    ASSERT_EQ(trace.count, 3);

    ASSERT_STR_EQ(dfa_state_name(dfa, trace.steps[0].from_state), "q0");
    ASSERT_EQ(trace.steps[0].symbol, '1');
    ASSERT_STR_EQ(dfa_state_name(dfa, (size_t)trace.steps[0].to_state), "q1");

    ASSERT_STR_EQ(dfa_state_name(dfa, trace.steps[1].from_state), "q1");
    ASSERT_EQ(trace.steps[1].symbol, '1');
    ASSERT_STR_EQ(dfa_state_name(dfa, (size_t)trace.steps[1].to_state), "q0");

    ASSERT_STR_EQ(dfa_state_name(dfa, trace.steps[2].from_state), "q0");
    ASSERT_EQ(trace.steps[2].symbol, '0');
    ASSERT_STR_EQ(dfa_state_name(dfa, (size_t)trace.steps[2].to_state), "q0");

    dfa_trace_free(&trace);
    dfa_destroy(dfa);
    return 0;
}

static int test_identifier_partial_dfa(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;
    size_t missing_state = 0;
    char missing_sym = '\0';

    ASSERT_TRUE(dfa_parse_file("examples/identifier.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(!dfa_is_total(dfa));
    ASSERT_TRUE(dfa_find_missing_transition(dfa, &missing_state, &missing_sym));
    ASSERT_STR_EQ(dfa_state_name(dfa, missing_state), "start");
    ASSERT_EQ(missing_sym, '0');

    ASSERT_TRUE(dfa_simulate(dfa, "a", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "_a1", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "abc_01", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);

    ASSERT_TRUE(dfa_simulate(dfa, "", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    ASSERT_TRUE(dfa_simulate(dfa, "0a", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED_NO_TRANSITION);
    ASSERT_EQ(res.invalid_symbol, '0');
    ASSERT_EQ(res.error_pos, 0);

    ASSERT_TRUE(dfa_simulate(dfa, "1_b", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED_NO_TRANSITION);
    ASSERT_EQ(res.invalid_symbol, '1');
    ASSERT_EQ(res.error_pos, 0);

    dfa_destroy(dfa);
    return 0;
}

static int test_empty_accept_fixture(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;

    ASSERT_TRUE(dfa_parse_file("tests/fixtures/empty_accept.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(dfa_is_total(dfa));

    ASSERT_TRUE(dfa_simulate(dfa, "", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    ASSERT_TRUE(dfa_simulate(dfa, "0101", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED);

    dfa_destroy(dfa);
    return 0;
}

static int test_invalid_input_symbols(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;

    ASSERT_TRUE(dfa_parse_file("examples/bin_even.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);

    ASSERT_TRUE(dfa_simulate(dfa, "2", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_INVALID_SYMBOL);
    ASSERT_EQ(res.invalid_symbol, '2');
    ASSERT_EQ(res.error_pos, 0);

    ASSERT_TRUE(dfa_simulate(dfa, "10x1", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_INVALID_SYMBOL);
    ASSERT_EQ(res.invalid_symbol, 'x');
    ASSERT_EQ(res.error_pos, 2);

    ASSERT_TRUE(dfa_simulate(dfa, "101z", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_INVALID_SYMBOL);
    ASSERT_EQ(res.invalid_symbol, 'z');
    ASSERT_EQ(res.error_pos, 3);

    ASSERT_TRUE(dfa_simulate(dfa, "1\x01", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_INVALID_SYMBOL);
    ASSERT_EQ(res.invalid_symbol, '\x01');
    ASSERT_EQ(res.error_pos, 1);

    dfa_destroy(dfa);
    return 0;
}

static int test_long_input_and_trace_growth(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;
    DfaTrace trace;
    char *long_input;
    const size_t len = 10000;
    size_t i;

    ASSERT_TRUE(dfa_parse_file("examples/bin_mod3.afd", &dfa, &err));
    ASSERT_TRUE(dfa != NULL);

    long_input = malloc(len + 1);
    ASSERT_TRUE(long_input != NULL);
    /* 10000 '1's: an even count of '1's with no '0's is divisible by 3 */
    for (i = 0; i < len; ++i) {
        long_input[i] = '1';
    }
    long_input[len] = '\0';

    dfa_trace_init(&trace);
    ASSERT_TRUE(dfa_simulate(dfa, long_input, &res, dfa_trace_record, &trace));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);
    ASSERT_EQ(res.steps_executed, len);
    ASSERT_EQ(trace.count, len);

    dfa_trace_free(&trace);
    free(long_input);
    dfa_destroy(dfa);
    return 0;
}

static int test_invalid_fixtures(void) {
    struct FixtureCase {
        const char *path;
        ParserErrorCode expected_code;
        bool expect_line;
    } cases[] = {
        {"tests/fixtures/does_not_exist.afd", PARSER_ERR_IO, false},
        {"tests/fixtures/empty.afd", PARSER_ERR_EMPTY_FILE, false},
        {"tests/fixtures/missing_section.afd", PARSER_ERR_MISSING_SECTION, false},
        {"tests/fixtures/bad_syntax.afd", PARSER_ERR_SYNTAX, true},
        {"tests/fixtures/bad_initial.afd", PARSER_ERR_UNKNOWN_STATE, true},
        {"tests/fixtures/bad_accept.afd", PARSER_ERR_UNKNOWN_STATE, true},
        {"tests/fixtures/bad_trans_state.afd", PARSER_ERR_UNKNOWN_STATE, true},
        {"tests/fixtures/bad_trans_symbol.afd", PARSER_ERR_UNKNOWN_SYMBOL, true},
        {"tests/fixtures/duplicate_transition.afd", PARSER_ERR_DUPLICATE_TRANSITION, true}
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        Dfa *dfa = NULL;
        ParserError err;
        bool ok = dfa_parse_file(cases[i].path, &dfa, &err);

        ASSERT_TRUE(!ok);
        ASSERT_TRUE(dfa == NULL);
        ASSERT_EQ(err.code, cases[i].expected_code);
        ASSERT_TRUE(err.message[0] != '\0');
        if (cases[i].expect_line) {
            ASSERT_TRUE(err.line > 0);
        }
    }

    return 0;
}

static int test_parser_edge_cases(void) {
    Dfa *dfa = NULL;
    ParserError err;
    DfaResult res;

    /* CRLF line endings and reordered sections */
    const char *crlf_spec =
        "alphabet: 0, 1\r\n"
        "initial: q0\r\n"
        "states: q0, q1\r\n"
        "accept: q1\r\n"
        "transitions:\r\n"
        "  q0, 1 -> q1\r\n"
        "  q0, 0 -> q0\r\n"
        "  q1, 0 -> q1\r\n"
        "  q1, 1 -> q1\r\n";

    ASSERT_TRUE(dfa_parse_string(crlf_spec, &dfa, &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(dfa_simulate(dfa, "0010", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);
    dfa_destroy(dfa);
    dfa = NULL;

    /* Duplicate section */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0\nstates: q1\nalphabet: 0\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_DUPLICATE_SECTION);
    ASSERT_TRUE(dfa == NULL);

    /* Duplicate state */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0, q0\nalphabet: 0\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_DUPLICATE_STATE);
    ASSERT_TRUE(dfa == NULL);

    /* Duplicate symbol */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0\nalphabet: 0, 0\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_DUPLICATE_SYMBOL);
    ASSERT_TRUE(dfa == NULL);

    /* Multi-char symbol in alphabet */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0\nalphabet: ab\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_INVALID_SYMBOL);
    ASSERT_TRUE(dfa == NULL);

    /* Multiple initial states */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0, q1\nalphabet: 0\ninitial: q0, q1\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_SYNTAX);
    ASSERT_TRUE(dfa == NULL);

    /* Trailing comma in states */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0,\nalphabet: 0\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_INVALID_STATE);
    ASSERT_TRUE(dfa == NULL);

    /* State name containing '->' */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0->q1\nalphabet: 0\ninitial: q0->q1\naccept: q0->q1\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_INVALID_STATE);
    ASSERT_TRUE(dfa == NULL);

    /* State name containing ':' */
    ASSERT_TRUE(!dfa_parse_string(
        "states: q0:1\nalphabet: 0\ninitial: q0:1\naccept: q0:1\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_EQ(err.code, PARSER_ERR_INVALID_STATE);
    ASSERT_TRUE(dfa == NULL);

    /* Valid zero-transition partial DFA */
    ASSERT_TRUE(dfa_parse_string(
        "states: q0\nalphabet: 0\ninitial: q0\naccept: q0\ntransitions:\n",
        &dfa,
        &err));
    ASSERT_TRUE(dfa != NULL);
    ASSERT_TRUE(!dfa_is_total(dfa));
    ASSERT_TRUE(dfa_simulate(dfa, "", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_ACCEPTED);
    ASSERT_TRUE(dfa_simulate(dfa, "0", &res, NULL, NULL));
    ASSERT_EQ(res.status, DFA_STATUS_REJECTED_NO_TRANSITION);
    dfa_destroy(dfa);
    dfa = NULL;

    /* Directory path passed to dfa_parse_file */
    ASSERT_TRUE(!dfa_parse_file("examples", &dfa, &err));
    ASSERT_EQ(err.code, PARSER_ERR_IO);
    ASSERT_TRUE(dfa == NULL);

    return 0;
}

static int test_cli_parsing(void) {
    CliOptions opts;
    char err[128];

    {
        char *argv[] = {"dfa-trace", "--trace", "--strict", "a.afd", "010"};
        ASSERT_EQ(cli_parse_args(5, argv, &opts, err, sizeof(err)), CLI_PARSE_OK);
        ASSERT_TRUE(opts.trace);
        ASSERT_TRUE(opts.strict);
        ASSERT_TRUE(!opts.check_only);
        ASSERT_STR_EQ(opts.file_path, "a.afd");
        ASSERT_STR_EQ(opts.input_string, "010");
    }

    {
        char *argv[] = {"dfa-trace", "--", "a.afd", "-weird"};
        ASSERT_EQ(cli_parse_args(4, argv, &opts, err, sizeof(err)), CLI_PARSE_OK);
        ASSERT_STR_EQ(opts.file_path, "a.afd");
        ASSERT_STR_EQ(opts.input_string, "-weird");
    }

    {
        char *argv[] = {"dfa-trace", "a.afd", ""};
        ASSERT_EQ(cli_parse_args(3, argv, &opts, err, sizeof(err)), CLI_PARSE_OK);
        ASSERT_STR_EQ(opts.input_string, "");
    }

    {
        char *argv[] = {"dfa-trace", "--check", "a.afd"};
        ASSERT_EQ(cli_parse_args(3, argv, &opts, err, sizeof(err)), CLI_PARSE_OK);
        ASSERT_TRUE(opts.check_only);
        ASSERT_STR_EQ(opts.file_path, "a.afd");
        ASSERT_TRUE(opts.input_string == NULL);
    }

    {
        char *argv[] = {"dfa-trace", "a.afd"};
        ASSERT_EQ(cli_parse_args(2, argv, &opts, err, sizeof(err)), CLI_PARSE_ERROR);
    }

    {
        char *argv[] = {"dfa-trace", "--bogus", "a.afd", "0"};
        ASSERT_EQ(cli_parse_args(4, argv, &opts, err, sizeof(err)), CLI_PARSE_ERROR);
    }

    {
        char *argv[] = {"dfa-trace", "--help"};
        ASSERT_EQ(cli_parse_args(2, argv, &opts, err, sizeof(err)), CLI_PARSE_HELP);
    }

    {
        char *argv[] = {"dfa-trace", "-v"};
        ASSERT_EQ(cli_parse_args(2, argv, &opts, err, sizeof(err)), CLI_PARSE_VERSION);
    }

    ASSERT_EQ(cli_parse_args(2, NULL, &opts, err, sizeof(err)), CLI_PARSE_ERROR);

    return 0;
}

int main(void) {
    RUN_TEST(test_bin_even);
    RUN_TEST(test_bin_mod3_and_trace);
    RUN_TEST(test_identifier_partial_dfa);
    RUN_TEST(test_empty_accept_fixture);
    RUN_TEST(test_invalid_input_symbols);
    RUN_TEST(test_long_input_and_trace_growth);
    RUN_TEST(test_invalid_fixtures);
    RUN_TEST(test_parser_edge_cases);
    RUN_TEST(test_cli_parsing);

    printf("C test suite: %d/%d passed\n", g_tests_run - g_tests_failed, g_tests_run);
    return (g_tests_failed == 0) ? 0 : 1;
}
