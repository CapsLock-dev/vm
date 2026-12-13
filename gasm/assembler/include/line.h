#ifndef LINE_H
#define LINE_H

#include <stdbool.h>
#include <stddef.h>

#include "instr.h"
#include "opcodes.h"
#include "sv.h"

#include "lexer.h"

typedef struct {
    Lexer            lx;
    bool             has_label;
    String_View      label;
    size_t           label_col;

    bool             has_instr;
    const InstrInfo *info;
    size_t           col;

    bool             has_string;
    String_View      string_arg;
    size_t           string_col;
} LineHeader;

typedef struct {
    LineHeader header;
    Instr      instr;
} ParsedLine;

#endif // LINE_H
