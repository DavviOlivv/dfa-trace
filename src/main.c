#include "cli.h"
#include "dfa.h"
#include "parser.h"
#include "trace.h"

#include <stdio.h>

int main(int argc, char **argv) {
    CliOptions opts;
    CliParseStatus parse_status;
    char cli_err[256];
    Dfa *dfa = NULL;
    ParserError parse_err;
    DfaTrace trace;
    DfaResult result;
    bool sim_ok;
    int exit_code = CLI_EXIT_ERROR;

    dfa_trace_init(&trace);

    parse_status = cli_parse_args(argc, argv, &opts, cli_err, sizeof(cli_err));
    if (parse_status == CLI_PARSE_HELP) {
        cli_print_usage(stdout, (argc > 0 && argv != NULL) ? argv[0] : "dfa-trace");
        exit_code = CLI_EXIT_ACCEPTED;
        goto cleanup;
    }
    if (parse_status == CLI_PARSE_VERSION) {
        cli_print_version(stdout);
        exit_code = CLI_EXIT_ACCEPTED;
        goto cleanup;
    }
    if (parse_status == CLI_PARSE_ERROR) {
        fprintf(stderr, "Error: %s\n\n", cli_err);
        cli_print_usage(stderr, (argc > 0 && argv != NULL) ? argv[0] : "dfa-trace");
        goto cleanup;
    }

    if (!dfa_parse_file(opts.file_path, &dfa, &parse_err)) {
        fprintf(stderr, "Parse error: %s\n", parse_err.message);
        goto cleanup;
    }

    if (opts.strict) {
        size_t missing_state = 0;
        char missing_symbol = '\0';

        if (dfa_find_missing_transition(dfa, &missing_state, &missing_symbol)) {
            const char *sname = dfa_state_name(dfa, missing_state);
            fprintf(stderr,
                    "Validation error (--strict): missing transition for (%s, %c)\n",
                    sname != NULL ? sname : "<unknown>",
                    missing_symbol);
            goto cleanup;
        }
    }

    if (opts.check_only) {
        printf("OK: valid DFA (%zu states, %zu symbols)\n",
               dfa_state_count(dfa),
               dfa_symbol_count(dfa));
        exit_code = CLI_EXIT_ACCEPTED;
        goto cleanup;
    }

    sim_ok = dfa_simulate(dfa,
                          opts.input_string,
                          &result,
                          opts.trace ? dfa_trace_record : NULL,
                          opts.trace ? &trace : NULL);
    if (!sim_ok) {
        fprintf(stderr, "Error: simulation failed (out of memory or invalid DFA)\n");
        goto cleanup;
    }

    dfa_trace_print(stdout, stderr, dfa, opts.input_string, &trace, &result, opts.trace);
    exit_code = (result.status == DFA_STATUS_ACCEPTED) ? CLI_EXIT_ACCEPTED : CLI_EXIT_REJECTED;

cleanup:
    dfa_trace_free(&trace);
    dfa_destroy(dfa);
    return exit_code;
}
