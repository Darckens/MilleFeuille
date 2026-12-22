cmake_minimum_required(VERSION 3.24)
project(millefeuille VERSION 0.1.0 LANGUAGES C CXX)

option(MILLEFEUILLE_SURVEILLE "Compile avec les détecteurs d'erreurs mémoire" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MILLEFEUILLE_SURVEILLE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include(cmake/dependances.cmake)

function(module nom)
  add_library(${nom} STATIC ${ARGN})
  target_include_directories(${nom} PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_compile_options(${nom} PRIVATE -Wall -Wextra -Wpedantic)
endfunction()

module(modele src/modele/reperes.cpp)

module(lecture src/lecture/xlsx.cpp)
target_link_libraries(lecture PUBLIC modele PRIVATE miniz pugixml::pugixml)

add_executable(mf src/cli/main.cpp)
target_compile_options(mf PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(mf PRIVATE lecture)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
