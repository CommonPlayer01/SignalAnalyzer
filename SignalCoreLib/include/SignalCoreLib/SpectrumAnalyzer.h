#pragma once

#include "SignalCoreLib/Fft.h"
#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/SignalData.h"

#include <vector>
#include <complex>
#include <memory>
#include <cstddef>

namespace SignalCoreLib {

struct Spectrum {
    std::vector<double> frequencies; // Hz
    std::vector<double> magnitudes;
};

// 幅值谱和自功率谱，都是单边谱；window 传 nullptr 等同矩形窗
class SpectrumAnalyzer {
public:
    static Spectrum amplitudeSpectrum(const SignalData& data, const IWindow* window);

    static Spectrum powerSpectrum(const SignalData& data, const IWindow* window);

    static std::vector<double> frequencyAxis(double fs, std::size_t fftSize);

    // 不小于 n 的最小 2 次幂
    static std::size_t nextPowerOfTwo(std::size_t n);

private:
    static Spectrum computeSpectrum(const SignalData& data, const IWindow* window, bool power);
};

} // namespace SignalCoreLib
