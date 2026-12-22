function(essai nom)
  add_executable(test_${nom} test_${nom}.cpp)
  target_compile_options(test_${nom} PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_${nom} PRIVATE ${ARGN})
  add_test(NAME ${nom} COMMAND test_${nom} ${CMAKE_CURRENT_SOURCE_DIR}/classeurs)
endfunction()

essai(reperes modele)
essai(lecture lecture)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME fichiers_abimes
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/abime.py
            $<TARGET_FILE:mf> ${CMAKE_CURRENT_SOURCE_DIR}/classeurs/tordu.xlsx)
endif()
