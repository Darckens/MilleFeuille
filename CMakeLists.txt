cmake_minimum_required(VERSION 3.24)
project(millefeuille VERSION 0.1.0 LANGUAGES C CXX)

option(MILLEFEUILLE_SANITIZE "Build with the memory error detectors" OFF)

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
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
endfunction()

add_module(model src/model/cell_ref.cpp)

add_module(reader src/reader/xlsx_reader.cpp)
target_link_libraries(reader PUBLIC model PRIVATE miniz pugixml::pugixml)

add_executable(mf src/cli/main.cpp)
target_compile_options(mf PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(mf PRIVATE reader)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
