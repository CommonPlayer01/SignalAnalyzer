#pragma once
#include <QMetaType>
#include <QList>
#include <QString>
#include <QVector>
#include <cstddef>
#include <memory>
#include <vector>

// 主程序内部的数据类型：主线程和工作线程之间传递的请求、结果，以及信号类型

// 信号类型。枚举值就是 comboSignal 的下拉框下标，顺序不能改
enum class SignalType {
    TimeDomain = 0,
    AmplitudeSpectrum = 1,
    PowerSpectrum = 2
};

// 一次计算的输入，由主线程发给计算线程
struct ComputeRequest {
    QString filePath;
    SignalType signalType = SignalType::TimeDomain;
    QString windowName; // "rect" / "hann"

    // 自验用：为 true 时不读文件，改用下面四个参数生成正弦 A*sin(2*pi*f*n/fs)
    bool useBuiltin = false;
    double builtinFreq = 0.0;
    double builtinAmp = 0.0;
    double builtinFs = 0.0;
    std::size_t builtinN = 0;

    QString label; // 图例名
};

// 一次计算的结果，在计算线程里填好后发回主线程
struct ComputeResult {
    quint64 generation = 0; // 所属请求的代际号，主线程据此丢弃过期结果
    bool ok = false;
    QString error; // ok 为 false 时给用户看的原因
    int skippedLines = 0; // 读文件时被插值填补的坏行数

    std::shared_ptr<const std::vector<double>> x; // 全量数据，时域为秒，频谱为 Hz
    std::shared_ptr<const std::vector<double>> y;

    QVector<double> displayX; // 工作线程降采样后的绘图数据
    QVector<double> displayY;

    double fs = 0.0;
    std::size_t pointCount = 0;
    std::size_t fftSize = 0; // 补零后的 FFT 点数，时域结果里为 0
    double rms = 0.0; // 原始样本的有效值，不受加窗影响
    double peakFreq = 0.0; // 跳过直流分量后的谱峰，时域结果里为 0
    double peakMag = 0.0;
    SignalType signalType = SignalType::TimeDomain;

    bool builtin = false; // 自验（内置正弦）结果
    QString label;
};

enum class ScanError {
    None = 0,
    MissingFs, // 首行没有 fs
    Invalid    // 没有数据行，或者打不开
};

struct ScannedFile {
    QString path;      // 绝对路径
    QString signature; // 文件签名：文件名|大小|修改时间
    ScanError error = ScanError::None;
};

// 一次文件夹扫描的结果，在扫描线程里填好后发回主线程
struct ScanResult {
    quint64 generation = 0; // 所属请求的代际号
    QList<ScannedFile> files; // 文件夹里的全部 txt 文件，按文件名排序
};

// 注册到元对象系统，这些类型才能作为参数跨线程排队传递
Q_DECLARE_METATYPE(ComputeRequest)
Q_DECLARE_METATYPE(ComputeResult)
Q_DECLARE_METATYPE(ScanResult)