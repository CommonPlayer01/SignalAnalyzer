#include "ScanTask.h"
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QString>
#include <QStringList>
#include <string>
#include "SignalCoreLib/SignalReader.h"

namespace {

// 读文件失败的三类原因，用来决定填哪个 ScanError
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

// 文件签名：文件名|大小|修改时间
QString fileKey(const QFileInfo &fi)
{
    return fi.fileName()
           + QLatin1Char('|')
           + QString::number(fi.size())
           + QLatin1Char('|')
           + QString::number(fi.lastModified().toMSecsSinceEpoch());
}

} // namespace

ScanTask::ScanTask(std::shared_ptr<std::atomic<std::uint64_t>> generation)
    : m_generation(std::move(generation))
{}

bool ScanTask::isStale(quint64 generation) const
{
    return m_generation->load(std::memory_order_relaxed) != generation;
}

// 在扫描线程里执行。只列出文件夹下一层的 *.txt（不进子目录），按文件名排序，
// 逐个做轻量校验；每处理一个文件之前都检查一次请求是否过期
void ScanTask::onScanRequest(const QString &folder, quint64 generation)
{
    ScanResult result;
    result.generation = generation;

    const QFileInfoList entries = QDir(folder).entryInfoList(QStringList() << QStringLiteral("*.txt"),
                                                            QDir::Files, QDir::Name);
    for (const QFileInfo &fi : entries) {
        if (isStale(generation))
            return;

        ScannedFile file;
        file.path = fi.absoluteFilePath();
        file.signature = fileKey(fi);

        const QByteArray localPath = file.path.toLocal8Bit();
        const SignalCoreLib::ProbeResult probe =
            SignalCoreLib::SignalReader::probeFile(localPath.constData());
        if (!probe.ok) {
            file.error = (classify(probe.error) == ReadErrorKind::MissingFs)
                             ? ScanError::MissingFs
                             : ScanError::Invalid;
        }

        result.files << file;
    }

    emit scanFinished(generation, result);
}
