# UI 测试：core + ui 源码只编译一次（排除 main.cpp / appcontroller.cpp）。
# appcontroller 负责托盘/全局热键/单实例，属于进程级行为，转 tests/README.md 的手工清单。
file(GLOB_RECURSE UI_SOURCES ${CMAKE_SOURCE_DIR}/src/*.cpp)
file(GLOB_RECURSE UI_HEADERS
    ${CMAKE_SOURCE_DIR}/src/*.h
    ${CMAKE_SOURCE_DIR}/src/*.hpp)
list(REMOVE_ITEM UI_SOURCES
    ${CMAKE_SOURCE_DIR}/src/main.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/appcontroller.cpp)

sm_add_test(tst_ui
    GUI
    CLASSES
        TestSettingsPage
        TestMainWindow
    SOURCES
        main.cpp
        test_settingspage.cpp
        test_mainwindow.cpp
        ${UI_SOURCES}
        ${UI_HEADERS}
        ${CMAKE_SOURCE_DIR}/resources.qrc
    LIBS
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Concurrent
        Qt6::Network)
