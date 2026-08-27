cmake_minimum_required(VERSION 3.20)
project(ioburst VERSION 1.0.0 LANGUAGES C)

add_executable(ioburst src/ioburst.c)
target_compile_features(ioburst PRIVATE c_std_17)

if(MSVC)
  target_compile_options(ioburst PRIVATE /W4 /WX)
else()
  target_compile_options(ioburst PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
endif()

install(TARGETS ioburst RUNTIME DESTINATION bin)

include(CTest)
find_package(Python3 COMPONENTS Interpreter)
if(BUILD_TESTING AND Python3_Interpreter_FOUND)
  add_test(NAME ioburst-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ioburst.py $<TARGET_FILE:ioburst>)
endif()
