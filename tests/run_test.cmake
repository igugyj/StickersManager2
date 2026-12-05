# 跑单个 Qt Test 可执行文件，失败时把 QtTest 日志回显给 ctest。
#
# 为什么不让 ctest 直接跑 exe：Windows 下 Qt Test 的默认日志走控制台句柄，
# 被 ctest 重定向后收不到任何输出（失败时只有 "***Failed" 一行）。
# 用 -o <file>,txt 落盘再回显，--output-on-failure 就能看到具体断言。
#
# 参数（-D 传入）：TEST_EXE / TEST_LOG / [TEST_CLASS]
cmake_minimum_required(VERSION 3.21)

if (NOT EXISTS "${TEST_EXE}")
    message(FATAL_ERROR "Test executable not found: ${TEST_EXE}")
endif ()

file(REMOVE "${TEST_LOG}")

set(_command "${TEST_EXE}")
if (TEST_CLASS)
    # 同一 exe 内的多个测试类：main() 按 SM_TEST_CLASS 只跑指定类
    set(_command "${CMAKE_COMMAND}" -E env "SM_TEST_CLASS=${TEST_CLASS}" "${TEST_EXE}")
endif ()

execute_process(
    COMMAND ${_command} -o "${TEST_LOG},txt"
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _stdout
    ERROR_VARIABLE _stderr)

if (_result EQUAL 0)
    return()
endif ()

message("Qt Test exited with ${_result}")
if (_stdout)
    message("${_stdout}")
endif ()
if (_stderr)
    message("${_stderr}")
endif ()
if (EXISTS "${TEST_LOG}")
    file(READ "${TEST_LOG}" _log)
    if (_log)
        message("${_log}")
    endif ()
endif ()
message(FATAL_ERROR "Test failed: ${TEST_EXE}")
