add_library(assembler STATIC
    src/assembler.c
    src/compiler.c
    src/errors.c
    src/instr.c
    src/label.c
    src/lexer.c
    src/operand.c
    src/parser.c
)
target_include_directories(assembler PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(assembler PUBLIC common logger interface)
