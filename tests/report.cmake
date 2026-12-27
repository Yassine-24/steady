# A Windows GUI session can redirect Qt diagnostics away from CTest.
# Record QtTest's report in the build tree and echo it on every platform.
set(report "${CMAKE_CURRENT_BINARY_DIR}/flow-report.txt")
file(WRITE "${report}" "")
execute_process(COMMAND "${PROGRAM}" -o "${report},txt" RESULT_VARIABLE status TIMEOUT 65)
file(READ "${report}" log)
message("${log}")
if(NOT "${status}" STREQUAL "0")
    message(FATAL_ERROR "Interaction test failed with ${status}")
endif()
