#pragma once

#include "SignalCoreLib/Export.h"
#include "SignalCoreLib/Fft.h"
#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/SignalData.h"

#include <vector>
#include <complex>
#include <memory>
#include <cstddef>

namespace SignalCoreLib {

// 单边谱：frequencies 和 magnitudes 等长，第 k 个点对应频率 fs*k/fftSize，
// 第 0 个点是直流，最后一个是 Nyquist 频率
struct Spectrum {
    std::vector<double> frequencies; // Hz
    std::vector<double> magnitudes; // 幅值谱是线性幅值，自功率谱是它的平方
};

// 幅值谱和自功率谱，都是单边谱；window 传 nullptr 等同矩形窗
// FFT 点数取不小于样本数的最小 2 次幂，样本不足的部分在末尾补零。
// 归一化按实际样本数做，补零不会改变幅值的量级；但补零后频点是 fs*k/fftSize，
// 整周期信号只有在样本数本身就是 2 的幂时才正好落在频点上，否则谱峰会略偏离真实值
class SIGNALCORELIB_API SpectrumAnalyzer {
public:
    // 线性幅值谱：落在频点上的正弦分量，在谱峰处读到的就是它的幅值
    static Spectrum amplitudeSpectrum(const SignalData& data, const IWindow* window);

    // 自功率谱：幅值谱的平方
    static Spectrum powerSpectrum(const SignalData& data, const IWindow* window);

    // 单边谱的频率轴：从 0 到 fs/2，共 fftSize/2 + 1 个点，间隔 fs/fftSize
    static std::vector<double> frequencyAxis(double fs, std::size_t fftSize);

    // 不小于 n 的最小 2 次幂
    static std::size_t nextPowerOfTwo(std::size_t n);

private:
    static Spectrum computeSpectrum(const SignalData& data, const IWindow* window, bool power);
};

} // namespace SignalCoreLib
