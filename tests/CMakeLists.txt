function(add_check name)
  add_executable(test_${name} test_${name}.cpp)
  target_compile_options(test_${name} PRIVATE ${MILLEFEUILLE_WARNINGS})
  target_link_libraries(test_${name} PRIVATE ${ARGN})
  add_test(NAME ${name} COMMAND test_${name} ${CMAKE_CURRENT_SOURCE_DIR}/workbooks)
endfunction()

add_check(cell_ref model)
add_check(reader reader)
add_check(messages messages)
add_check(tokenizer formula reader)
add_check(tree formula reader)
add_check(calls formula reader)
add_check(formulas formula reader)
add_check(areas graph reader)
add_check(order graph reader)
add_check(slice graph reader)
add_check(runtime runtime)
add_check(codegen generator)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME corrupt_workbooks
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/corrupt_workbooks.py
            $<TARGET_FILE:mf> ${CMAKE_CURRENT_SOURCE_DIR}/workbooks/unusual.xlsx)
  add_test(NAME damaged_numbers
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/damaged_numbers.py $<TARGET_FILE:mf>)
  add_test(NAME slice_command
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/slice_command.py $<TARGET_FILE:mf>
            ${CMAKE_CURRENT_SOURCE_DIR}/workbooks)
  add_test(NAME build_command
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/build_command.py $<TARGET_FILE:mf>
            ${CMAKE_CURRENT_SOURCE_DIR}/workbooks)
  add_test(NAME scripts COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/test_scripts.py)
  add_test(NAME layers
    COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/scripts/check_layers.py ${PROJECT_SOURCE_DIR}/src)
  add_test(NAME hygiene
    COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/scripts/check_hygiene.py ${PROJECT_SOURCE_DIR})
endif()
