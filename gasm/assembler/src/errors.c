#include <stdio.h>
#include "logger.h"
#include "errors.h"

ParseError parse_error(ParseStatus status, size_t col) {
    return (ParseError){ .status = status, .err_col = col };
}

const char *parse_status_message(ParseStatus status) {
    switch (status) {
        case PARSE_OK:               return NULL;
        case PARSE_EMPTY_ARG:        return "Empty or missed argument";
        case PARSE_TRAILING_COMMA:   return "Trailing comma";
        case PARSE_MISSING_COMMA:    return "Missing comma between arguments";
        case PARSE_UNKNOWN_OP:       return "Unknown command";
        case PARSE_MANY_ARGUMENTS:   return "Too many arguments";
        case PARSE_FEW_ARGUMENTS:    return "Too few arguments";
        case PARSE_BAD_SIG:          return "Bad signature";
        case PARSE_NOT_REG:          return "Expected register in argument";
        case PARSE_BIG_REG:          return "Register doesn't exist";
        case PARSE_NAN:              return "Expected number or label in argument";
        case PARSE_ERROR_EMIT:       return "Error occurred during emission";
        case PARSE_LABEL_REDEF:      return "Label redefined";
        case PARSE_MISSING_LABEL:    return "Label doesn't exist";
        case PARSE_BAD_LABEL:        return "Invalid label";
        case PARSE_BAD_STRING:       return "Malformed string literal";
        case PARSE_LABEL_NOT_TEXT:   return "Label is not in .text section";
        case PARSE_STRING_WITHOUT_LABEL:
            return "Directive .string requires a label";
    }
    return "Unknown parse error";
}

int report_error(ParseError err, size_t line, const char *filename) {
    if (err.status == PARSE_OK) return 0;
    const char *message = parse_status_message(err.status);
    SrcLocation loc = {
        .file = filename,
        .line = (int)line,
        .col = (int)err.err_col,
    };
    PRINT_ERROR(loc, "%s", message);
    return 1;
}
