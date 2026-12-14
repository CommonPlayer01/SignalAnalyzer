#pragma once
#include <QObject>
#include <atomic>
#include <cstdint>
#include <memory>
#include "SignalTypes.h"

// 跑在 MainWindow 的计算线程里，generation 用来判断请求是否已过期
class ComputeTask : public QObject
{
    Q_OBJECT

public:
    explicit ComputeTask(std::shared_ptr<std::atomic<std::uint64_t>> generation);

signals:
    // 在计算线程里发出；接收方在主线程，所以实际走的是排队连接
    void computeFinished(quint64 generation, const ComputeResult &result);

public slots:
    // 一次完整计算：取数据（读文件或生成内置正弦）-> 算时域或频谱 -> 降采样出绘图数据
    void onComputeRequest(const ComputeRequest &request, quint64 generation);

private:
    // 请求的代际号和最新代际号不一致，说明它已经过期
    bool isStale(quint64 generation) const;

    // 和主线程共享的最新代际号：主线程递增，这里只读
    std::shared_ptr<std::atomic<std::uint64_t>> m_generation;
};
