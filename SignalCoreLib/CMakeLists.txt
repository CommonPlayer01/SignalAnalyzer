cmake_minimum_required(VERSION 3.16)

# SignalCoreLib 库工程
# 核心算法库：FFT、窗函数、谱分析、有效值、文件读取。
# 默认编成动态库（Windows 下是 SignalCoreLib.dll + 导入库 SignalCoreLib.lib），
# 用 -DSIGNALCORELIB_BUILD_SHARED=OFF 可以变回静态库。
# 硬性要求：不依赖任何 Qt 界面模块，可在工作线程中安全调用。
project(SignalCoreLib LANGUAGES CXX)

# C++17 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 源码列表
set(SIGNALCORELIB_SOURCES
    src/Fft.cpp
    src/SpectrumAnalyzer.cpp
    src/SignalReader.cpp
    src/WindowFactory.cpp
)

# 公共头文件列表（用于 IDE 展示，非编译必需）
set(SIGNALCORELIB_HEADERS
    include/SignalCoreLib/Export.h
    include/SignalCoreLib/SignalData.h
    include/SignalCoreLib/RmsCalculator.h
    include/SignalCoreLib/Fft.h
    include/SignalCoreLib/IWindow.h
    include/SignalCoreLib/WindowFactory.h
    include/SignalCoreLib/SpectrumAnalyzer.h
    include/SignalCoreLib/SignalReader.h
)

# 库类型开关：ON 是动态库，OFF 是静态库。
# 两种方式下导出宏 SIGNALCORELIB_API 的展开见 include/SignalCoreLib/Export.h
option(SIGNALCORELIB_BUILD_SHARED "Build SignalCoreLib as a shared library (DLL)" ON)

if(SIGNALCORELIB_BUILD_SHARED)
    add_library(SignalCoreLib SHARED
        ${SIGNALCORELIB_SOURCES}
        ${SIGNALCORELIB_HEADERS}
    )
    # 只在编译库本身时定义：Export.h 据此把 SIGNALCORELIB_API 展开成 dllexport。
    # 使用方不定义，展开成 dllimport
    target_compile_definitions(SignalCoreLib PRIVATE SIGNALCORELIB_EXPORTS)
else()
    add_library(SignalCoreLib STATIC
        ${SIGNALCORELIB_SOURCES}
        ${SIGNALCORELIB_HEADERS}
    )
    # 静态库没有导出 / 导入的概念。这个宏必须传给使用方（PUBLIC），
    # 否则它们会把接口当成 dllimport，链接时报 __imp_ 开头的未解析符号
    target_compile_definitions(SignalCoreLib PUBLIC SIGNALCORELIB_STATIC)

    # 静态库默认开启位置无关代码，便于被共享库/插件链接。
    set_target_properties(SignalCoreLib PROPERTIES
        POSITION_INDEPENDENT_CODE ON
    )
endif()

