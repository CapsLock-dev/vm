#include <assert.h>
#include <stdlib.h>

#include "instr.h"
#include "container.h"

void instr_init(Instr *ins, const InstrInfo *info, size_t col) {
    assert(ins != NULL);
    *ins = (Instr){
        .info     = info,
        .items    = NULL,
        .count    = 0,
        .capacity = 0,
        .col      = col,
    };
}

void instr_push(Instr *ins, Operand op) {
    assert(ins != NULL);
    da_append(ins, op);
}

void instr_free(Instr *ins) {
    if (!ins) return;
    free(ins->items);
    *ins = (Instr){0};
}
