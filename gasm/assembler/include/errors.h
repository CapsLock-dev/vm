#ifndef ERRORS_H
#define ERRORS_H

#include <stddef.h>

typedef enum {
    PARSE_OK = 0,
    PARSE_EMPTY_ARG,
    PARSE_TRAILING_COMMA,
    PARSE_MISSING_COMMA,
    PARSE_UNKNOWN_OP,
    PARSE_MANY_ARGUMENTS,
    PARSE_FEW_ARGUMENTS,
    PARSE_BAD_SIG,
    PARSE_NOT_REG,
    PARSE_BIG_REG,
    PARSE_NAN,
    PARSE_ERROR_EMIT,
    PARSE_LABEL_REDEF,
    PARSE_MISSING_LABEL,
    PARSE_BAD_LABEL,
    PARSE_BAD_STRING,
    PARSE_LABEL_NOT_TEXT,
    PARSE_STRING_WITHOUT_LABEL,
} ParseStatus;

typedef struct {
    ParseStatus status;
    size_t      err_col;
} ParseError;

int report_error(ParseError err, size_t line, const char *filename);
ParseError parse_error(ParseStatus status, size_t col);
const char *parse_status_message(ParseStatus status);

#endif // ERRORS_H