# 仅依赖标准库，不链接 Qt。
# 头文件位于 include/，公共接口使用 SignalCoreLib/ 前缀。
target_include_directories(SignalCoreLib PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# 接口里有 STL 类型（std::string / std::vector / std::unique_ptr）跨 DLL 边界传递，
# 要求库和使用方用同一套编译器和运行时库：放在同一个构建树里（同工具集，Debug 对 Debug）即满足。

# 编译告警（与原有 qmake 的 -Wall -Wextra 保持一致）。
# 源文件含 UTF-8 中文注释：MSVC 需显式指定 /utf-8，避免按系统代码页(GBK)误解析。
if(MSVC)
    target_compile_options(SignalCoreLib PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(SignalCoreLib PRIVATE -Wall -Wextra)
endif()

# 安装规则：头文件与库文件。
# 动态库时 .dll 装到 bin、导入库 .lib 装到 lib；静态库时 .lib 装到 lib
include(GNUInstallDirs)
install(TARGETS SignalCoreLib
    EXPORT SignalCoreLibTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/SignalCoreLib
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# 单独配置本目录时（SignalCoreLib 自己就是顶层工程）要在这里启用 CTest，ctest 才能找到测试；
# 作为子目录时由顶层 CMakeLists.txt 启用
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    include(CTest)
endif()

# ---------------------------------------------------------------------------
# 单元测试：基于 GoogleTest 框架，CTest 驱动。默认开启，SignalCoreLibTests 在 ALL_BUILD 里，
# 正常构建就会编译，ctest --preset vs142-test 运行。
#
# GoogleTest 按下面的顺序获取，前一步成功就不走后一步：
#   1) 已经安装的（如 vcpkg）：find_package(GTest)
#   2) 本地源码：-DSIGNALCORELIB_GTEST_SOURCE_DIR=<googletest 源码目录>
#   3) 联网下载官方发布包：版本和 SHA-256 都固定，解压到构建目录的 _deps/ 下，
#      之后再配置直接复用，不用重新联网
# 三步都拿不到时不让配置失败（否则离线时连 VS 都打不开工程），只警告并跳过单元测试。
# 不需要单元测试时用 -DSIGNALCORELIB_BUILD_TESTS=OFF 关闭。
# ---------------------------------------------------------------------------
option(SIGNALCORELIB_BUILD_TESTS "Build SignalCoreLib unit tests (GoogleTest)" ON)
set(SIGNALCORELIB_GTEST_SOURCE_DIR "" CACHE PATH
    "本地 googletest 源码目录（离线时指定；留空则自动下载到构建目录）")

if(SIGNALCORELIB_BUILD_TESTS)
    # 1) 已经安装的 GoogleTest（如 vcpkg）
    find_package(GTest QUIET)

    # 没有安装好的就用源码：_gtest_src 指向源码根目录（里面有 CMakeLists.txt），拿不到时为空
    set(_gtest_src "")
    set(_gtest_deps "${CMAKE_BINARY_DIR}/_deps")

    if(NOT GTest_FOUND)
        if(SIGNALCORELIB_GTEST_SOURCE_DIR)
            # 2) 本地源码
            if(NOT EXISTS "${SIGNALCORELIB_GTEST_SOURCE_DIR}/CMakeLists.txt")
                message(FATAL_ERROR
                    "SIGNALCORELIB_GTEST_SOURCE_DIR 无效（未找到 CMakeLists.txt）："
                    "${SIGNALCORELIB_GTEST_SOURCE_DIR}")
            endif()
            set(_gtest_src "${SIGNALCORELIB_GTEST_SOURCE_DIR}")
            message(STATUS "GoogleTest: 使用本地源码 ${_gtest_src}")
        else()
            # 3) 联网下载官方发布包。版本和校验值固定，换版本时两处一起改
            set(_gtest_version 1.15.2)
            set(_gtest_sha256 7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926)
            set(_gtest_src "${_gtest_deps}/googletest-${_gtest_version}")

            # 已经下载过（例如第二次配置）就直接复用
            if(NOT EXISTS "${_gtest_src}/CMakeLists.txt")
                # github.com 上的归档地址要先跳转一次，主站连不上时整个下载会卡住；
                # 文件实际由 codeload.github.com 提供，直接下它
                set(_gtest_archive "${_gtest_deps}/googletest-${_gtest_version}.tar.gz")
                # 下载放在独立的脚本进程里做：file(DOWNLOAD) 一失败就会报 CMake 错误，
                # 留在主配置里会让整个配置跟着失败；放进子进程，失败只体现为退出码
                set(_gtest_script "${_gtest_deps}/download-googletest.cmake")
                file(WRITE "${_gtest_script}" [=[
file(DOWNLOAD "${URL}" "${FILE}" STATUS status TIMEOUT 30 EXPECTED_HASH ${HASH} TLS_VERIFY ON)
]=])
                execute_process(
                    COMMAND "${CMAKE_COMMAND}"
                            "-DURL=https://codeload.github.com/google/googletest/tar.gz/refs/tags/v${_gtest_version}"
                            "-DFILE=${_gtest_archive}"
                            "-DHASH=SHA256=${_gtest_sha256}"
                            -P "${_gtest_script}"
                    RESULT_VARIABLE _gtest_download_result
                    OUTPUT_QUIET
                    ERROR_VARIABLE _gtest_download_error)
                if(NOT _gtest_download_result EQUAL 0)
                    # 出错信息里带着下载工具给出的原因，形如 status: [1;"Could not connect to server"]
                    if(_gtest_download_error MATCHES "status: \\[[0-9]+;\"([^\"]*)\"\\]")
                        set(_gtest_reason "${CMAKE_MATCH_1}")
                    else()
                        set(_gtest_reason "${_gtest_download_error}")
                    endif()
                    message(WARNING
                        "GoogleTest ${_gtest_version} 下载失败（${_gtest_reason}），"
                        "单元测试 SignalCoreLibTests 不会构建。"
                        "离线时把 googletest 源码解压到某个目录，"
                        "再用 -DSIGNALCORELIB_GTEST_SOURCE_DIR=<该目录> 重新配置")
                    set(_gtest_src "")
                else()
                    execute_process(
                        COMMAND "${CMAKE_COMMAND}" -E tar xzf "${_gtest_archive}"
                        WORKING_DIRECTORY "${_gtest_deps}"
                        RESULT_VARIABLE _gtest_extract)
                    if(NOT _gtest_extract EQUAL 0 OR NOT EXISTS "${_gtest_src}/CMakeLists.txt")
                        message(WARNING "GoogleTest 发布包解压失败，单元测试 SignalCoreLibTests 不会构建")
                        set(_gtest_src "")
                    endif()
                endif()
            endif()
        endif()
    endif()

    if(GTest_FOUND OR _gtest_src)
        if(NOT GTest_FOUND)
            # MSVC 下强制 gtest 使用动态 CRT（/MD），避免与本工程运行时库不匹配
            set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
            # 不要把 gtest 的头文件和库混进本工程的安装规则
            set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
            # 不进 ALL_BUILD：它只会被 SignalCoreLibTests 带动构建
            add_subdirectory("${_gtest_src}" "${_gtest_deps}/googletest-build" EXCLUDE_FROM_ALL)
            # googletest 1.15.2 的源码里没有 GTest:: 目标，补上别名，
            # 和 find_package(GTest) 提供的目标名保持一致
            if(NOT TARGET GTest::gtest_main)
                add_library(GTest::gtest_main ALIAS gtest_main)
            endif()
        endif()

        add_executable(SignalCoreLibTests
            tests/FftTest.cpp
            tests/WindowTest.cpp
            tests/SpectrumAnalyzerTest.cpp
            tests/RmsTest.cpp
            tests/SignalReaderTest.cpp
        )
        target_link_libraries(SignalCoreLibTests PRIVATE SignalCoreLib GTest::gtest_main)

        if(MSVC)
            target_compile_options(SignalCoreLibTests PRIVATE /W4 /utf-8)
        else()
            target_compile_options(SignalCoreLibTests PRIVATE -Wall -Wextra)
        endif()

        # 构建完之后运行一次 SignalCoreLibTests 列出全部用例，逐个登记给 CTest
        include(GoogleTest)
        gtest_discover_tests(SignalCoreLibTests)
    endif()
endif()