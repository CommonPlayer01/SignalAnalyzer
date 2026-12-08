#pragma once
#include <QObject>
#include <QThread>
#include <atomic>
#include <cstdint>
#include <memory>
#include "SignalTypes.h"

class ComputeTask;
class ScanTask;

// 后台计算入口：任务跑在内部的工作线程里，过期的结果按代际号丢弃
class SignalWorker : public QObject
{
    Q_OBJECT

public:
    explicit SignalWorker(QObject *parent = nullptr);
    ~SignalWorker() override;

    void requestCompute(const ComputeRequest &request);

    void requestScan(const QStringList &paths);

signals:
    void computeFinished(const ComputeResult &result);
    void scanFinished(const ScanResult &result);

private slots:
    void onImplComputeFinished(quint64 generation, const ComputeResult &result);
    void onImplScanFinished(quint64 generation, const ScanResult &result);

private:

    std::shared_ptr<std::atomic<std::uint64_t>> m_computeGeneration;
    std::shared_ptr<std::atomic<std::uint64_t>> m_scanGeneration;

    QThread m_workerThread;
    ComputeTask *m_computeTask = nullptr;
    ScanTask    *m_scanTask    = nullptr;
};
