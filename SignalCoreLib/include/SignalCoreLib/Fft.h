#pragma once

#include <vector>
#include <complex>
#include <cstddef>

namespace SignalCoreLib {

// 基 2 FFT，点数必须是 2 的整数次幂，不够的由调用方先零填充
class Fft {
public:
    using Complex = std::complex<double>;

    static void forward(std::vector<Complex>& a);

    static void inverse(std::vector<Complex>& a);

private:
    static void transform(std::vector<Complex>& a, bool inverse);
    static bool isPowerOfTwo(std::size_t n);
};

} // namespace SignalCoreLib
