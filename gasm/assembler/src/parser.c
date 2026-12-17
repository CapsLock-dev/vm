#include <assert.h>
#include <stdbool.h>
#include <string.h>

#include "parser.h"
#include "line.h"
#include "lexer.h"
#include "operand.h"
#include "instr.h"
#include "opcodes.h"
#include "sv.h"

static const InstrInfo *find_instruction(String_View name) {
    for (size_t i = 0; i < instructions_count; i++) {
        if (sv_eq_cstr(name, instructions[i].name)) {
            return &instructions[i];
        }
    }
    return NULL;
}

static ParseStatus parse_reg_operand(String_View text, size_t col, Instr *ins) {
    uint8_t reg;
    ParseStatus st = sv_is_register(text, &reg);
    if (st != PARSE_OK) return st;

    instr_push(ins, (Operand){
        .kind   = OPERAND_REG,
        .col    = col,
        .as.reg = reg,
    });
    return PARSE_OK;
}

static ParseStatus parse_int_operand(String_View text, size_t col, Instr *ins) {
    int64_t value;
    ParseStatus st = sv_to_int(text, &value);
    if (st != PARSE_OK) return st;

    instr_push(ins, (Operand){
        .kind = OPERAND_INT,
        .col  = col,
        .as.i = value,
    });
    return PARSE_OK;
}

static ParseStatus parse_float_operand(String_View text, size_t col, Instr *ins) {
    double value;
    ParseStatus st = sv_to_double(text, &value);
    if (st != PARSE_OK) return st;

    instr_push(ins, (Operand){
        .kind = OPERAND_FLOAT,
        .col  = col,
        .as.f = value,
    });
    return PARSE_OK;
}

static ParseStatus parse_label_or_int_operand(Token tok, Instr *ins) {
    if (tok.kind == TOK_NUMBER) {
        return parse_int_operand(tok.text, tok.col, ins);
    }
    if (tok.kind == TOK_IDENT) {
        instr_push(ins, (Operand){
            .kind     = OPERAND_LABEL,
            .col      = tok.col,
            .as.label = tok.text,
        });
        return PARSE_OK;
    }
    return PARSE_NAN;
}

static ParseStatus parse_operand_token(Token tok, char sig, Instr *ins) {
    switch (sig) {
        case 'r':
            if (tok.kind != TOK_IDENT) return PARSE_NOT_REG;
            return parse_reg_operand(tok.text, tok.col, ins);

        case 'i':
            if (tok.kind != TOK_NUMBER) return PARSE_NAN;
            return parse_int_operand(tok.text, tok.col, ins);

        case 'f':
            if (tok.kind != TOK_NUMBER) return PARSE_NAN;
            return parse_float_operand(tok.text, tok.col, ins);

        case 'l':
        case 'a':
            return parse_label_or_int_operand(tok, ins);

        default:
            return PARSE_BAD_SIG;
    }
}

ParseError parse_arguments(Lexer *lx, Instr *ins) {
    assert(lx != NULL);
    assert(ins != NULL && ins->info != NULL);

    size_t sig_len = strlen(ins->info->sig);
    size_t arg_idx = 0;

    Token tok = lexer_next(lx);
    if (tok.kind == TOK_EOF) {
        return (sig_len == 0)
            ? parse_error(PARSE_OK, 1)
            : parse_error(PARSE_FEW_ARGUMENTS, ins->col);
    }

    while (true) {
        if (tok.kind == TOK_COMMA) {
            return parse_error(PARSE_EMPTY_ARG, tok.col);
        }

        if (arg_idx >= sig_len) {
            return parse_error(PARSE_MANY_ARGUMENTS, tok.col);
        }

        ParseStatus st = parse_operand_token(tok, ins->info->sig[arg_idx], ins);
        if (st != PARSE_OK) {
            return parse_error(st, tok.col);
        }
        arg_idx++;

        Token sep = lexer_next(lx);
        if (sep.kind == TOK_EOF) break;

        if (sep.kind != TOK_COMMA) {
            return parse_error(PARSE_MISSING_COMMA, sep.col);
        }

        tok = lexer_next(lx);
        if (tok.kind == TOK_EOF) {
            return parse_error(PARSE_TRAILING_COMMA, sep.col);
        }
    }

    if (arg_idx < sig_len) {
        return parse_error(PARSE_FEW_ARGUMENTS, ins->col);
    }
    return parse_error(PARSE_OK, 1);
}

static bool try_parse_label(Lexer *lx, LineHeader *out, const Token *first) {
    if (first->kind != TOK_IDENT) return false;
    if (find_instruction(first->text) != NULL) return false;

    size_t save = lx->pos;
    Token maybe_colon = lexer_next(lx);
    if (maybe_colon.kind != TOK_COLON) {
        lx->pos = save;
        return false;
    }

    out->has_label = true;
    out->label     = first->text;
    out->label_col = first->col;
    return true;
}

static ParseError parse_directive(Lexer *lx, const Token *tok, LineHeader *out) {
    if (!sv_eq_cstr(tok->text, ".string")) {
        return parse_error(PARSE_UNKNOWN_OP, tok->col);
    }

    Token arg = lexer_next(lx);
    if (arg.kind != TOK_STRING) {
        return parse_error(PARSE_BAD_STRING, arg.col);
    }

    Token after = lexer_next(lx);
    if (after.kind != TOK_EOF) {
        return parse_error(PARSE_BAD_STRING, after.col);
    }

    out->has_string = true;
    out->string_arg = arg.text;
    out->string_col = arg.col;
    return parse_error(PARSE_OK, 1);
}

ParseError parse_line_header(const char *text, LineHeader *out) {
    assert(text != NULL);
    assert(out != NULL);

    *out = (LineHeader){0};
    lexer_init(&out->lx, text);

    Token first = lexer_next(&out->lx);
    if (try_parse_label(&out->lx, out, &first)) {
        first = lexer_next(&out->lx);
    }

    if (first.kind == TOK_EOF) {
        return parse_error(PARSE_OK, 1);
    }

    if (first.kind == TOK_DIRECTIVE) {
        return parse_directive(&out->lx, &first, out);
    }

    if (first.kind != TOK_IDENT) {
        return parse_error(PARSE_UNKNOWN_OP, first.col);
    }

    out->info = find_instruction(first.text);
    if (!out->info) {
        return parse_error(PARSE_UNKNOWN_OP, first.col);
    }

    out->has_instr = true;
    out->col       = first.col;
    return parse_error(PARSE_OK, 1);
}

ParseError parse_line(const char *text, ParsedLine *out) {
    assert(text != NULL);
    assert(out != NULL);

    *out = (ParsedLine){0};

    ParseError err = parse_line_header(text, &out->header);
    if (err.status != PARSE_OK || !out->header.has_instr) return err;

    instr_init(&out->instr, out->header.info, out->header.col);

    err = parse_arguments(&out->header.lx, &out->instr);
    if (err.status != PARSE_OK) {
        instr_free(&out->instr);
    }
    return err;
}
