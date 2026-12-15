#pragma once

// SIGNALCORELIB_API：加在实现在 .cpp 里的类上（Fft / SpectrumAnalyzer / SignalReader /
// WindowFactory），决定这些类的符号是导出还是导入。
//
// 动态库构建（默认，-DSIGNALCORELIB_BUILD_SHARED=ON）：
//   编译库本身（CMake 定义了 SIGNALCORELIB_EXPORTS）时展开成 dllexport，
//     符号写进 SignalCoreLib.dll 的导出表；
//   使用方（主程序、测试程序）展开成 dllimport，通过导入库 SignalCoreLib.lib 转调 DLL。
// 静态库构建（-DSIGNALCORELIB_BUILD_SHARED=OFF，CMake 定义 SIGNALCORELIB_STATIC）：展开为空。
//
// 只有头文件里就写完实现的类型不用加（SignalData、RmsCalculator、IWindow 及其派生窗）：
// 它们的代码直接展开在各自的编译单元里，调用走 vtable，不需要跨 DLL 链接。
#if defined(SIGNALCORELIB_STATIC)
#define SIGNALCORELIB_API
#elif defined(_WIN32)
#if defined(SIGNALCORELIB_EXPORTS)
#define SIGNALCORELIB_API __declspec(dllexport)
#else
#define SIGNALCORELIB_API __declspec(dllimport)
#endif
#else
// GCC / Clang：默认可见性本身就是导出，显式声明是为了配合 -fvisibility=hidden 时不丢符号
#define SIGNALCORELIB_API __attribute__((visibility("default")))
#endif
