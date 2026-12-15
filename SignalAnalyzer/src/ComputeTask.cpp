#include "ComputeTask.h"
#include <QByteArray>
#include <QString>
#include <QVector>
#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>
#include "SignalCoreLib/RmsCalculator.h"
#include "SignalCoreLib/SignalReader.h"
#include "SignalCoreLib/SpectrumAnalyzer.h"
#include "SignalCoreLib/WindowFactory.h"

namespace {

constexpr double kPi = 3.14159265358979323846;
// 时域循环里每隔这么多点检查一次请求是否过期；用位运算取余，所以得是 2 的幂
constexpr std::size_t kStaleCheckStride = 65536;
// 绘图点数的上限，超过就降采样，避免点太多导致绘图卡顿
constexpr std::size_t kMaxDisplayPoints = 50000;

// 点数超过 kMaxDisplayPoints 时每桶只留最小、最大两个点，保住波形包络。
// 结果只用于绘图，result.x / result.y 仍然是全量数据
void downsampleForDisplay(const std::vector<double> &x,
                          const std::vector<double> &y,
                          QVector<double> &outX,
                          QVector<double> &outY)
{
    const std::size_t n = x.size();

    outX.clear();
    outY.clear();
    if (n == 0)
        return;

    // 没超上限就原样拷贝
    if (n <= kMaxDisplayPoints) {
        outX.resize(static_cast<int>(n));
        outY.resize(static_cast<int>(n));
        for (std::size_t i = 0; i < n; ++i) {
            outX[static_cast<int>(i)] = x[i];
            outY[static_cast<int>(i)] = y[i];
        }
        return;
    }

    // 每个桶的点数（向上取整），保证桶数不超过 kMaxDisplayPoints
    const std::size_t bucket = (n + kMaxDisplayPoints - 1) / kMaxDisplayPoints;
    outX.reserve(static_cast<int>(n / bucket * 2 + 4));
    outY.reserve(static_cast<int>(n / bucket * 2 + 4));

    for (std::size_t start = 0; start < n; start += bucket) {
        const std::size_t end = start + bucket < n ? start + bucket : n;

        std::size_t imin = start;
        std::size_t imax = start;
        for (std::size_t i = start + 1; i < end; ++i) {
            if (y[i] < y[imin]) imin = i;
            if (y[i] > y[imax]) imax = i;
        }

        // 按原来的先后顺序输出最小、最大两个点
        const std::size_t first = imin < imax ? imin : imax;
        const std::size_t second = imin < imax ? imax : imin;
        outX.append(x[first]);
        outY.append(y[first]);
        outX.append(x[second]);
        outY.append(y[second]);
    }
}

} // namespace

ComputeTask::ComputeTask(std::shared_ptr<std::atomic<std::uint64_t>> generation)
    : m_generation(std::move(generation))
{}

bool ComputeTask::isStale(quint64 generation) const
{
    return m_generation->load(std::memory_order_relaxed) != generation;
}

// 在计算线程里执行。每个耗时阶段之间都会检查请求是否过期，过期就直接放弃
void ComputeTask::onComputeRequest(const ComputeRequest &request, quint64 generation)
{
    // 排队期间可能又来了新请求，先确认自己没过期
    if (isStale(generation))
        return;

    ComputeResult result;
    result.generation = generation;
    result.signalType = request.signalType;
    result.builtin = request.useBuiltin;
    result.label = request.label;

    SignalCoreLib::SignalData data;
    if (request.useBuiltin) {
        //校验内置信号参数
        if (request.builtinFs <= 0.0 || request.builtinN == 0) {
            result.error = QStringLiteral("内置信号参数非法（fs 或 N 无效）");
            emit computeFinished(generation, result);
            return;
        }

        // 内置正弦 x[n] = A*sin(2*pi*f*n/fs)
        std::vector<double> samples(request.builtinN);
        const double w = 2.0 * kPi * request.builtinFreq / request.builtinFs;
        for (std::size_t i = 0; i < request.builtinN; ++i){
            samples[i] = request.builtinAmp * std::sin(w * static_cast<double>(i));
        }
        data = SignalCoreLib::SignalData(request.builtinFs, std::move(samples));
    } else {
        // 库的接口收 const char*，路径要转成本地编码
        // （Windows 的 ifstream 按系统代码页解释窄字符路径）
        const QByteArray localPath = request.filePath.toLocal8Bit();
        SignalCoreLib::ReadResult read =
            SignalCoreLib::SignalReader::readFile(localPath.constData());
        if (!read.ok) {
            result.error = QString::fromStdString(read.error);
            emit computeFinished(generation, result);
            return;
        }

        result.skippedLines = read.skippedLines;
        data = std::move(read.data);
    }

    // 取数据花了一段时间，这期间可能又来了新请求
    if (isStale(generation))
        return;

    result.ok = true;
    result.fs = data.sampleRate();
    result.pointCount = data.size();

    // 窗函数按名称创建；名称不认识时得到空指针，后面等同不加窗
    const std::unique_ptr<SignalCoreLib::IWindow> window =
        SignalCoreLib::WindowFactory::create(request.windowName.toStdString());
    std::vector<double> xs;
    std::vector<double> ys;

    //加窗仅作用于频谱数据
    if (request.signalType == SignalType::TimeDomain) {
        // 时域：x 是时间（秒），y 是采样值；不做 FFT，所以 fftSize 记为 0
        const std::size_t n = data.size();
        xs.resize(n);
        ys.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            xs[i] = static_cast<double>(i) / data.sampleRate();
            ys[i] = data.at(i);

            // 点数很多时循环耗时，定期检查请求是否过期
            if ((i & (kStaleCheckStride - 1)) == 0 && isStale(generation))
                return;
        }
        result.fftSize = 0;
    } else {
        // 频谱：x 是频率（Hz），y 是幅值或功率
        SignalCoreLib::Spectrum spectrum =
            (request.signalType == SignalType::AmplitudeSpectrum)
                ? SignalCoreLib::SpectrumAnalyzer::amplitudeSpectrum(data, window.get())
                : SignalCoreLib::SpectrumAnalyzer::powerSpectrum(data, window.get());

        result.fftSize = SignalCoreLib::SpectrumAnalyzer::nextPowerOfTwo(data.size());
        // 从 k=1 开始找，跳过直流分量。谱只有直流一个点时（单样本）没有别的可选，峰就是它
        std::size_t peak = spectrum.magnitudes.size() > 1 ? 1 : 0;
        for (std::size_t k = peak + 1; k < spectrum.magnitudes.size(); ++k) {
            if (spectrum.magnitudes[k] > spectrum.magnitudes[peak])
                peak = k;
        }
        if (!spectrum.magnitudes.empty()) {
            result.peakFreq = spectrum.frequencies[peak];
            result.peakMag = spectrum.magnitudes[peak];
        }
        xs = std::move(spectrum.frequencies);
        ys = std::move(spectrum.magnitudes);
    }
    // 有效值按原始样本计算，不受加窗影响
    result.rms = SignalCoreLib::RmsCalculator::compute(data.samples());

    // 算完再确认一次，过期就不发结果
    if (isStale(generation))
        return;

    // 全量数据留给外部使用，绘图只用降采样后的 displayX / displayY
    result.x = std::make_shared<std::vector<double>>(std::move(xs));
    result.y = std::make_shared<std::vector<double>>(std::move(ys));
    downsampleForDisplay(*result.x, *result.y, result.displayX, result.displayY);

    emit computeFinished(generation, result);
}