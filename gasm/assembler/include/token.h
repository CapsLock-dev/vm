#ifndef TOKEN_H
#define TOKEN_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "sv.h"

typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_DIRECTIVE,
    TOK_NUMBER,
    TOK_STRING,
    TOK_COMMA,
    TOK_COLON,
    TOK_NEWLINE,
    TOK_UNKNOWN,
} TokenKind;

typedef struct {
    TokenKind   kind;
    String_View text;
    size_t      col;
} Token;

#endif // TOKEN_H
