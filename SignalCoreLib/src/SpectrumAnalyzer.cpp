#include "SignalCoreLib/SpectrumAnalyzer.h"

#include <cmath>

namespace SignalCoreLib {

// 补零后的 FFT 点数：不小于 n 的最小 2 次幂（n 为 0 时返回 1）
std::size_t SpectrumAnalyzer::nextPowerOfTwo(std::size_t n) {
    std::size_t p = 1;
    while (p < n) {
        p <<= 1;
    }
    return p;
}

// 第 k 个频点的频率是 fs*k/fftSize，共 fftSize/2 + 1 个点（单边谱）
std::vector<double> SpectrumAnalyzer::frequencyAxis(double fs, std::size_t fftSize) {
    std::vector<double> freqs;
    freqs.reserve(fftSize / 2 + 1);
    for (std::size_t k = 0; k <= fftSize / 2; ++k) {
        freqs.push_back(fs * static_cast<double>(k) / static_cast<double>(fftSize));
    }
    return freqs;
}

// 公共流程：补零 -> 加窗 -> FFT -> 取单边谱并归一化。power 为 true 时输出幅值的平方
Spectrum SpectrumAnalyzer::computeSpectrum(const SignalData& data, const IWindow* window, bool power) {
    const std::size_t nRaw = data.size();
    const std::size_t nFft = nextPowerOfTwo(nRaw);
    // 原始样本放在前面，后面补零到 nFft
    std::vector<Fft::Complex> buf(nFft, Fft::Complex(0.0, 0.0));
    for (std::size_t i = 0; i < nRaw; ++i) {
        buf[i] = Fft::Complex(data.at(i), 0.0);
    }

    double correction = 1.0;
    if (window != nullptr) {
        // 只给原始样本加窗，补零部分不乘窗，所以窗长是 nRaw 而不是 nFft
        std::vector<double> realPart(nRaw);
        for (std::size_t i = 0; i < nRaw; ++i) {
            realPart[i] = buf[i].real();
        }
        window->apply(realPart);
        for (std::size_t i = 0; i < nRaw; ++i) {
            buf[i] = Fft::Complex(realPart[i], 0.0);
        }
        correction = window->correctionFactor();
    }

    Fft::forward(buf);
    Spectrum spec;
    spec.frequencies = frequencyAxis(data.sampleRate(), nFft);

    const std::size_t half = nFft / 2; // Nyquist 频点的下标
    spec.magnitudes.reserve(half + 1);

    // 单边谱：2/N 归一化恢复正弦幅值，直流和 Nyquist 分量只乘 1/N；再乘窗的校正因子。
    // N 必须是原始样本数 nRaw：补零只是在频域上把采样加密，并不增加信号能量，
    // 拿 nFft 做分母会把补过零的信号的幅值整体压低 nRaw/nFft 倍
    const double n = static_cast<double>(nRaw > 0 ? nRaw : 1); // 没有样本时幅值本来就是 0，这里只是避免除零
    for (std::size_t k = 0; k <= half; ++k) {
        double mag = std::abs(buf[k]);
        double norm;
        if (k == 0 || k == half) {
            norm = mag / n;
        } else {
            norm = 2.0 * mag / n;
        }
        norm *= correction;

        // 自功率谱 = 幅值谱模平方
        if (power) {
            spec.magnitudes.push_back(norm * norm);
        } else {
            spec.magnitudes.push_back(norm);
        }
    }

    return spec;
}

Spectrum SpectrumAnalyzer::amplitudeSpectrum(const SignalData& data, const IWindow* window) {
    return computeSpectrum(data, window, false);
}

Spectrum SpectrumAnalyzer::powerSpectrum(const SignalData& data, const IWindow* window) {
    return computeSpectrum(data, window, true);
}

} // namespace SignalCoreLib
