#pragma once
#include <QObject>
#include <QStringList>
#include <atomic>
#include <cstdint>
#include <memory>
#include "SignalTypes.h"

// 跑在 SignalWorker 的工作线程里，批量轻量校验文件（只看能否读取，不解析数值）
class ScanTask : public QObject
{
    Q_OBJECT

public:
    explicit ScanTask(std::shared_ptr<std::atomic<std::uint64_t>> generation);

signals:
    void scanFinished(quint64 generation, const ScanResult &result);

public slots:
    void onScanRequest(const QStringList &paths, quint64 generation);

private:
    bool isStale(quint64 generation) const;

    std::shared_ptr<std::atomic<std::uint64_t>> m_generation;
};
