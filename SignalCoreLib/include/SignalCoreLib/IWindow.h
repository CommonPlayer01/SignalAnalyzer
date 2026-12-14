#pragma once

#include <vector>
#include <cstddef>
#include <cmath>

namespace SignalCoreLib {

// 窗函数接口：做 FFT 之前给时域样本逐点乘上权值，用来压低频谱泄漏
class IWindow {
public:
    virtual ~IWindow() = default;

    // 标识名，和 WindowFactory 里注册的名称一致
    virtual const char* name() const = 0;

    // 原地加窗，不改变样本个数
    virtual void apply(std::vector<double>& samples) const = 0;

    // 幅值校正因子：加窗后的谱峰乘以它才是真实幅值
    virtual double correctionFactor() const = 0;
};

// 矩形窗：各点权值都是 1，等效不加窗
class RectWindow : public IWindow {
public:
    const char* name() const override { return "rect"; }

    void apply(std::vector<double>& samples) const override {
        (void)samples;
    }

    double correctionFactor() const override { return 1.0; }
};

// w[n] = 0.5 * (1 - cos(2*PI*n/(N-1)))，校正因子 2
class HannWindow : public IWindow {
public:
    const char* name() const override { return "hann"; }

    void apply(std::vector<double>& samples) const override {
        const std::size_t n = samples.size();
        if (n <= 1) {
            return;
        }
        const double denom = static_cast<double>(n - 1);
        for (std::size_t i = 0; i < n; ++i) {
            const double w = 0.5 * (1.0 - std::cos(2.0 * kPi * static_cast<double>(i) / denom));
            samples[i] *= w;
        }
    }

    double correctionFactor() const override { return 2.0; }

private:
    static constexpr double kPi = 3.14159265358979323846;
};

} // namespace SignalCoreLib