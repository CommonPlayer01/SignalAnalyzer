#pragma once
#include <QObject>
#include <QString>
#include <atomic>
#include <cstdint>
#include <memory>
#include "SignalTypes.h"

// 跑在 MainWindow 的扫描线程里：列出文件夹里的 txt 文件，轻量校验（只看能否读取，不解析数值）
class ScanTask : public QObject
{
    Q_OBJECT

public:
    explicit ScanTask(std::shared_ptr<std::atomic<std::uint64_t>> generation);

signals:
    void scanFinished(quint64 generation, const ScanResult &result);

public slots:
    void onScanRequest(const QString &folder, quint64 generation);

private:
    bool isStale(quint64 generation) const;

    std::shared_ptr<std::atomic<std::uint64_t>> m_generation;
};
