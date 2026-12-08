# 单元测试：每个测试只编译它需要的生产源码（不建 sm_core 静态库）
sm_add_test(tst_config
    SOURCES
        tst_config.cpp
        ${CMAKE_SOURCE_DIR}/src/core/configmanager.cpp
    LIBS Qt6::Core)

sm_add_test(tst_sort
    SOURCES
        tst_sort.cpp
        ${CMAKE_SOURCE_DIR}/src/core/stickersort.cpp
    LIBS Qt6::Core)

sm_add_test(tst_librarystructure
    SOURCES
        tst_librarystructure.cpp
        ${CMAKE_SOURCE_DIR}/src/core/librarystructure.cpp
        ${CMAKE_SOURCE_DIR}/src/core/imageloader.cpp
    LIBS Qt6::Core Qt6::Gui)

sm_add_test(tst_recentusage
    SOURCES
        tst_recentusage.cpp
        ${CMAKE_SOURCE_DIR}/src/core/recentusage.cpp
    LIBS Qt6::Core)

sm_add_test(tst_fsutil
    SOURCES tst_fsutil.cpp
    LIBS Qt6::Core Qt6::Gui)

sm_add_test(tst_util
    SOURCES
        tst_util.cpp
        ${CMAKE_SOURCE_DIR}/src/core/convertcodetostring.cpp
        ${CMAKE_SOURCE_DIR}/src/core/updatechecker.cpp
    LIBS Qt6::Core Qt6::Gui Qt6::Network)

sm_add_test(tst_imageformat
    SOURCES
        tst_imageformat.cpp
        ${CMAKE_SOURCE_DIR}/src/core/imageloader.cpp
    LIBS Qt6::Core Qt6::Gui)
