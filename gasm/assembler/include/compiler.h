#ifndef COMPILER_H
#define COMPILER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "label.h"
#include "gmld_toolset.h"

typedef struct {
    uint8_t *items;
    size_t   count;
    size_t   capacity;
} ByteBuffer;

typedef struct {
    size_t offset;
    size_t len;
} ConstEntry;

typedef struct {
    ConstEntry *items;
    size_t      count;
    size_t      capacity;
} ConstPool;

typedef struct {
    const char *filename;
    LabelTable  labels;
    size_t      text_len;
    ByteBuffer  data;
    ConstPool   consts;
    GmFile gf;
    GmSection* symtab;
    GmSection* reloctab;
    GmSection* code;
    GmSection* rodata;
} Compiler;

int compiler_run(const char *filename, FILE *in, FILE *out, bool object);

#endif // COMPILER_H
