// 调用冒烟测试：不依赖测试框架，直接调用 SignalCoreLib 的公开接口，
// 逐项打印 PASS / FAIL，全部通过时进程返回 0。已注册到 CTest
#include "SignalCoreLib/Fft.h"
#include "SignalCoreLib/IWindow.h"
#include "SignalCoreLib/RmsCalculator.h"
#include "SignalCoreLib/SignalData.h"
#include "SignalCoreLib/SignalReader.h"
#include "SignalCoreLib/SpectrumAnalyzer.h"
#include "SignalCoreLib/WindowFactory.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;

int g_failures = 0;

// 打印一项检查结果，失败时累加计数
void check(const char *name, bool pass, const char *detail)
{
    std::printf("[%s] %-42s %s\n", pass ? "PASS" : "FAIL", name, detail);
    if (!pass)
        ++g_failures;
}

std::vector<double> makeSine(double fs, std::size_t n, double f0, double amplitude)
{
    std::vector<double> samples(n);
    for (std::size_t i = 0; i < n; ++i) {
        samples[i] = amplitude
                     * std::sin(2.0 * kPi * f0 * static_cast<double>(i) / fs);
    }
    return samples;
}

// 跳过直流分量找谱峰
std::size_t findPeak(const SignalCoreLib::Spectrum &spectrum)
{
    std::size_t peak = 0;
    for (std::size_t k = 1; k < spectrum.magnitudes.size(); ++k) {
        if (spectrum.magnitudes[k] > spectrum.magnitudes[peak])
            peak = k;
    }
    return peak;
}

} // namespace

