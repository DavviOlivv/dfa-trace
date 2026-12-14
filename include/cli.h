#ifndef DFA_TRACE_CLI_H
#define DFA_TRACE_CLI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef enum CliExitCode {
    CLI_EXIT_ACCEPTED = 0,
    CLI_EXIT_REJECTED = 1,
    CLI_EXIT_ERROR = 2
} CliExitCode;

typedef enum CliParseStatus {
    CLI_PARSE_OK = 0,
    CLI_PARSE_HELP,
    CLI_PARSE_VERSION,
    CLI_PARSE_ERROR
} CliParseStatus;

typedef struct CliOptions {
    bool trace;
    bool strict;
    bool check_only;
    const char *file_path;
    const char *input_string;
} CliOptions;

CliParseStatus cli_parse_args(int argc,
                              char **argv,
                              CliOptions *opts,
                              char *err_buf,
                              size_t err_buf_size);

void cli_print_usage(FILE *out, const char *prog_name);
void cli_print_version(FILE *out);

#endif /* DFA_TRACE_CLI_H */
