add_library(interface INTERFACE abi.h format.h opcodes.h)
target_include_directories(interface INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
