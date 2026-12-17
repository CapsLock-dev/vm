#ifndef OPERAND_H
#define OPERAND_H

#include <stdint.h>
#include <stddef.h>
#include "sv.h"
#include "errors.h"

typedef enum {
    OPERAND_REG,
    OPERAND_INT,
    OPERAND_FLOAT,
    OPERAND_LABEL,
} OperandKind;

typedef struct {
    OperandKind kind;
    size_t      col;
    union {
        uint8_t     reg;
        int64_t     i;
        double      f;
        String_View label;
    } as;
} Operand;

ParseStatus sv_is_register(String_View sv, uint8_t *num);
ParseStatus sv_to_int(String_View sv, int64_t *out);
ParseStatus sv_to_double(String_View sv, double *out);

#endif
