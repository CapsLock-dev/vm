add_library(linker STATIC
			gmld_toolset.c)
add_executable(gmld gmld.c)

#target_include_directories(linker PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../common ${CMAKE_CURRENT_SOURCE_DIR}/../gm${CMAKE_CURRENT_SOURCE_DIR}/../interface)
#target_include_directories(gmld PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../common ${CMAKE_CURRENT_SOURCE_DIR}/../gm${CMAKE_CURRENT_SOURCE_DIR}/../interface)

target_link_libraries(linker PUBLIC gm)
target_link_libraries(gmld PRIVATE linker)
