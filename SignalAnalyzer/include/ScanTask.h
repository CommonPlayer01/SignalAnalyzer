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
    // 在扫描线程里发出；接收方在主线程，所以实际走的是排队连接
    void scanFinished(quint64 generation, const ScanResult &result);

public slots:
    // 列出文件夹里的 txt 文件并逐个轻量校验，结果通过 scanFinished 发回
    void onScanRequest(const QString &folder, quint64 generation);

private:
    // 请求的代际号和最新代际号不一致，说明它已经过期
    bool isStale(quint64 generation) const;

    // 和主线程共享的最新代际号：主线程递增，这里只读
    std::shared_ptr<std::atomic<std::uint64_t>> m_generation;
};
