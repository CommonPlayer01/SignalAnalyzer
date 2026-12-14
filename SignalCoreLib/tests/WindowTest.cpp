#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/SignalData.h"
#include "SignalCoreLib/SpectrumAnalyzer.h"
#include "SignalCoreLib/WindowFactory.h"
#include "TestCommon.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>

using namespace SignalCoreLib;
using namespace SignalCoreLibTest;

// 用例 5：汉宁窗加窗后谱峰乘校正因子 2，恢复真实幅值
TEST(WindowTest, HannCorrectionFactorRestoresAmplitude) {
    EXPECT_DOUBLE_EQ(HannWindow().correctionFactor(), 2.0);
    EXPECT_DOUBLE_EQ(RectWindow().correctionFactor(), 1.0);

    const double fs = 256.0;
    const std::size_t n = 64;
    const double f0 = 16.0;
    const double a = 5.0;

    const SignalData data(fs, makeIntegerPeriodSine(fs, n, f0, a));
    const HannWindow hann;
    const Spectrum spec = SpectrumAnalyzer::amplitudeSpectrum(data, &hann);
    const std::size_t peak = findPeakBin(spec);
    EXPECT_NEAR(spec.frequencies[peak], f0, 1e-9);
    // 有限点数带来的误差约 1.6%，容差取 5%
    EXPECT_NEAR(spec.magnitudes[peak], a, 0.05 * a);
}

// 工厂按名称创建内置窗，未注册的名称返回 nullptr
TEST(WindowTest, FactoryCreatesBuiltinWindowsByName) {
    const auto rect = WindowFactory::create("rect");
    const auto hann = WindowFactory::create("hann");
    ASSERT_NE(rect, nullptr);
    ASSERT_NE(hann, nullptr);
    EXPECT_STREQ(rect->name(), "rect");
    EXPECT_STREQ(hann->name(), "hann");
    EXPECT_EQ(WindowFactory::create("unknown"), nullptr);
    const auto names = WindowFactory::names();
    // 目前内置窗只有 rect / hann 两个，新增窗函数时要同步改这里
    EXPECT_EQ(names.size(), 2u);
    EXPECT_NE(std::find(names.begin(), names.end(), "rect"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), "hann"), names.end());
}