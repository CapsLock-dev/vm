add_library(common INTERFACE nanbox.h sv.h logger.h container.h string_lit.h)
target_include_directories(common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
