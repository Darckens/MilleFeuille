cmake_minimum_required(VERSION 3.24)
project(millefeuille VERSION 0.1.0 LANGUAGES C CXX)

option(MILLEFEUILLE_SANITIZE "Build with the memory error detectors" OFF)
option(MILLEFEUILLE_STRICT "Treat warnings as errors" OFF)

set(MILLEFEUILLE_WARNINGS -Wall -Wextra -Wpedantic)
if(MILLEFEUILLE_STRICT)
  list(APPEND MILLEFEUILLE_WARNINGS -Werror)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MILLEFEUILLE_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include(cmake/dependencies.cmake)

function(add_module name)
  add_library(${name} STATIC ${ARGN})
  target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_compile_options(${name} PRIVATE ${MILLEFEUILLE_WARNINGS})
endfunction()

add_module(model src/model/cell_ref.cpp)

add_module(formula
  src/formula/functions.cpp
  src/formula/parser.cpp
  src/formula/reference_reader.cpp
  src/formula/tokenizer.cpp
  src/formula/tree_writer.cpp
  src/formula/workbook_formulas.cpp)
target_link_libraries(formula PUBLIC model)

add_module(graph
  src/graph/areas.cpp
  src/graph/blocked.cpp
  src/graph/columns.cpp
  src/graph/directory.cpp
  src/graph/order.cpp
  src/graph/places.cpp
  src/graph/reach.cpp
  src/graph/slice.cpp)
target_link_libraries(graph PUBLIC formula)

# compiled into the generated programs only: codegen holds its text
add_library(runtime INTERFACE)
target_include_directories(runtime INTERFACE ${PROJECT_SOURCE_DIR}/src)

set(RUNTIME_TEXT ${PROJECT_BINARY_DIR}/runtime_text.cpp)
add_custom_command(OUTPUT ${RUNTIME_TEXT}
  COMMAND ${CMAKE_COMMAND} -D INPUT=${PROJECT_SOURCE_DIR}/src/runtime/runtime.h
          -D OUTPUT=${RUNTIME_TEXT} -P ${PROJECT_SOURCE_DIR}/cmake/embed_text.cmake
  DEPENDS src/runtime/runtime.h cmake/embed_text.cmake
  VERBATIM)
# cmake 3.31 keeps the name codegen for itself
add_module(generator
  src/codegen/literals.cpp
  src/codegen/program.cpp
  src/codegen/tree_function.cpp
  ${RUNTIME_TEXT})
target_link_libraries(generator PUBLIC graph)

add_module(reader
  src/reader/cell_value.cpp
  src/reader/xlsx_reader.cpp)
target_link_libraries(reader PUBLIC model PRIVATE miniz pugixml::pugixml)

add_module(messages src/cli/messages_fr.cpp)
target_link_libraries(messages PUBLIC model)

add_executable(mf
  src/cli/build.cpp
  src/cli/main.cpp
  src/cli/read.cpp
  src/cli/request.cpp
  src/cli/slice.cpp)
target_compile_options(mf PRIVATE ${MILLEFEUILLE_WARNINGS})
target_link_libraries(mf PRIVATE reader formula graph generator messages)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
