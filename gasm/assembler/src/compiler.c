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

static ParseError create_relocations(Compiler *c, Instr *ins, size_t addr) {
    const char *sig = ins->info->sig;
    Opcode opcode = ins->info->op;
    bool jump = opcode == OP_JMP || opcode == OP_JMP_IF || opcode == OP_JMP_IF_NOT;

    size_t offset = addr + OPCODE_SIZE;
    for (size_t i = 0; i < ins->count; i++) {
        Operand *op = &ins->items[i];
        if (op->kind == OPERAND_LABEL && jump) {
            Label found;
            if (!label_lookup(&c->labels, op->as.label, &found))
                return parse_error(PARSE_MISSING_LABEL, op->col);
            if (found.section != SECTION_TEXT)
                return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
            if (found.offset >= c->text_len)
                return parse_error(PARSE_BAD_LABEL, op->col);

            size_t next_addr = addr + instruction_size(ins->info);
            op->as.i = (int64_t)found.offset - (int64_t)next_addr;
            op->kind = OPERAND_INT;
        } else if (op->kind == OPERAND_LABEL) {
            Label found;
            if (label_lookup(&c->labels, op->as.label, &found)) {
                if (opcode == OP_CALL && found.section != SECTION_TEXT)
                    return parse_error(PARSE_LABEL_NOT_TEXT, op->col);
                if (opcode == OP_CALL && found.offset >= c->text_len)
                    return parse_error(PARSE_BAD_LABEL, op->col);
                if (opcode == OP_LOAD_ADDR && found.section != SECTION_DATA)
                    return parse_error(PARSE_BAD_LABEL, op->col);
            }

            char *name = strndup(op->as.label.data, op->as.label.count);
            if (!name) return parse_error(PARSE_ERROR_EMIT, op->col);
            GmRelocation sym = {
                .reqs = GMLD_FUNCTION,
                .requested_symbol = name,
                .offset = offset,
            };
            if (!gmld_mark_relocation(c->reloctab, c->code, &sym)) {
                free(name);
                return parse_error(PARSE_ERROR_EMIT, op->col);
            }
            op->as.i = 0;
            op->kind = OPERAND_INT;
        }
        offset += operand_width(sig[i]);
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
        } else if (err.status == PARSE_OK && header.has_label) {
            if (!label_define(&c->labels, header.label, SECTION_TEXT, pc)) {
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

static bool create_symtab(Compiler *c) {
    for (size_t i = 0; i < c->labels.count; i++) {
        const Label *label = &c->labels.items[i];
        bool is_code = label->section == SECTION_TEXT;
        GmSection *target = is_code ? c->code : c->rodata;
        char *name = strmkdyn(label->name);
        if (!name) return false;

        GmSymbol sym = {
            // GMLD_FUNCTION writes a packed address. GMLD_DATA_RELOC copies the bytes.
            .ssem = GMLD_FUNCTION,
            .stype = GMLD_GLOBAL,
            .name = name,
            .offset = label->offset,
        };

        if (!gmld_mark_symbol(c->symtab, target, &sym)) {
            free(name);
            return false;
        }
    }
    return true;
}

static int find_entry(const Compiler *c, size_t *entry) {
    if (c->text_len == 0) {
        LOG_ERROR("Program is empty");
        return 1;
    }

    Label start;
    *entry = 0;
    if (label_lookup(&c->labels, sv_from_cstr("start"), &start)) {
        if (start.section != SECTION_TEXT) {
            LOG_ERROR("Entry label `start` is not in .text");
            return 1;
        }
        if (start.offset >= c->text_len) {
            LOG_ERROR("Entry label `start` is outside the code");
            return 1;
        }
        if (c->code) c->code->sflags |= GMLD_ENTRY;
        *entry = start.offset;
    }

    return 0;
}

static int write_file_v1(const Compiler *c, const ByteBuffer *code, size_t entry, FILE *out) {
    if (!gm_write_header(out, entry, code->count, c->data.count) ||
        fwrite(code->items, 1, code->count, out) != code->count ||
        (c->data.count && fwrite(c->data.items, 1, c->data.count, out) != c->data.count) ||
        fflush(out) != 0) {
        LOG_ERROR("Couldn't write .gm file");
        return 1;
    }
    return 0;
}

static int write_file_v2(Compiler *c, const ByteBuffer *code, size_t entry, FILE *output_file) {
    c->code->data.raw = code->items;
    c->code->length = code->count;
    c->rodata->data.raw = c->data.items;
    c->rodata->length = c->data.count;

    memcpy(c->gf.header, GM_MAGIC, sizeof(GM_MAGIC));
    gm_put_u32(c->gf.header + 4, GM_ABI_VERSION_OVERRIDE);
    gm_put_u64(c->gf.header + 8, entry);

    size_t size = 0;
    uint8_t *buffer = gmld_collect_file(&c->gf, &size);
    if (!buffer) {
        LOG_ERROR("Couldn't serialize GM2 file");
        return 1;
    }

    int result = 0;
    if (!gmld_check_format(buffer, size)) {
        LOG_ERROR("Invalid GM2 file");
        result = 1;
    } else if (fwrite(buffer, 1, size, output_file) != size || fflush(output_file) != 0) {
        LOG_ERROR("Couldn't write GM2 file");
        result = 1;
    }

    free(buffer);
    return result;
}

static int emit_instructions(Compiler *c, FILE *input_file, ByteBuffer *out, bool object) {
    int result = 0;
    char *line = NULL;
    size_t line_capacity = 0;
    size_t lineno = 0;

    while (getline(&line, &line_capacity, input_file) != -1) {
        lineno++;

        ParsedLine parsed = {0};
        ParseError err = parse_line(line, &parsed);

        if (err.status == PARSE_OK && parsed.header.has_instr) {
            if (object) {
                err = create_relocations(c, &parsed.instr, out->count);
            } else {
                err = resolve_labels(&parsed.instr, &c->labels, out->count, c->text_len);
            }
            if (err.status == PARSE_OK && !emit_instr(out, &parsed.instr)) {
                err = parse_error(PARSE_ERROR_EMIT, parsed.instr.col);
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

    if (result == 0 && out->count != c->text_len) {
        LOG_ERROR("Expected %zu bytes of code, emitted %zu", c->text_len, out->count);
        result = 1;
    }

    free(line);
    return result;
}

static bool add_section(GmFile *gf, const char *name, SectionType type, SectionFlags flags) {
    GmSection section = {
        .stype = type,
        .sflags = flags,
        .sname = strmkdyn(name)
    };
    if (!section.sname) return false;
    if (!gmld_add_section(gf, &section)) {
        free(section.sname);
        return false;
    }
    return true;
}

static bool init_sections(Compiler *c) {
    if (!add_section(&c->gf, ".text", GMLD_TEXT, GMLD_READ | GMLD_EXECUTE) ||
        !add_section(&c->gf, ".rodata", GMLD_RODATA, GMLD_READ) ||
        !add_section(&c->gf, ".symtab", GMLD_SYMTAB, GMLD_READ) ||
        !add_section(&c->gf, ".reloctab", GMLD_RELOCTAB, GMLD_READ))
        return false;

    c->code = gmld_find_section(&c->gf, ".text");
    c->rodata = gmld_find_section(&c->gf, ".rodata");
    c->symtab = gmld_find_section(&c->gf, ".symtab");
    c->reloctab = gmld_find_section(&c->gf, ".reloctab");
    return c->code && c->rodata && c->symtab && c->reloctab;
}

int compiler_run(const char *filename, FILE *in, FILE *out, bool object) {
    assert(filename != NULL);
    assert(in != NULL);
    assert(out != NULL);

    Compiler c = { .filename = filename };
    ByteBuffer code = {0};
    size_t entry = 0;
    int result = collect_labels(&c, in);

    if (result == 0 && object && (!init_sections(&c) || !create_symtab(&c))) {
        LOG_ERROR("Couldn't initialize GM2 sections");
        result = 1;
    }
    if (result == 0) result = find_entry(&c, &entry);

    if (result == 0) {
        code.capacity = c.text_len;
        code.items = malloc(code.capacity);
        if (!code.items) {
            LOG_ERROR("Couldn't allocate code buffer");
            result = 1;
        }
    }
    if (result == 0) {
        rewind(in);
        result = emit_instructions(&c, in, &code, object);
    }
    if (result == 0) {
        result = object ? write_file_v2(&c, &code, entry, out)
                        : write_file_v1(&c, &code, entry, out);
    }

    if (object) gmld_dealloc_gmfile(&c.gf);
    label_table_free(&c.labels);
    free(code.items);
    free(c.data.items);
    free(c.consts.items);
    return result;
}
