#ifndef PARSER_H
#define PARSER_H

#include "errors.h"
#include "lexer.h"
#include "line.h"

ParseError parse_arguments(Lexer *lx, Instr *ins);
ParseError parse_line_header(const char *text, LineHeader *out);
ParseError parse_line(const char *text, ParsedLine *out);

#endif // PARSER_H
