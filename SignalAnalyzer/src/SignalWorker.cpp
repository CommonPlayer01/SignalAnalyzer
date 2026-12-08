#include "SignalWorker.h"
#include <QMetaObject>
#include <QMetaType>
#include <QThread>
#include "ComputeTask.h"
#include "ScanTask.h"

SignalWorker::SignalWorker(QObject *parent)
    : QObject(parent)
    , m_computeGeneration(std::make_shared<std::atomic<std::uint64_t>>(0))
    , m_scanGeneration(std::make_shared<std::atomic<std::uint64_t>>(0))
{
    // 跨线程排队调用要先注册参数类型
    qRegisterMetaType<ComputeRequest>("ComputeRequest");
    qRegisterMetaType<ComputeResult>("ComputeResult");
    qRegisterMetaType<ScanResult>("ScanResult");

    m_computeTask = new ComputeTask(m_computeGeneration);
    m_scanTask    = new ScanTask(m_scanGeneration);
    m_computeTask->moveToThread(&m_workerThread);
    m_scanTask->moveToThread(&m_workerThread);

    connect(&m_workerThread, &QThread::finished, m_computeTask, &QObject::deleteLater);
    connect(&m_workerThread, &QThread::finished, m_scanTask,    &QObject::deleteLater);
    connect(m_computeTask, &ComputeTask::computeFinished, this, &SignalWorker::onImplComputeFinished);
    connect(m_scanTask, &ScanTask::scanFinished, this, &SignalWorker::onImplScanFinished);

    m_workerThread.start();
}

SignalWorker::~SignalWorker()
{
    m_workerThread.quit();
    m_workerThread.wait();
}

void SignalWorker::requestCompute(const ComputeRequest &request)
{
    const quint64 generation = ++(*m_computeGeneration);
    QMetaObject::invokeMethod(m_computeTask, "onComputeRequest", Qt::QueuedConnection,
                              Q_ARG(ComputeRequest, request),
                              Q_ARG(quint64, generation));
}

void SignalWorker::requestScan(const QStringList &paths)
{
    const quint64 generation = ++(*m_scanGeneration);
    QMetaObject::invokeMethod(m_scanTask, "onScanRequest", Qt::QueuedConnection,
                              Q_ARG(QStringList, paths),
                              Q_ARG(quint64, generation));
}

void SignalWorker::onImplComputeFinished(quint64 generation, const ComputeResult &result)
{
    if (generation == m_computeGeneration->load(std::memory_order_relaxed))
        emit computeFinished(result);
}

void SignalWorker::onImplScanFinished(quint64 generation, const ScanResult &result)
{
    if (generation == m_scanGeneration->load(std::memory_order_relaxed))
        emit scanFinished(result);
}