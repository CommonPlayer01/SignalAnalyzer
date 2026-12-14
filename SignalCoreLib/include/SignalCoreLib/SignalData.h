#pragma once

#include <vector>
#include <string>
#include <cstddef>

namespace SignalCoreLib {

// 一段时域信号：采样率 fs（Hz）和按时间先后排列的样本点
class SignalData {
public:
    SignalData() = default;
    SignalData(double sampleRate, std::vector<double> samples)
        : fs_(sampleRate), samples_(std::move(samples)) {}

    double sampleRate() const { return fs_; }

    std::size_t size() const { return samples_.size(); }

    const std::vector<double>& samples() const { return samples_; }

    double at(std::size_t i) const { return samples_[i]; }

private:
    double fs_ = 0.0;
    std::vector<double> samples_;
};

} // namespace SignalCoreLib
