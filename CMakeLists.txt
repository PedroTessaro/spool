# CMake is only used to build spool's own tests and examples.
# Users of the library just copy spool.h into their project.
cmake_minimum_required(VERSION 3.16)
project(spool C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(SPOOL_BUILD_EXAMPLES "Build the example programs" ON)

if(MSVC)
    set(SPOOL_WARNINGS /W4 /WX /utf-8)
else()
    set(SPOOL_WARNINGS -Wall -Wextra -pedantic -Werror)
endif()

# Sanitizers catch memory errors and undefined behavior while testing.
option(SPOOL_SANITIZE "Build tests with ASan/UBSan (GCC/Clang)" ON)
if(SPOOL_SANITIZE AND NOT MSVC AND NOT WIN32)
    set(SPOOL_SAN_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
endif()

# Commands run on worker threads (pthreads on Linux/macOS, Win32 on Windows).
find_package(Threads REQUIRED)

enable_testing()

# spool_test(<name> [libs...]) builds tests/<name>.c and registers it with CTest.
function(spool_test name)
    add_executable(${name} tests/${name}.c)
    target_compile_options(${name} PRIVATE ${SPOOL_WARNINGS} ${SPOOL_SAN_FLAGS})
    target_link_options(${name} PRIVATE ${SPOOL_SAN_FLAGS})
    target_link_libraries(${name} PRIVATE Threads::Threads)
    if(ARGN)
        target_link_libraries(${name} PRIVATE ${ARGN})
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

spool_test(test_smoke)
spool_test(test_utf8)
spool_test(test_style)
spool_test(test_frame)
spool_test(test_layout)
spool_test(test_text)
spool_test(test_box)
spool_test(test_textinput)
spool_test(test_list)
spool_test(test_viewport)
spool_test(test_spinner)
spool_test(test_progress)
spool_test(test_pool)
spool_test(test_mouse)
spool_test(test_render)
spool_test(test_input)
spool_test(test_engine)
spool_test(test_cmds)

# Tests that need a real pseudo-terminal (POSIX only).
if(NOT WIN32)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        set(SPOOL_PTY_LIBS util)
    endif()
    spool_test(test_term_posix ${SPOOL_PTY_LIBS})
    spool_test(test_run_posix ${SPOOL_PTY_LIBS})
endif()
spool_test(test_win_utf16)

# SPOOL_NO_THREADS must build without any thread API and keep commands working.
add_executable(test_cmds_nothreads tests/test_cmds.c)
target_compile_definitions(test_cmds_nothreads PRIVATE SPOOL_NO_THREADS)
target_compile_options(test_cmds_nothreads PRIVATE ${SPOOL_WARNINGS} ${SPOOL_SAN_FLAGS})
target_link_options(test_cmds_nothreads PRIVATE ${SPOOL_SAN_FLAGS})
add_test(NAME test_cmds_nothreads COMMAND test_cmds_nothreads)

# SPOOL_WORKERS=0 is allowed: commands then run on the main thread.
add_executable(test_pool_zero_workers tests/test_pool.c)
target_compile_definitions(test_pool_zero_workers PRIVATE SPOOL_WORKERS=0 TEST_ZERO_WORKERS)
target_compile_options(test_pool_zero_workers PRIVATE ${SPOOL_WARNINGS} ${SPOOL_SAN_FLAGS})
target_link_options(test_pool_zero_workers PRIVATE ${SPOOL_SAN_FLAGS})
target_link_libraries(test_pool_zero_workers PRIVATE Threads::Threads)
add_test(NAME test_pool_zero_workers COMMAND test_pool_zero_workers)

# The header must also work from C++.
add_executable(test_cpp tests/test_cpp.cpp)
set_target_properties(test_cpp PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
if(MSVC)
    target_compile_options(test_cpp PRIVATE /W4 /WX /utf-8)
else()
    target_compile_options(test_cpp PRIVATE -Wall -Wextra -pedantic -Werror)
endif()
target_link_libraries(test_cpp PRIVATE Threads::Threads)
add_test(NAME test_cpp COMMAND test_cpp)

if(SPOOL_BUILD_EXAMPLES)
    foreach(example counter stopwatch showcase layout form jobs demo)
        add_executable(${example} examples/${example}.c)
        target_compile_options(${example} PRIVATE ${SPOOL_WARNINGS})
        target_link_libraries(${example} PRIVATE Threads::Threads)
    endforeach()
endif()
