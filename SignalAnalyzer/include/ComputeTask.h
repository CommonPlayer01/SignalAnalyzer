#pragma once
#include <QObject>
#include <atomic>
#include <cstdint>
#include <memory>
#include "SignalTypes.h"

// 跑在 SignalWorker 的工作线程里，generation 用来判断请求是否已过期
class ComputeTask : public QObject
{
    Q_OBJECT

public:
    explicit ComputeTask(std::shared_ptr<std::atomic<std::uint64_t>> generation);

signals:
    void computeFinished(quint64 generation, const ComputeResult &result);

public slots:
    void onComputeRequest(const ComputeRequest &request, quint64 generation);

private:
    bool isStale(quint64 generation) const;

    std::shared_ptr<std::atomic<std::uint64_t>> m_generation;
};
