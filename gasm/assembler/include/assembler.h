#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>

int emit_bytecode_from_program(const char *filename, FILE *input_file, FILE *output_file);
int emit_object_from_program(const char *filename, FILE *input_file, FILE *output_file);

#endif // ASSEMBLER_H
