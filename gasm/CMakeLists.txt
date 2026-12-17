add_subdirectory(assembler)
add_executable(gasm gasm.c)
target_link_libraries(gasm PRIVATE assembler)
