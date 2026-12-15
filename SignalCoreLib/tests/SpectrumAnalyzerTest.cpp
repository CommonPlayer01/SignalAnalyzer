#include "SignalCoreLib/SignalData.h"
#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/SpectrumAnalyzer.h"
#include "TestCommon.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

using namespace SignalCoreLib;
using namespace SignalCoreLibTest;

// 用例 6：自功率谱 = 幅值谱模平方（单边谱）
TEST(SpectrumAnalyzerTest, PowerSpectrumEqualsSquaredAmplitudeSpectrum) {
    const double fs = 256.0;
    const std::size_t n = 64;
    unsigned long seed = 2024;

    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i) {
        x[i] = pseudoRandom(seed);
    }
    const SignalData data(fs, std::move(x));

    const Spectrum amp = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    const Spectrum pw = SpectrumAnalyzer::powerSpectrum(data, nullptr);
    EXPECT_EQ(pw.magnitudes.size(), amp.magnitudes.size());
    EXPECT_EQ(pw.magnitudes.size(), n / 2 + 1);
    for (std::size_t k = 0; k < pw.magnitudes.size(); ++k) {
        const double expected = amp.magnitudes[k] * amp.magnitudes[k];
        EXPECT_NEAR(pw.magnitudes[k], expected, 1e-9 * (1.0 + expected));
    }
}

// 用例补充：样本数不是 2 的幂时会末尾补零，归一化必须按实际样本数算，补零不能改变幅值。
// fs=1000、N=1000、f0=125 Hz 是整周期信号，补零到 1024 点后正好落在第 128 个频点上
TEST(SpectrumAnalyzerTest, ZeroPaddingKeepsAmplitude) {
    const double fs = 1000.0;
    const std::size_t n = 1000;
    const double f0 = 125.0;
    const double a = 2.0;
    const std::size_t k0 = 128;

    const SignalData data(fs, makeIntegerPeriodSine(fs, n, f0, a));
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    ASSERT_EQ(spec.magnitudes.size(), 1024 / 2 + 1);
    EXPECT_NEAR(spec.frequencies[k0], f0, 1e-9);
    EXPECT_NEAR(spec.magnitudes[k0], a, 1e-9);
    // 其余频点都不高于谱峰
    for (std::size_t k = 1; k < spec.magnitudes.size(); ++k)
        EXPECT_LE(spec.magnitudes[k], spec.magnitudes[k0] + 1e-12) << "k=" << k;
}

// 加窗之后补零同样不改变幅值（汉宁窗有限点数的固有误差在 0.1% 量级）
TEST(SpectrumAnalyzerTest, ZeroPaddingKeepsAmplitudeWithHannWindow) {
    const double fs = 1000.0;
    const std::size_t n = 1000;
    const double f0 = 125.0;
    const double a = 5.0;
    const std::size_t k0 = 128;

    const SignalData data(fs, makeIntegerPeriodSine(fs, n, f0, a));
    const HannWindow hann;
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, &hann);
    ASSERT_EQ(spec.magnitudes.size(), 1024 / 2 + 1);
    EXPECT_NEAR(spec.magnitudes[k0], a, 0.002 * a);
}

// 直流分量的幅值补零后也不变
TEST(SpectrumAnalyzerTest, ZeroPaddingKeepsDcLevel) {
    const SignalData data(1000.0, std::vector<double>(1000, 3.5));
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    ASSERT_FALSE(spec.magnitudes.empty());
    EXPECT_NEAR(spec.magnitudes[0], 3.5, 1e-9);
}

// 补零时自功率谱仍然是幅值谱的平方
TEST(SpectrumAnalyzerTest, PowerSpectrumWithZeroPaddingEqualsSquaredAmplitude) {
    const double fs = 1000.0;
    const std::size_t n = 1000;
    unsigned long seed = 777;

    std::vector<double> x(n);
    for (std::size_t i = 0; i < n; ++i)
        x[i] = pseudoRandom(seed);
    const SignalData data(fs, std::move(x));

    const Spectrum amp = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    const Spectrum pw = SpectrumAnalyzer::powerSpectrum(data, nullptr);
    ASSERT_EQ(pw.magnitudes.size(), amp.magnitudes.size());
    for (std::size_t k = 0; k < pw.magnitudes.size(); ++k) {
        const double expected = amp.magnitudes[k] * amp.magnitudes[k];
        EXPECT_NEAR(pw.magnitudes[k], expected, 1e-9 * (1.0 + expected));
    }
}

// 没有样本：只有直流一个点，幅值为 0，不能出现 NaN
TEST(SpectrumAnalyzerTest, EmptySignalHasNoNaN) {
    const SignalData data(1000.0, std::vector<double>());
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    ASSERT_EQ(spec.magnitudes.size(), 1u);
    EXPECT_DOUBLE_EQ(spec.magnitudes[0], 0.0);
}

// 只有一个样本：谱只有直流一个点，幅值就是样本值
TEST(SpectrumAnalyzerTest, SingleSampleSpectrumHasOnlyDc) {
    const SignalData data(1000.0, std::vector<double>{0.75});
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
    ASSERT_EQ(spec.frequencies.size(), 1u);
    ASSERT_EQ(spec.magnitudes.size(), 1u);
    EXPECT_DOUBLE_EQ(spec.frequencies[0], 0.0);
    EXPECT_NEAR(spec.magnitudes[0], 0.75, 1e-12);
}
