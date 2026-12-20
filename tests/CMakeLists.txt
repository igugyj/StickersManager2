# ====================== Qt Test 基础设施 ======================
# 每个测试一个可执行文件：
#   - 产物统一输出到 <build>/tests/
#   - 每个测试独占 <build>/tests_tmp/<name>/（SM_TEST_SCRATCH_DIR 注入，测试自清理）
#   - Qt DLL 用 $<TARGET_RUNTIME_DLLS> 拷到 exe 旁（CMake >= 3.21，不依赖 PATH）
#   - GUI 测试额外拷 offscreen 平台插件，并以 QT_QPA_PLATFORM=offscreen 运行

# 在 Qt 安装目录里找 <relative> 插件（如 platforms/qoffscreen.dll）
function(sm_find_qt_plugin out_var relative)
    set(_candidates "")
    get_target_property(_core_loc Qt6::Core IMPORTED_LOCATION)
    if (NOT _core_loc)
        get_target_property(_core_loc Qt6::Core IMPORTED_LOCATION_RELEASE)
    endif ()
    if (_core_loc)
        get_filename_component(_bin "${_core_loc}" DIRECTORY)
        get_filename_component(_root "${_bin}" DIRECTORY)
        list(APPEND _candidates "${_root}/plugins/${relative}")
    endif ()
    foreach (_prefix IN LISTS CMAKE_PREFIX_PATH)
        list(APPEND _candidates "${_prefix}/plugins/${relative}")
    endforeach ()
    if (QT_PATH)
        list(APPEND _candidates "${QT_PATH}/plugins/${relative}")
    endif ()
    foreach (_candidate IN LISTS _candidates)
        if (EXISTS "${_candidate}")
            set(${out_var} "${_candidate}" PARENT_SCOPE)
            return()
        endif ()
    endforeach ()
    set(${out_var} "" PARENT_SCOPE)
endfunction()

# sm_add_test(<name> [GUI] SOURCES <...> LIBS <...> [DEFINES <...>] [CLASSES <...>])
# CLASSES：同一个 exe 里含多个 QTest 类时，为每个类注册一个 ctest 条目
#          （main() 按 SM_TEST_CLASS 只跑指定类，日志分文件，失败时能定位到类）。
function(sm_add_test name)
    cmake_parse_arguments(T "GUI" "" "SOURCES;LIBS;DEFINES;CLASSES" ${ARGN})

    add_executable(${name} ${T_SOURCES})
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
        AUTOMOC ON
        AUTORCC ON)

    target_link_libraries(${name} PRIVATE ${T_LIBS} Qt6::Test)
    target_include_directories(${name} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/core
        ${CMAKE_SOURCE_DIR}/src/ui
        ${CMAKE_SOURCE_DIR}/src/utils
        ${CMAKE_SOURCE_DIR}/thirdparty/stb
        ${CMAKE_CURRENT_FUNCTION_LIST_DIR})

    set(scratch "${CMAKE_BINARY_DIR}/tests_tmp/${name}")
    file(MAKE_DIRECTORY "${scratch}")
    target_compile_definitions(${name} PRIVATE
        SM_TEST_SCRATCH_DIR="${scratch}"
        ${T_DEFINES})

    # 通过 tests/run_test.cmake 间接运行：Windows 下 Qt Test 的默认日志走控制台句柄，
    # ctest 重定向后拿不到输出；脚本用 -o 落盘，失败时回显断言。
    set(_test_names "")
    if (T_CLASSES)
        foreach (_class IN LISTS T_CLASSES)
            string(TOLOWER "${_class}" _suffix)
            string(REGEX REPLACE "^test" "" _suffix "${_suffix}")
            set(_test "${name}_${_suffix}")
            add_test(NAME ${_test} COMMAND ${CMAKE_COMMAND}
                -DTEST_EXE=$<TARGET_FILE:${name}>
                -DTEST_LOG=${scratch}/${_test}.log
                -DTEST_CLASS=${_class}
                -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/run_test.cmake)
            list(APPEND _test_names ${_test})
        endforeach ()
    else ()
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DTEST_EXE=$<TARGET_FILE:${name}>
            -DTEST_LOG=${scratch}/${name}.log
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/run_test.cmake)
        list(APPEND _test_names ${name})
    endif ()
    set_tests_properties(${_test_names} PROPERTIES
        WORKING_DIRECTORY "${scratch}")

    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${name}> $<TARGET_FILE_DIR:${name}>
        COMMAND_EXPAND_LISTS
        COMMENT "Deploying Qt runtime DLLs for ${name}")

    # MinGW 运行库是编译器隐式链接的，不在 TARGET_RUNTIME_DLLS 里
    if (MINGW)
        get_filename_component(_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
        foreach (_dll libgcc_s_seh-1.dll libgcc_s_dw2-1.dll libstdc++-6.dll libwinpthread-1.dll)
            if (EXISTS "${_mingw_bin}/${_dll}")
                add_custom_command(TARGET ${name} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_mingw_bin}/${_dll}" $<TARGET_FILE_DIR:${name}>)
            endif ()
        endforeach ()
    endif ()

    if (T_GUI)
        # 测试 exe 也在独立目录运行：部署 Qt 图片格式插件（tst_ui 的异步 GIF 解码依赖 qgif.dll）
        sm_find_qt_plugin(_imageformats "imageformats")
        if (_imageformats)
            add_custom_command(TARGET ${name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${_imageformats}" "$<TARGET_FILE_DIR:${name}>/imageformats"
                COMMENT "Deploying Qt image format plugins for ${name}")
        else ()
            message(WARNING "imageformats plugins not found for ${name}")
        endif ()

        sm_find_qt_plugin(_offscreen "platforms/qoffscreen.dll")
        if (_offscreen)
            add_custom_command(TARGET ${name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${name}>/platforms"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_offscreen}" "$<TARGET_FILE_DIR:${name}>/platforms/qoffscreen.dll"
                COMMENT "Deploying qoffscreen platform plugin for ${name}")
        else ()
            message(WARNING "qoffscreen.dll not found — ${name} needs QT_QPA_PLATFORM_PLUGIN_PATH")
        endif ()
        set_tests_properties(${_test_names} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif ()
endfunction()

add_subdirectory(unit)
add_subdirectory(ui)
