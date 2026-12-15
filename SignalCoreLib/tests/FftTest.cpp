#include <gtest/gtest.h>

#include "SignalCoreLib/Fft.h"
#include "TestCommon.h"

#include <cmath>
#include <complex>
#include <cstddef>
#include <stdexcept>
#include <vector>

using namespace SignalCoreLib;
using Complex = SignalCoreLib::Fft::Complex;

TEST(FftTest, IntegerPeriodSinePeakFrequencyAndAmplitude) {
    const double fs = 256.0;
    const std::size_t n = 64;
    const double f0 = 16.0;
    const double amplitude = 2.0;

    const auto samples = SignalCoreLibTest::makeIntegerPeriodSine(fs, n, f0, amplitude);

    std::vector<Complex> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = Complex(samples[i], 0.0);

    Fft::forward(x);
    // 未归一化的 FFT：整周期正弦在频点 k0 = f0*n/fs 处幅值为 A*n/2
    const std::size_t k0 = static_cast<std::size_t>(f0 * static_cast<double>(n) / fs);
    EXPECT_NEAR(std::abs(x[k0]), amplitude * static_cast<double>(n) / 2.0, 1e-6);
}

// 和朴素 DFT 的结果逐点对比
TEST(FftTest, AgainstNaiveDft) {
    const std::size_t n = 64;
    unsigned long seed = 12345UL;

    std::vector<Complex> x(n);
    for (auto &v : x)
        v = Complex(SignalCoreLibTest::pseudoRandom(seed), SignalCoreLibTest::pseudoRandom(seed));

    std::vector<Complex> y = x;
    Fft::forward(y);

    std::vector<Complex> ref;
    SignalCoreLibTest::naiveDft(x, ref);

    ASSERT_EQ(y.size(), ref.size());
    for (std::size_t k = 0; k < n; ++k)
        EXPECT_NEAR(std::abs(y[k] - ref[k]), 0.0, 1e-9);
}

// 单位脉冲的频谱是平坦的：每个频点的模都相等
TEST(FftTest, ImpulseHasFlatSpectrum) {
    const std::size_t n = 128;
    std::vector<Complex> x(n, Complex(0.0, 0.0));
    x[0] = Complex(1.0, 0.0);

    Fft::forward(x);

    const double target = std::abs(x[0]);
    for (std::size_t k = 0; k < n; ++k)
        EXPECT_NEAR(std::abs(x[k]), target, 1e-9);
}

// 能量守恒：未归一化的 FFT 之后，频域总能量是时域的 N 倍
TEST(FftTest, ParsevalEnergyConservation) {
    const std::size_t n = 256;
    unsigned long seed = 98765UL;

    std::vector<Complex> x(n);
    for (auto &v : x)
        v = Complex(SignalCoreLibTest::pseudoRandom(seed), SignalCoreLibTest::pseudoRandom(seed));

    double timeEnergy = 0.0;
    for (const auto &v : x)
        timeEnergy += std::norm(v);

    Fft::forward(x);

    double freqEnergy = 0.0;
    for (const auto &v : x)
        freqEnergy += std::norm(v);
    EXPECT_NEAR(timeEnergy, freqEnergy / static_cast<double>(n), 1e-9);
}

// 点数不是 2 的幂必须被拒绝：基 2 算法硬算下去会越界写内存
TEST(FftTest, RejectsNonPowerOfTwoSizes) {
    for (const std::size_t n : {3u, 6u, 12u, 1000u}) {
        std::vector<Complex> x(n, Complex(1.0, 0.0));
        EXPECT_THROW(Fft::forward(x), std::invalid_argument) << "n=" << n;
        EXPECT_THROW(Fft::inverse(x), std::invalid_argument) << "n=" << n;
        // 被拒绝时数据不能被改动
        for (const auto &v : x)
            EXPECT_EQ(v, Complex(1.0, 0.0)) << "n=" << n;
    }
}

// 空序列和单点序列是合法的，变换就是它自己
TEST(FftTest, EmptyAndSingleElementAreNoOp) {
    std::vector<Complex> empty;
    EXPECT_NO_THROW(Fft::forward(empty));
    EXPECT_NO_THROW(Fft::inverse(empty));
    EXPECT_TRUE(empty.empty());

    std::vector<Complex> one = {Complex(0.5, -0.25)};
    ASSERT_NO_THROW(Fft::forward(one));
    ASSERT_NO_THROW(Fft::inverse(one));
    EXPECT_EQ(one[0], Complex(0.5, -0.25));
}
