#ifndef INSTR_H
#define INSTR_H

#include <stddef.h>
#include "opcodes.h"
#include "operand.h"

typedef struct {
    const InstrInfo *info;
    Operand *items;
    size_t   count;
    size_t   capacity;
    size_t   col;
} Instr;

void instr_init(Instr *ins, const InstrInfo *info, size_t col);
void instr_push(Instr *ins, Operand op);
void instr_free(Instr *ins);

#endif // INSTR_H
