#pragma once
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cstddef>
#include <memory>
#include <vector>

enum class SignalType {
    TimeDomain = 0,
    AmplitudeSpectrum = 1,
    PowerSpectrum = 2
};

struct ComputeRequest {
    QString filePath;
    SignalType signalType = SignalType::TimeDomain;
    QString windowName; // "rect" / "hann"

    bool useBuiltin = false;
    double builtinFreq = 0.0;
    double builtinAmp = 0.0;
    double builtinFs = 0.0;
    std::size_t builtinN = 0;

    QString label; // 图例名
};

struct ComputeResult {
    quint64 generation = 0;
    bool ok = false;
    QString error;
    int skippedLines = 0;

    std::shared_ptr<const std::vector<double>> x; // 全量数据，时域为秒，频谱为 Hz
    std::shared_ptr<const std::vector<double>> y;

    QVector<double> displayX; // 工作线程降采样后的绘图数据
    QVector<double> displayY;

    double fs = 0.0;
    std::size_t pointCount = 0;
    std::size_t fftSize = 0;
    double rms = 0.0;
    double peakFreq = 0.0;
    double peakMag = 0.0;
    SignalType signalType = SignalType::TimeDomain;

    bool builtin = false; // 自验（内置正弦）结果
    QString label;
};

struct ScanResult {
    quint64 generation = 0;
    QStringList validPaths;
    int skippedMissingFs = 0;
    int skippedEmpty = 0;
};

Q_DECLARE_METATYPE(ComputeRequest)
Q_DECLARE_METATYPE(ComputeResult)
Q_DECLARE_METATYPE(ScanResult)