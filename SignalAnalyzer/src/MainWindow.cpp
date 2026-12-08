#include "MainWindow.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileInfoList>
#include <QColor>
#include <QPen>
#include <Qt>
#include "qcustomplot.h"
#include "PlotController.h"
#include "SelfTestDialog.h"
#include "SignalWorker.h"

namespace {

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

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    initUI();

    m_worker = std::make_unique<SignalWorker>();
    m_plotController = std::make_unique<PlotController>(ui.plot);
    m_plotController->clear();

    setupCombos();
    updateSelfTestOverlayLock();

    makeConnection();
}

void MainWindow::makeConnection()
{
    //ui->mainwindow
    connect(ui.btnImportFolder, &QPushButton::clicked, this, &MainWindow::onImportFolder);
    connect(ui.comboFile, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onFileChanged);
    connect(ui.comboSignal, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onSignalChanged);
    connect(ui.comboWindow, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onWindowChanged);
    connect(ui.btnClearCurves, &QPushButton::clicked, this, &MainWindow::onClearCurves);
    connect(ui.btnSelfTest, &QPushButton::clicked, this, &MainWindow::onOpenSelfTest);
    connect(ui.btnExportImage, &QPushButton::clicked,this, &MainWindow::onExportImage);
    connect(ui.chkOverlay, &QCheckBox::toggled,this, &MainWindow::onOverlayToggled);
    //m_worker->mainwindow
    connect(m_worker.get(), &SignalWorker::computeFinished, this, &MainWindow::onComputeFinished);
    connect(m_worker.get(), &SignalWorker::scanFinished, this, &MainWindow::onScanFinished);
}

MainWindow::~MainWindow()
{
}

void MainWindow::initUI()
{
    ui.setupUi(this);
    ui.plot->setInteraction(QCP::iRangeDrag, true);
    ui.plot->setInteraction(QCP::iRangeZoom, true);

    // 整条 drawPolyline 画宽线非常慢，改成逐段绘制
    ui.plot->setPlottingHint(QCP::phFastPolylines, true);
    ui.plot->addGraph();
    ui.plot->graph(0)->setPen(QPen(QColor(30, 120, 200)));
    ui.plot->legend->setVisible(true);
    ui.plot->axisRect()->insetLayout()->setInsetAlignment(0, Qt::AlignTop | Qt::AlignRight);
    ui.plot->xAxis->setLabel(tr("时间 (s)"));
    ui.plot->yAxis->setLabel(tr("幅值"));
}

void MainWindow::setupCombos()
{
    for (const WindowDisplay& e : windowDisplayMap())
        ui.comboWindow->addItem(e.comboName, e.id);

    // 顺序必须和 SignalType 枚举一致
    ui.comboSignal->addItem(tr("时域信号"));
    ui.comboSignal->addItem(tr("幅值谱（线性谱）"));
    ui.comboSignal->addItem(tr("自功率谱"));
}

SignalType MainWindow::currentSignalType() const
{
    return static_cast<SignalType>(ui.comboSignal->currentIndex());
}

QString MainWindow::currentWindowName() const
{
    return ui.comboWindow->currentData().toString();
}

const QVector<WindowDisplay>& MainWindow::windowDisplayMap()
{
    static const QVector<WindowDisplay> map = {
        WindowDisplay{QStringLiteral("rect"),    tr("矩形窗（等效不加窗）"), tr("矩形窗")},
        WindowDisplay{QStringLiteral("hann"),    tr("汉宁窗"),              tr("汉宁窗")},
        // WindowDisplay{QStringLiteral("hamming"), tr("汉明窗"),              tr("汉明窗")},
    };
    return map;
}

QString MainWindow::windowShortName(const QString& id)
{
    for (const WindowDisplay& e : windowDisplayMap()) {
        if (e.id == id)
            return e.shortName;
    }
    return tr("矩形窗");
}