int main()
{
    using namespace SignalCoreLib;

    {
        std::vector<Fft::Complex> buffer(64);
        for (std::size_t i = 0; i < buffer.size(); ++i) {
            const double t = static_cast<double>(i);
            buffer[i] = Fft::Complex(std::sin(0.1 * t), 0.3 * std::cos(0.2 * t));
        }
        const std::vector<Fft::Complex> original = buffer;

        Fft::forward(buffer);
        Fft::inverse(buffer);

        double maxError = 0.0;
        for (std::size_t i = 0; i < buffer.size(); ++i)
            maxError = std::max(maxError, std::abs(buffer[i] - original[i]));

        char detail[128] = {};
        std::snprintf(detail, sizeof(detail), "maxErr=%.2e", maxError);
        check("Fft::forward + Fft::inverse roundtrip", maxError < 1e-9, detail);
    }

    {
        // 点数不是 2 的幂必须被拒绝：基 2 算法硬算下去会越界写内存
        std::vector<Fft::Complex> buffer(3, Fft::Complex(1.0, 0.0));
        bool forwardRejected = false;
        bool inverseRejected = false;
        try {
            Fft::forward(buffer);
        } catch (const std::invalid_argument &) {
            forwardRejected = true;
        }
        try {
            Fft::inverse(buffer);
        } catch (const std::invalid_argument &) {
            inverseRejected = true;
        }

        // 合法点数（含空序列和单点）不能抛，正反变换之后要还原
        bool validAccepted = true;
        for (std::size_t n : {std::size_t(0), std::size_t(1), std::size_t(2), std::size_t(64)}) {
            std::vector<Fft::Complex> ok(n, Fft::Complex(0.5, -0.25));
            try {
                Fft::forward(ok);
                Fft::inverse(ok);
            } catch (...) {
                validAccepted = false;
            }
            for (const Fft::Complex &value : ok) {
                validAccepted = validAccepted && std::fabs(value.real() - 0.5) < 1e-12
                                && std::fabs(value.imag() + 0.25) < 1e-12;
            }
        }
        check("Fft rejects non power-of-two sizes",
              forwardRejected && inverseRejected && validAccepted,
              forwardRejected && inverseRejected ? "size 3 throws std::invalid_argument"
                                                 : "size 3 NOT rejected");
    }

    {
        const auto rect = WindowFactory::create("rect");
        const auto hann = WindowFactory::create("hann");
        const auto names = WindowFactory::names();

        char detail[128] = {};
        std::snprintf(detail, sizeof(detail), "registered=%d", static_cast<int>(names.size()));
        check("WindowFactory::create(\"rect\"/\"hann\")",
              rect != nullptr && hann != nullptr && !names.empty(), detail);
    }

    {
        // 界面下拉框直接列出 entries()：每项是（注册名，说明文字），按注册先后排序，
        // 和 names() 一一对应，说明文字不能为空
        const auto names = WindowFactory::names();
        const auto entries = WindowFactory::entries();
        bool consistent = !entries.empty() && names.size() == entries.size();
        for (std::size_t i = 0; consistent && i < entries.size(); ++i) {
            consistent = entries[i].first == names[i] && !entries[i].second.empty();
        }

        char detail[160] = {};
        std::snprintf(detail, sizeof(detail), "entries=%d, first=\"%s\"",
                      static_cast<int>(entries.size()),
                      entries.empty() ? "" : entries.front().second.c_str());
        check("WindowFactory::entries lists name + description", consistent, detail);
    }

    {
        // 幅值谱：fs=256、N=64 时频点间隔 4 Hz，f0=16 Hz 恰好落在频点上，
        // 谱峰的频率和幅值都应该准确
        const double fs = 256.0;
        const std::size_t n = 64;
        const double f0 = 16.0;
        const double amplitude = 2.0;

        const SignalData data(fs, makeSine(fs, n, f0, amplitude));
        const Spectrum spectrum = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
        const std::size_t peak = findPeak(spectrum);

        char detail[160] = {};
        std::snprintf(detail, sizeof(detail), "peak=%.2f Hz, amp=%.4f",
                      spectrum.frequencies[peak], spectrum.magnitudes[peak]);
        check("SpectrumAnalyzer::amplitudeSpectrum",
              spectrum.magnitudes.size() == n / 2 + 1
                  && std::fabs(spectrum.frequencies[peak] - f0) < 1e-9
                  && std::fabs(spectrum.magnitudes[peak] - amplitude) < 1e-6,
              detail);
    }

    {
        // 补零不改变幅值：N=1000 不是 2 的幂，会补零到 1024 点。
        // f0=125 Hz 是整周期（第 125 个频点），补零后在 1024 点的频点上正好是第 128 个点
        // （125*1024/1000），仍然落在频点上，谱峰读到的应该还是真实幅值
        const double fs = 1000.0;
        const std::size_t n = 1000;
        const double f0 = 125.0;
        const double amplitude = 2.0;

        const SignalData data(fs, makeSine(fs, n, f0, amplitude));
        const Spectrum spectrum = SpectrumAnalyzer::amplitudeSpectrum(data, nullptr);
        const std::size_t peak = findPeak(spectrum);

        char detail[160] = {};
        std::snprintf(detail, sizeof(detail), "fftSize=%d, peak=%.3f Hz, amp=%.6f",
                      static_cast<int>(SpectrumAnalyzer::nextPowerOfTwo(n)),
                      spectrum.frequencies[peak],
                      spectrum.magnitudes[peak]);
        check("SpectrumAnalyzer: zero padding keeps amplitude",
              spectrum.magnitudes.size() == 1024 / 2 + 1
                  && std::fabs(spectrum.frequencies[peak] - f0) < 1e-9
                  && std::fabs(spectrum.magnitudes[peak] - amplitude) < 1e-9,
              detail);
    }

    {
        // 汉宁窗：谱峰乘校正因子后应恢复真实幅值；有限点数会带来误差，容差取 5%
        const double fs = 256.0;
        const std::size_t n = 64;
        const double amplitude = 5.0;

        const SignalData data(fs, makeSine(fs, n, 16.0, amplitude));
        const HannWindow hann;
        const Spectrum spectrum = SpectrumAnalyzer::amplitudeSpectrum(data, &hann);
        const std::size_t peak = findPeak(spectrum);

        char detail[160] = {};
        std::snprintf(detail, sizeof(detail), "peakAmp=%.4f, expected=%.1f",
                      spectrum.magnitudes[peak], amplitude);
        check("HannWindow correction factor",
              std::fabs(spectrum.magnitudes[peak] - amplitude) < 0.05 * amplitude,
              detail);
    }

    {
        // 有效值：幅值为 10 的整周期正弦，有效值应为 10/√2
        const double rms = RmsCalculator::compute(makeSine(2560.0, 4096, 50.0, 10.0));
        char detail[128] = {};
        std::snprintf(detail, sizeof(detail), "rms=%.6f, expected=%.6f",
                      rms, 10.0 / std::sqrt(2.0));
        check("RmsCalculator::compute", std::fabs(rms - 10.0 / std::sqrt(2.0)) < 1e-6, detail);
    }

    {
        // bad-line 在 2.0 和 4.0 之间，按等间隔插值成 3.0；样本数是 4 而不是 3
        const std::string text = "fs=2560,N=4096\n1.0\n2.0\nbad-line\n4.0\n";
        const ReadResult result = SignalReader::parse(text);
        const bool interpOk = result.ok && result.data.size() == 4
                              && result.skippedLines == 1
                              && std::fabs(result.data.sampleRate() - 2560.0) < 1e-9
                              && std::fabs(result.data.at(2) - 3.0) < 1e-9;

        char detail[160] = {};
        std::snprintf(detail, sizeof(detail), "ok=%d, samples=%d, skipped=%d, x[2]=%.3f",
                      result.ok ? 1 : 0,
                      static_cast<int>(result.data.size()),
                      static_cast<int>(result.skippedLines),
                      result.data.size() > 2 ? result.data.at(2) : -1.0);
        check("SignalReader::parse", interpOk, detail);
    }

    std::printf("\nSignalCoreLib smoke test: %s (%d failure(s))\n",
                g_failures == 0 ? "OK" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}