cmake_minimum_required(VERSION 3.10)
project(ai-agent-security-lab LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

enable_testing()
add_executable(test_baseline tests/test_baseline.c)
add_executable(test_fixture tests/test_fixture.c src/fixture.c)
add_executable(test_gateway tests/test_gateway.c src/fixture.c src/gateway.c src/report.c)
add_executable(test_injection tests/test_injection.c src/fixture.c src/gateway.c src/report.c)

foreach(test_target IN ITEMS test_baseline test_fixture test_gateway test_injection)
    target_include_directories(${test_target} PRIVATE inc)
    add_test(NAME ${test_target} COMMAND ${test_target})
endforeach()