void MainWindow::updateSelfTestOverlayLock()
{
    const bool selfTestOpen = (m_selfTestDialog != nullptr) && m_selfTestDialog->isVisible();
    const bool overlayChecked = ui.chkOverlay->isChecked();
    const bool spectral = (currentSignalType() != SignalType::TimeDomain);

    ui.chkOverlay->setEnabled(spectral && !selfTestOpen);
    ui.btnSelfTest->setEnabled(currentSignalType() == SignalType::AmplitudeSpectrum
                               && !overlayChecked && !selfTestOpen);
}

void MainWindow::onImportFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("选择数据源文件夹"), m_dataFolder.isEmpty() ? QDir::homePath() : m_dataFolder);
    if (dir.isEmpty())
        return;
    const bool switchedFolder = (dir != m_dataFolder);

    if (switchedFolder) {
        // clear() 会触发 currentIndexChanged(-1)，先屏蔽信号
        ui.comboFile->blockSignals(true);
        ui.comboFile->clear();
        ui.comboFile->blockSignals(false);
        m_importedPaths.clear();
        m_keyByPath.clear();
        m_currentPath.clear();
        m_plotController->clear();
        m_selfTestOverlayLabels.clear();
    }

    m_dataFolder = dir;

    // 重复导入同一文件夹时按路径判重：内容没变的跳过，变了的只刷新签名
    const QFileInfoList entries = QDir(dir).entryInfoList(QStringList() << QStringLiteral("*.txt"),
                                                          QDir::Files, QDir::Name);
    QStringList candidates;
    int duplicates = 0;
    int updated = 0;
    bool currentFileChanged = false;

    for (const QFileInfo &fi : entries) {
        const QString path = fi.absoluteFilePath();
        const QString key = fileKey(fi);
        const auto it = m_keyByPath.find(path);
        if (it != m_keyByPath.end()) {
            if (it.value() == key) {
                ++duplicates;
                continue;
            }
            it.value() = key;
            ++updated;
            if (path == m_currentPath)
                currentFileChanged = true;
            continue;
        }
        candidates << path;
    }

    m_pendingDuplicates = duplicates;
    m_pendingUpdated = updated;
    m_pendingCurrentUpdate = currentFileChanged;

    if (candidates.isEmpty()) {
        if (updated > 0)
            statusBar()->showMessage(tr("未发现新文件，%1 个文件内容已更新").arg(updated));
        else if (duplicates > 0)
            statusBar()->showMessage(tr("未发现新文件，已跳过 %1 个重复文件").arg(duplicates));
        else
            statusBar()->showMessage(tr("文件夹中未找到 txt 数据文件"));

        if (currentFileChanged)
            requestCompute();
        return;
    }

    statusBar()->showMessage(tr("正在导入 %1 个文件…").arg(candidates.size()));
    m_worker->requestScan(candidates);
}

void MainWindow::onScanFinished(const ScanResult &result)
{
    const bool hadSelection = !m_currentPath.isEmpty();
    int added = 0;

    // 往空下拉框 addItem 会自动选中第一项并触发 currentIndexChanged，先屏蔽信号
    ui.comboFile->blockSignals(true);
    for (const QString &path : result.validPaths) {
        const QFileInfo fi(path);

        m_importedPaths << path;
        m_keyByPath.insert(path, fileKey(fi));
        ui.comboFile->addItem(fi.fileName());
        ++added;
    }
    ui.comboFile->blockSignals(false);

    QString summary = tr("导入完成：新增 %1 个有效文件").arg(added);
    if (m_pendingUpdated > 0)
        summary += tr("，%1 个文件内容已更新").arg(m_pendingUpdated);
    if (m_pendingDuplicates > 0)
        summary += tr("，跳过 %1 个重复文件").arg(m_pendingDuplicates);
    if (result.skippedMissingFs > 0)
        summary += tr("，跳过 %1 个缺失采样率文件").arg(result.skippedMissingFs);
    if (result.skippedEmpty > 0)
        summary += tr("，跳过 %1 个无效文件").arg(result.skippedEmpty);
    statusBar()->showMessage(summary);

    // 导入后不自动选中文件
    if (!hadSelection && added > 0) {
        ui.comboFile->setCurrentIndex(-1);
    }

    if (m_pendingCurrentUpdate && !m_currentPath.isEmpty())
        requestCompute();
    m_pendingCurrentUpdate = false;
}

