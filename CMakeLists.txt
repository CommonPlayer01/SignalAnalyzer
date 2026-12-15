# ---------------------------------------------------------------------------
# 信号分析器：读取 txt 格式的采样数据，显示时域波形、幅值谱和自功率谱。
#
# 四个 target：
#   SignalCoreLib   核心算法库（FFT / 窗函数 / 谱分析 / 有效值 / 文件读取），默认编成动态库，
#                   不依赖 Qt；-DSIGNALCORELIB_BUILD_SHARED=OFF 可变回静态库
#   qcustomplot     第三方绘图库，静态库（third_party/qcustomplot）
#   SignalAnalyzer  主程序，动态链接 SignalCoreLib（运行时加载同目录的 SignalCoreLib.dll），
#                   静态链接 qcustomplot
#   SignalCoreLibTests  核心库的单元测试，默认参与构建；GoogleTest 拿不到时自动跳过
#
# 目录：
#   SignalCoreLib/   核心算法库，tests/ 是它的单元测试
#   SignalAnalyzer/  主程序，含 include/ src/ 和 .ui / .qrc
#   samples/         测试数据：首行 "fs=...,N=..."，之后每行一个采样值
#   third_party/     第三方库
#
# 配置 / 构建 / 测试用 CMakePresets.json 里的预设（需要 CMake 3.21 以上）：
#   cmake --preset vs142
#   cmake --build --preset vs142-release
#   ctest --preset vs142-test
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.16)

project(SignalAnalyzer
    VERSION 1.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 禁用 CMake 内置的 AUTOUIC，由我们手动调用 uic/moc/rcc 精确控制
# （原因：.ui 中使用了自定义控件 QCustomPlot，AUTOUIC 需要额外 include 路径，手动方式更可控）
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

# 输出目录统一
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Qt 组件（Widgets + PrintSupport，PrintSupport 供 qcustomplot 使用）
find_package(Qt6 COMPONENTS Widgets PrintSupport QUIET)
if(NOT Qt6_FOUND)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets PrintSupport)
    set(QT_PKG Qt5)
else()
    set(QT_PKG Qt6)
endif()

# Windows 下禁用控制台窗口（GUI 应用）
if(WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

# MSVC 工具集提示：本项目按 MSVC v142（19.29）验证。
# 若使用 VS 生成器，请通过 -T v142 或 "vs142" 配置预设配置，
# 避免 VS 默认工具集（如 v143/v145）改变编译结果。
if(MSVC)
    message(STATUS "MSVC 编译器版本: ${CMAKE_CXX_COMPILER_VERSION}（要求 v142 / 19.29）")
    if(NOT CMAKE_CXX_COMPILER_VERSION VERSION_LESS 19.30)
        message(WARNING
            "当前 MSVC 版本为 ${CMAKE_CXX_COMPILER_VERSION}，不是 v142(19.29)。"
            "如需使用 v142，请在 VS 中选择 \"vs142\" 配置预设，或使用 -T v142 重新配置。")
    endif()
endif()

# 测试：顶层启用 CTest，子目录里注册的测试才能用 ctest 运行
# （目前注册的是 SignalCoreLib 的单元测试 SignalCoreLibTests，构建完成后逐个登记）
include(CTest)

# 子目录
add_subdirectory(SignalCoreLib)
add_subdirectory(SignalAnalyzer)
