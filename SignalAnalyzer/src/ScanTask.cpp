#include "ScanTask.h"
#include <QByteArray>
#include <QString>
#include <string>
#include "SignalCoreLib/SignalReader.h"

namespace {

enum class ReadErrorKind { MissingFs, Empty, Other };

// 靠错误文本区分原因，免得为此改 SignalCore 的接口
ReadErrorKind classify(const std::string &error)
{
    if (error.find("fs") != std::string::npos)
        return ReadErrorKind::MissingFs;
    if (error.find("no valid data rows") != std::string::npos
        || error.find("empty file") != std::string::npos)
        return ReadErrorKind::Empty;
    return ReadErrorKind::Other;
}

} // namespace

ScanTask::ScanTask(std::shared_ptr<std::atomic<std::uint64_t>> generation)
    : m_generation(std::move(generation))
{}

bool ScanTask::isStale(quint64 generation) const
{
    return m_generation->load(std::memory_order_relaxed) != generation;
}

void ScanTask::onScanRequest(const QStringList &paths, quint64 generation)
{
    ScanResult result;
    result.generation = generation;

    for (const QString &path : paths) {
        if (isStale(generation))
            return;

        const QByteArray localPath = path.toLocal8Bit();
        const SignalCoreLib::ProbeResult probe =
            SignalCoreLib::SignalReader::probeFile(localPath.constData());

        if (probe.ok) {
            result.validPaths << path;
            continue;
        }

        switch (classify(probe.error)) {
        case ReadErrorKind::MissingFs: ++result.skippedMissingFs; break;
        case ReadErrorKind::Empty:     ++result.skippedEmpty;     break;
        case ReadErrorKind::Other:     ++result.skippedEmpty;     break;
        }
    }

    emit scanFinished(generation, result);
}