void MainWindow::onFileChanged(int index)
{
    if (index < 0 || index >= m_importedPaths.size()) {
        m_currentPath.clear();
        m_plotController->clear();
        m_selfTestOverlayLabels.clear();
        return;
    }

    m_currentPath = m_importedPaths[index];
    requestCompute();
}

void MainWindow::onSignalChanged(int index)
{
    Q_UNUSED(index);

    m_plotController->clear();
    m_hasLastResult = false;
    m_selfTestOverlayLabels.clear();

    const bool spectral = (currentSignalType() != SignalType::TimeDomain);
    if (!spectral && ui.chkOverlay->isChecked())
        ui.chkOverlay->setChecked(false);
    updateSelfTestOverlayLock();

    if (!m_currentPath.isEmpty())
        requestCompute();
}

void MainWindow::onWindowChanged(int index)
{
    Q_UNUSED(index);
    if (!m_currentPath.isEmpty())
        requestCompute();
}

void MainWindow::requestCompute()
{
    if (m_currentPath.isEmpty())
        return;

    ComputeRequest request;
    request.filePath = m_currentPath;
    request.signalType = currentSignalType();
    request.windowName = currentWindowName();

    const QString winText = windowShortName(request.windowName);
    request.label = tr("%1 · %2 · %3")
                        .arg(QFileInfo(m_currentPath).fileName(),
                             winText,
                             ui.comboSignal->currentText());
    m_worker->requestCompute(request);
}

void MainWindow::onComputeFinished(const ComputeResult &result)
{
    // 自验（内置正弦）的结果
    if (result.builtin) {
        if (m_selfTestDialog) {
            if (result.ok)
                m_selfTestDialog->applyDetection(result.peakFreq, result.peakMag);
            else
                m_selfTestDialog->reportFailure(result.error);
        }
        if (result.ok && m_pendingSelfTestOverlay) {
            if (!m_plotController->hasResult(result.label)) {
                m_plotController->appendResult(result);
                m_selfTestOverlayLabels << result.label;
            }
        }
        statusBar()->showMessage(
            result.ok ? tr("自验：检测谱峰 %1 Hz / %2")
                            .arg(result.peakFreq, 0, 'f', 3)
                            .arg(result.peakMag, 0, 'f', 4)
                      : tr("自验失败：%1").arg(result.error));
        return;
    }

    if (!result.ok) {
        // 叠加模式下失败不清除已有曲线
        if (!ui.chkOverlay->isChecked())
            m_plotController->clear();
        statusBar()->showMessage(tr("解析失败：%1").arg(result.error));
        return;
    }

    m_lastResult = result;
    m_hasLastResult = true;

    const bool canOverlay = (result.signalType != SignalType::TimeDomain)
                            && ui.chkOverlay->isChecked();
    if (canOverlay) {
        if (!m_plotController->hasResult(result.label))
            m_plotController->appendResult(result);
    } else
        m_plotController->setResult(result);

    QString message = tr("fs=%1 Hz · N=%2")
                          .arg(result.fs, 0, 'f', 0)
                          .arg(static_cast<qulonglong>(result.pointCount));
    if (result.fftSize > 0)
        message += tr(" / FFT=%1").arg(static_cast<qulonglong>(result.fftSize));
    message += tr(" · RMS=%1").arg(result.rms, 0, 'f', 4);
    if (result.signalType != SignalType::TimeDomain) {
        message += tr(" · 谱峰 %1 Hz / %2")
                       .arg(result.peakFreq, 0, 'f', 1)
                       .arg(result.peakMag, 0, 'f', 4);
        message += tr(" · 窗函数 %1").arg(currentWindowName());
    }
    if (result.skippedLines > 0)
        message += tr(" · 插值坏行 %1").arg(result.skippedLines);

    statusBar()->showMessage(message);
}

