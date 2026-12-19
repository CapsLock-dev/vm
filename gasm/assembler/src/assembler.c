#include "assembler.h"
#include "compiler.h"

int emit_bytecode_from_program(const char *filename,
                               FILE *input_file,
                               FILE *output_file) {
    return compiler_run(filename, input_file, output_file, false);
}

int emit_object_from_program(const char *filename,
                             FILE *input_file,
                             FILE *output_file) {
    return compiler_run(filename, input_file, output_file, true);
}
