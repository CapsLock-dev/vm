#include <assert.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
#include "parser.h"
#include "container.h"
#include "emit.h"
#include "errors.h"
#include "format.h"
#include "instr.h"
#include "label.h"
#include "logger.h"
#include "opcodes.h"
#include "string_lit.h"
#include "sv.h"

static size_t operand_width(char sig) {
    switch (sig) {
        case 'r': return REG_SIZE;
        case 'i': return INT_SIZE;
        case 'f': return FLOAT_SIZE;
        case 'l': return INT_SIZE;
        case 'a': return INT_SIZE;
        default:  return 0;
    }
}

static size_t instruction_size(const InstrInfo *info) {
    size_t size = OPCODE_SIZE;
    for (const char *p = info->sig; *p; p++) {
        size += operand_width(*p);
    }
    return size;
}

static ParseError resolve_labels(Instr *ins, const LabelTable *labels,
                                 size_t addr, size_t text_len) {
    size_t next_addr = addr + instruction_size(ins->info);
    const char *sig = ins->info->sig;

    for (size_t i = 0; i < ins->count; i++) {
        Operand *op = &ins->items[i];
        if (op->kind != OPERAND_LABEL) continue;

        Label found;
        if (!label_lookup(labels, op->as.label, &found)) {
            return parse_error(PARSE_MISSING_LABEL, op->col);
        }

        switch (sig[i]) {
            case 'l':
                if (found.section != SECTION_TEXT) {
                    return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
                }
                op->as.i = (int64_t)found.offset - (int64_t)next_addr;
                break;

            case 'a':
                op->as.i = found.section == SECTION_DATA
                         ? (int64_t)(text_len + found.offset)
                         : (int64_t)found.offset;
                break;

            default:
                return parse_error(PARSE_BAD_LABEL, op->col);
        }

        op->kind = OPERAND_INT;
    }

    return parse_error(PARSE_OK, 1);
}

static size_t align_to_8(size_t value) {
    return (value + 7) & ~(size_t)7;
}

static ParseError collect_string(Compiler *c, const LineHeader *header) {
    if (!header->has_label) {
        return parse_error(PARSE_STRING_WITHOUT_LABEL, header->string_col);
    }

    size_t len = string_lit_decode(header->string_arg, NULL);
    if (len == SIZE_MAX) {
        return parse_error(PARSE_BAD_STRING, header->string_col);
    }

    uint8_t *bytes = malloc(len + 1);
    if (!bytes) {
        LOG_ERROR("Malloc failed");
        exit(EXIT_FAILURE);
    }
    memset(bytes, 0, len + 1);
    if (string_lit_decode(header->string_arg, bytes) != len) {
        free(bytes);
        return parse_error(PARSE_BAD_STRING, header->string_col);
    }

    size_t offset = SIZE_MAX;
    for (size_t i = 0; i < c->consts.count; i++) {
        const ConstEntry *entry = &c->consts.items[i];
        if (entry->len == len && memcmp(c->data.items + entry->offset, bytes, len) == 0) {
            offset = entry->offset;
            break;
        }
    }

    if (offset == SIZE_MAX) {
        offset = align_to_8(c->data.count);
        while (c->data.count < offset) {
            da_append(&c->data, (uint8_t)0);
        }
        for (size_t i = 0; i < len + 1; i++) {
            da_append(&c->data, bytes[i]);
        }
        ConstEntry entry = { .offset = offset, .len = len };
        da_append(&c->consts, entry);
    }

    bool defined = label_define(&c->labels, header->label,
                                SECTION_DATA, offset);
    free(bytes);
    if (!defined) {
        return parse_error(PARSE_LABEL_REDEF, header->label_col);
    }

    return parse_error(PARSE_OK, 1);
}

static int collect_labels(Compiler *c, FILE *input_file) {
    int result = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t lineno = 0;
    size_t pc = 0;

    while (getline(&line, &line_capacity, input_file) != -1) {
        lineno++;

        LineHeader header = {0};
        ParseError err = parse_line_header(line, &header);

        if (err.status == PARSE_OK && header.has_string) {
            err = collect_string(c, &header);
        }
        else if (err.status == PARSE_OK && header.has_label) {
            if (!label_define(&c->labels, header.label,
                              SECTION_TEXT, pc)) {
                err = parse_error(PARSE_LABEL_REDEF, header.label_col);
            }
        }

        if (err.status == PARSE_OK && header.has_instr) {
            pc += instruction_size(header.info);
        }

        if (err.status != PARSE_OK) {
            result = report_error(err, lineno, c->filename);
            break;
        }
    }

    if (result == 0 && ferror(input_file)) {
        LOG_ERROR("Couldn't read file `%s`: %s",
                  c->filename, strerror(errno));
        result = 1;
    }

    c->text_len = pc;
    free(line);
    return result;
}

static int write_header(const Compiler *c, FILE *output_file) {
    if (c->text_len == 0) {
        LOG_ERROR("Program is empty");
        return 1;
    }

    Label start;
    size_t entry = 0;
    if (label_lookup(&c->labels, sv_from_cstr("start"), &start)) {
        if (start.section != SECTION_TEXT) {
            LOG_ERROR("Entry label `start` is not in .text");
            return 1;
        }
        if (start.offset >= c->text_len) {
            LOG_ERROR("Entry label `start` is outside the code");
            return 1;
        }
        entry = start.offset;
    }

    if (!gm_write_header(output_file, (uint64_t)entry,
                         (uint64_t)c->text_len,
                         (uint64_t)c->data.count)) {
        LOG_ERROR("Couldn't write .gm header");
        return 1;
    }
    return 0;
}

static int write_data(const Compiler *c, FILE *output_file) {
    if (c->data.count == 0) return 0;

    if (fwrite(c->data.items, 1, c->data.count, output_file)
            != c->data.count) {
        LOG_ERROR("Couldn't write data section");
        return 1;
    }
    return 0;
}

static int emit_instructions(Compiler *c, FILE *input_file,
                             FILE *output_file) {
    int result = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t lineno = 0;
    size_t pc = 0;

    while (getline(&line, &line_capacity, input_file) != -1) {
        lineno++;

        ParsedLine parsed = {0};
        ParseError err = parse_line(line, &parsed);

        if (err.status == PARSE_OK && parsed.header.has_instr) {
            err = resolve_labels(&parsed.instr, &c->labels, pc,
                                 c->text_len);
            if (err.status == PARSE_OK
                    && !emit_instr(output_file, &parsed.instr)) {
                err = parse_error(PARSE_ERROR_EMIT, parsed.instr.col);
            }
            if (err.status == PARSE_OK) {
                pc += instruction_size(parsed.instr.info);
            }
        }

        instr_free(&parsed.instr);

        if (err.status != PARSE_OK) {
            result = report_error(err, lineno, c->filename);
            break;
        }
    }

    if (result == 0 && ferror(input_file)) {
        LOG_ERROR("Couldn't read file `%s`: %s",
                  c->filename, strerror(errno));
        result = 1;
    }

    free(line);
    return result;
}

int compiler_run(const char *filename, FILE *in, FILE *out) {
    assert(filename != NULL);
    assert(in != NULL);
    assert(out != NULL);

    Compiler c = { .filename = filename };

    int result = collect_labels(&c, in);
    if (result == 0) {
        result = write_header(&c, out);
    }
    if (result == 0) {
        rewind(in);
        result = emit_instructions(&c, in, out);
    }
    if (result == 0) {
        result = write_data(&c, out);
    }

    label_table_free(&c.labels);
    free(c.data.items);
    free(c.consts.items);
    return result;
}
