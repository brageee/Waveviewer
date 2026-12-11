# Idempotently apply a git patch in the current directory.
# usage: cmake -DGIT_EXECUTABLE=<git> -DPATCH=<file> -P ApplyPatch.cmake
if(NOT GIT_EXECUTABLE)
    find_package(Git REQUIRED)
endif()
execute_process(COMMAND ${GIT_EXECUTABLE} apply --reverse --check ${PATCH}
                RESULT_VARIABLE already_applied OUTPUT_QUIET ERROR_QUIET)
if(already_applied EQUAL 0)
    message(STATUS "Patch already applied: ${PATCH}")
    return()
endif()
execute_process(COMMAND ${GIT_EXECUTABLE} apply --whitespace=nowarn ${PATCH}
                RESULT_VARIABLE res)
if(NOT res EQUAL 0)
    message(FATAL_ERROR "Failed to apply patch ${PATCH}")
endif()
