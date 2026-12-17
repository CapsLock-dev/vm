#include <assert.h>
#include <ctype.h>
#include <stdbool.h>
#include <string.h>

#include "lexer.h"

void lexer_init(Lexer *lx, const char *src) {
    assert(lx != NULL);
    assert(src != NULL);
    lx->src = src;
    lx->pos = 0;
    lx->len = strlen(src);
}

static inline bool is_at_end(const Lexer *lx) {
    return lx->pos >= lx->len;
}

static inline char peek(const Lexer *lx) {
    return is_at_end(lx) ? '\0' : lx->src[lx->pos];
}

static inline char peek_next(const Lexer *lx) {
    return (lx->pos + 1 >= lx->len) ? '\0' : lx->src[lx->pos + 1];
}

static inline char next_symbol(Lexer *lx) {
    return lx->src[lx->pos++];
}

static void skip_spaces(Lexer *lx) {
    while (!is_at_end(lx)) {
        char c = peek(lx);
        if (c == ' ' || c == '\t') {
            next_symbol(lx);
            continue;
        }
        break;
    }
}

static inline bool is_ident_start(char c) {
    return c == '_' || isalpha((unsigned char)c);
}

static inline bool is_ident_char(char c) {
    return c == '_' || isalnum((unsigned char)c);
}

static bool is_number_start(char c, char next) {
    if (isdigit((unsigned char)c)) return true;
    if ((c == '-' || c == '+') && (isdigit((unsigned char)next) || next == '.')) return true;
    if (c == '.' && isdigit((unsigned char)next)) return true;
    return false;
}

static Token make_token(const Lexer *lx, TokenKind kind, size_t start, size_t length) {
    return (Token){
        .kind = kind,
        .text = sv_from_parts(lx->src + start, length),
        .col  = start + 1,
    };
}

static Token make_eof(const Lexer *lx) {
    return make_token(lx, TOK_EOF, lx->pos, 0);
}

static Token lex_string(Lexer *lx) {
    size_t quote_start = lx->pos;
    next_symbol(lx);

    size_t content_start = lx->pos;

    while (!is_at_end(lx) && peek(lx) != '"') {
        if (peek(lx) == '\\' && lx->pos + 1 < lx->len) {
            next_symbol(lx);
        }
        next_symbol(lx);
    }

    if (is_at_end(lx)) {
        return make_token(lx, TOK_UNKNOWN, quote_start, lx->pos - quote_start);
    }

    size_t content_len = lx->pos - content_start;
    next_symbol(lx);

    Token tok = make_token(lx, TOK_STRING, content_start, content_len);
    tok.col = quote_start + 1;
    return tok;
}

static Token lex_word(Lexer *lx, TokenKind kind, size_t start) {
    while (!is_at_end(lx) && is_ident_char(peek(lx))) {
        next_symbol(lx);
    }
    return make_token(lx, kind, start, lx->pos - start);
}

static Token lex_number(Lexer *lx) {
    size_t start = lx->pos;

    if (peek(lx) == '-' || peek(lx) == '+') {
        next_symbol(lx);
    }

    while (!is_at_end(lx)) {
        char c = peek(lx);

        if (isdigit((unsigned char)c) || c == '.' || c == 'e' || c == 'E') {
            next_symbol(lx);
            continue;
        }
        if ((c == '+' || c == '-') && lx->pos > start) {
            char prev = lx->src[lx->pos - 1];
            if (prev == 'e' || prev == 'E') {
                next_symbol(lx);
                continue;
            }
        }
        break;
    }

    return make_token(lx, TOK_NUMBER, start, lx->pos - start);
}

Token lexer_next(Lexer *lx) {
    assert(lx != NULL);
    skip_spaces(lx);

    if (is_at_end(lx)) return make_eof(lx);

    char c = peek(lx);

    if (c == ';' || c == '#' || c == '\n' || c == '\r') {
        lx->pos = lx->len;
        return make_eof(lx);
    }

    size_t start = lx->pos;

    if (c == '"') return lex_string(lx);

    if (c == ',') {
        next_symbol(lx);
        return make_token(lx, TOK_COMMA, start, 1);
    }

    if (c == ':') {
        next_symbol(lx);
        return make_token(lx, TOK_COLON, start, 1);
    }

    if (c == '.' && is_ident_start(peek_next(lx))) {
        next_symbol(lx);
        return lex_word(lx, TOK_DIRECTIVE, start);
    }

    if (is_ident_start(c)) {
        return lex_word(lx, TOK_IDENT, start);
    }

    if (is_number_start(c, peek_next(lx))) {
        return lex_number(lx);
    }

    next_symbol(lx);
    return make_token(lx, TOK_UNKNOWN, start, 1);
}
