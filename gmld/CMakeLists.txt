add_library(linker STATIC
			gmld_toolset.c)
add_executable(gmld gmld.c)
target_link_libraries(linker PUBLIC gm)
target_link_libraries(gmld PRIVATE linker)
