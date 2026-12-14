#include "cli.h"

#include <string.h>

#define DFA_TRACE_VERSION "1.0.0"

void cli_print_usage(FILE *out, const char *prog_name) {
    const char *name = (prog_name != NULL && prog_name[0] != '\0') ? prog_name : "dfa-trace";

    fprintf(out,
            "Usage:\n"
            "  %s [OPTIONS] <file.afd> <input>\n"
            "  %s [OPTIONS] --check <file.afd>\n"
            "\n"
            "Options:\n"
            "  -t, --trace     Print step-by-step state transitions\n"
            "      --strict    Require a total transition function for all (state, symbol) pairs\n"
            "      --check     Validate the .afd file without simulating an input string\n"
            "  -h, --help      Display this help message and exit\n"
            "  -v, --version   Display version information and exit\n",
            name,
            name);
}

void cli_print_version(FILE *out) {
    fprintf(out, "dfa-trace %s\n", DFA_TRACE_VERSION);
}

CliParseStatus cli_parse_args(int argc,
                              char **argv,
                              CliOptions *opts,
                              char *err_buf,
                              size_t err_buf_size) {
    int i;
    bool end_of_flags = false;
    int pos_count = 0;
    const char *positional[2] = {NULL, NULL};

    if (opts == NULL) {
        return CLI_PARSE_ERROR;
    }

    memset(opts, 0, sizeof(*opts));
    if (err_buf != NULL && err_buf_size > 0) {
        err_buf[0] = '\0';
    }

    if (argc > 1 && argv == NULL) {
        if (err_buf != NULL && err_buf_size > 0) {
            snprintf(err_buf, err_buf_size, "invalid argument vector");
        }
        return CLI_PARSE_ERROR;
    }

    for (i = 1; i < argc; ++i) {
        const char *arg = argv[i];

        if (arg == NULL) {
            if (err_buf != NULL && err_buf_size > 0) {
                snprintf(err_buf, err_buf_size, "null argument at index %d", i);
            }
            return CLI_PARSE_ERROR;
        }

        if (!end_of_flags && strcmp(arg, "--") == 0) {
            end_of_flags = true;
            continue;
        }

        if (!end_of_flags && arg[0] == '-' && arg[1] != '\0') {
            if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
                return CLI_PARSE_HELP;
            } else if (strcmp(arg, "-v") == 0 || strcmp(arg, "--version") == 0) {
                return CLI_PARSE_VERSION;
            } else if (strcmp(arg, "-t") == 0 || strcmp(arg, "--trace") == 0) {
                opts->trace = true;
            } else if (strcmp(arg, "--strict") == 0) {
                opts->strict = true;
            } else if (strcmp(arg, "--check") == 0) {
                opts->check_only = true;
            } else {
                if (err_buf != NULL && err_buf_size > 0) {
                    snprintf(err_buf, err_buf_size, "unknown option '%.64s'", arg);
                }
                return CLI_PARSE_ERROR;
            }
            continue;
        }

        if (pos_count >= 2) {
            if (err_buf != NULL && err_buf_size > 0) {
                snprintf(err_buf, err_buf_size, "unexpected extra argument '%.64s'", arg);
            }
            return CLI_PARSE_ERROR;
        }

        positional[pos_count++] = arg;
    }

    if (opts->check_only) {
        if (pos_count != 1) {
            if (err_buf != NULL && err_buf_size > 0) {
                snprintf(err_buf, err_buf_size, "--check requires exactly one <file.afd> argument");
            }
            return CLI_PARSE_ERROR;
        }
        opts->file_path = positional[0];
        opts->input_string = NULL;
        return CLI_PARSE_OK;
    }

    if (pos_count < 2) {
        if (err_buf != NULL && err_buf_size > 0) {
            snprintf(err_buf, err_buf_size, "missing required arguments: <file.afd> and <input>");
        }
        return CLI_PARSE_ERROR;
    }

    opts->file_path = positional[0];
    opts->input_string = positional[1];
    return CLI_PARSE_OK;
}
