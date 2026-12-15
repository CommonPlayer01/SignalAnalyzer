#pragma once

#include "SignalCoreLib/Export.h"

#include <vector>
#include <complex>
#include <cstddef>

namespace SignalCoreLib {

// 基 2 FFT，点数必须是 2 的整数次幂，不够的由调用方先零填充；
// 点数不合法时抛 std::invalid_argument（硬算会越界写内存）。
// 空序列和单点序列不做任何处理
class SIGNALCORELIB_API Fft {
public:
    using Complex = std::complex<double>;

    // 原地正向变换，不做 1/N 归一化：幅值为 A 的整周期正弦，
    // 在对应频点上得到的模是 A*N/2
    static void forward(std::vector<Complex>& a);

    // 原地逆向变换，内部已除以 N，forward 之后再 inverse 能还原原序列
    static void inverse(std::vector<Complex>& a);

private:
    // 正反变换共用同一套流程，只是旋转因子的符号和是否除以 N 不同
    static void transform(std::vector<Complex>& a, bool inverse);
    static bool isPowerOfTwo(std::size_t n);
};

} // namespace SignalCoreLib
