cmake_minimum_required(VERSION 3.16)
project(virtual_wafer_scheduler LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_executable(simulator src/simulator.cpp)
add_executable(simulator_v2 src/simulator_v2.cpp)
if(MSVC)
  target_compile_options(simulator PRIVATE /W4 /utf-8)
  target_compile_options(simulator_v2 PRIVATE /W4 /utf-8)
else()
  target_compile_options(simulator PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(simulator_v2 PRIVATE -Wall -Wextra -Wpedantic)
endif()
include(CTest)
if(BUILD_TESTING)
  find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
  add_test(NAME fixed_scenario
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/validate_v1.py"
            --exe "$<TARGET_FILE:simulator>"
            --baseline "${CMAKE_CURRENT_SOURCE_DIR}/results/validation_v1.json")
  add_test(NAME configurable_scenarios
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/validate_v2.py"
            --exe "$<TARGET_FILE:simulator_v2>"
            --baseline "${CMAKE_CURRENT_SOURCE_DIR}/results/validation_v2.json")
endif()