void MainWindow::onClearCurves()
{
    m_plotController->clear();
    m_hasLastResult = false;
    m_selfTestOverlayLabels.clear();
    statusBar()->showMessage(tr("已清空曲线"));
}

void MainWindow::onOverlayToggled(bool checked)
{
    updateSelfTestOverlayLock();

    if (checked)
        return;

    // 取消叠加：只保留最近一条结果
    if (m_hasLastResult)
        m_plotController->setResult(m_lastResult);
    else
        m_plotController->clear();
    m_selfTestOverlayLabels.clear();
}

void MainWindow::onOpenSelfTest()
{
    if (!m_selfTestDialog) {
        m_selfTestDialog = new SelfTestDialog(this);
        connect(m_selfTestDialog, &SelfTestDialog::selfTestRequested,
                this, &MainWindow::onSelfTestRequested);
        connect(m_selfTestDialog, &SelfTestDialog::overlayCancelled,
                this, &MainWindow::onSelfTestOverlayCancelled);
        connect(m_selfTestDialog, &QDialog::finished,
                this, [this](int) { updateSelfTestOverlayLock(); });
    }

    m_selfTestDialog->show();
    m_selfTestDialog->raise();
    m_selfTestDialog->activateWindow();

    if (ui.chkOverlay->isChecked())
        ui.chkOverlay->setChecked(false);
    updateSelfTestOverlayLock();
}

void MainWindow::onSelfTestRequested(double freq, double amp, double fs, int n, bool overlayToPlot)
{
    m_pendingSelfTestOverlay = overlayToPlot;

    ComputeRequest request;
    request.useBuiltin = true;
    request.builtinFreq = freq;
    request.builtinAmp = amp;
    request.builtinFs = fs;
    request.builtinN = static_cast<std::size_t>(n);
    request.signalType = SignalType::AmplitudeSpectrum;
    request.windowName = currentWindowName();
    request.label = tr("自验 f=%1Hz A=%2")
                        .arg(freq, 0, 'f', 3)
                        .arg(amp, 0, 'f', 3);
    m_worker->requestCompute(request);
}

void MainWindow::onExportImage()
{
    QString defaultPath;
    if (!m_currentPath.isEmpty()) {
        const QFileInfo fi(m_currentPath);
        const QString winText = windowShortName(currentWindowName());
        const QString baseName = QStringLiteral("%1_%2_%3")
                                     .arg(fi.completeBaseName(),
                                          ui.comboSignal->currentText(),
                                          winText);
        defaultPath = fi.absoluteDir().absoluteFilePath(baseName + QStringLiteral(".png"));
    }

    const QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("导出图片"),
        defaultPath,
        tr("PNG 图片 (*.png);;JPEG 图片 (*.jpg *.jpeg);;BMP 图片 (*.bmp)"));
    if (filePath.isEmpty())
        return;

    if (m_plotController->exportImage(filePath)) {
        statusBar()->showMessage(tr("图片已导出：%1").arg(filePath));
    } else {
        statusBar()->showMessage(tr("导出图片失败：%1").arg(filePath));
    }
}

void MainWindow::onSelfTestOverlayCancelled()
{
    if (m_selfTestOverlayLabels.isEmpty())
        return;

    bool removedAny = false;
    for (const QString &label : m_selfTestOverlayLabels)
        removedAny = m_plotController->removeResult(label) || removedAny;
    m_selfTestOverlayLabels.clear();

    if (removedAny)
        statusBar()->showMessage(tr("已从主图移除自验曲线"));
}