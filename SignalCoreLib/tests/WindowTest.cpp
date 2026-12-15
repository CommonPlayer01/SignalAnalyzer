#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/SignalData.h"
#include "SignalCoreLib/SpectrumAnalyzer.h"
#include "SignalCoreLib/WindowFactory.h"
#include "TestCommon.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>

using namespace SignalCoreLib;
using namespace SignalCoreLibTest;

namespace {

// 测试用的最小工厂：创建汉宁窗
class TestHannFactory : public IWindowFactory {
public:
    std::unique_ptr<IWindow> createWindow() const override { return std::make_unique<HannWindow>(); }
};

} // namespace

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

// 注册表按注册先后列出（注册名，说明文字），界面下拉框直接用它，所以顺序必须稳定
TEST(WindowTest, RegistryListsBuiltinsInOrderWithDescriptions) {
    const auto entries = WindowFactory::entries();
    // 目前内置窗只有 rect / hann 两个，新增窗函数时要同步改这里
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0].first, "rect");
    EXPECT_EQ(entries[0].second, "矩形窗（等效不加窗）");
    EXPECT_EQ(entries[1].first, "hann");
    EXPECT_EQ(entries[1].second, "汉宁窗");

    // names() 和 entries() 顺序一致
    const auto names = WindowFactory::names();
    ASSERT_EQ(names.size(), entries.size());
    for (std::size_t i = 0; i < entries.size(); ++i)
        EXPECT_EQ(names[i], entries[i].first);
}

// 同名重复注册、空工厂都返回 false，注册表保持不变（重名注册不会覆盖原来的说明文字）
TEST(WindowTest, RegistryRejectsDuplicateNameAndNullFactory) {
    const auto before = WindowFactory::entries();

    EXPECT_FALSE(WindowFactory::registerFactory("hann", std::make_unique<TestHannFactory>(), "另一个说明"));
    EXPECT_FALSE(WindowFactory::registerFactory("null-factory", nullptr, "空工厂"));

    const auto after = WindowFactory::entries();
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < before.size(); ++i) {
        EXPECT_EQ(after[i].first, before[i].first);
        EXPECT_EQ(after[i].second, before[i].second);
    }
    EXPECT_EQ(WindowFactory::create("null-factory"), nullptr);
}