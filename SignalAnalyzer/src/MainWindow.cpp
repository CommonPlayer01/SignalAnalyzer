#include "MainWindow.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QColor>
#include <QPen>
#include <Qt>
#include "qcustomplot.h"
#include "PlotController.h"
#include "SelfTestDialog.h"
#include "ComputeTask.h"
#include "ScanTask.h"
#include <QMetaType>

// 顺序有讲究：先有界面才能建 PlotController；makeConnection 放在最后，
// 这样往下拉框里填项时不会触发槽函数，连接时任务对象也已经创建好
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    initUI();

    m_plotController = std::make_unique<PlotController>(ui.plot);
    m_plotController->clear();

    setupCombos();
    updateSelfTestOverlayLock();

    setupTasks();
    makeConnection();
}

// 连接界面控件和任务对象的信号
void MainWindow::makeConnection()
{
    // 界面控件 -> 主窗口
    connect(ui.btnImportFolder, &QPushButton::clicked, this, &MainWindow::onImportFolder);
    connect(ui.comboFile, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onFileChanged);
    connect(ui.comboSignal, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onSignalChanged);
    connect(ui.comboWindow, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::onWindowChanged);
    connect(ui.btnClearCurves, &QPushButton::clicked, this, &MainWindow::onClearCurves);
    connect(ui.btnSelfTest, &QPushButton::clicked, this, &MainWindow::onOpenSelfTest);
    connect(ui.btnExportImage, &QPushButton::clicked,this, &MainWindow::onExportImage);
    connect(ui.chkOverlay, &QCheckBox::toggled,this, &MainWindow::onOverlayToggled);
    // 任务对象 -> 主窗口。信号在工作线程里发出，接收对象 this 在主线程，
    // Qt 会自动改用排队连接，槽函数在主线程执行
    connect(m_computeTask, &ComputeTask::computeFinished, this, &MainWindow::onComputeFinished);
    connect(m_scanTask, &ScanTask::scanFinished, this, &MainWindow::onScanFinished);
}

// 先让两个线程退出并等它们结束，再析构其他成员
MainWindow::~MainWindow()
{
    m_computeThread.quit();
    m_computeThread.wait();
    m_scanThread.quit();
    m_scanThread.wait();
}

void MainWindow::setupTasks()
{
    // 跨线程排队调用要先注册参数类型
    qRegisterMetaType<ComputeRequest>("ComputeRequest");
    qRegisterMetaType<ComputeResult>("ComputeResult");
    qRegisterMetaType<ScanResult>("ScanResult");

    // 代际号用 shared_ptr<atomic> 共享：主线程负责递增，任务对象在工作线程里只读
    m_computeGeneration = std::make_shared<std::atomic<std::uint64_t>>(0);
    m_scanGeneration = std::make_shared<std::atomic<std::uint64_t>>(0);
    m_computeTask = new ComputeTask(m_computeGeneration);
    m_scanTask = new ScanTask(m_scanGeneration);
    m_computeTask->moveToThread(&m_computeThread);
    m_scanTask->moveToThread(&m_scanThread);
    // 任务对象是 new 出来的，没有 parent，等线程结束时再释放
    connect(&m_computeThread, &QThread::finished, m_computeTask, &QObject::deleteLater);
    connect(&m_scanThread, &QThread::finished, m_scanTask, &QObject::deleteLater);

    m_computeThread.start();
    m_scanThread.start();
}

void MainWindow::initUI()
{
    ui.setupUi(this);
    // 支持鼠标拖动平移和滚轮缩放
    ui.plot->setInteraction(QCP::iRangeDrag, true);
    ui.plot->setInteraction(QCP::iRangeZoom, true);

    // 整条 drawPolyline 画宽线非常慢，改成逐段绘制
    ui.plot->setPlottingHint(QCP::phFastPolylines, true);
    ui.plot->addGraph();
    ui.plot->graph(0)->setPen(QPen(QColor(30, 120, 200)));
    // 图例放在右上角
    ui.plot->legend->setVisible(true);
    ui.plot->axisRect()->insetLayout()->setInsetAlignment(0, Qt::AlignTop | Qt::AlignRight);
    ui.plot->xAxis->setLabel(tr("时间 (s)"));
    ui.plot->yAxis->setLabel(tr("幅值"));
}

void MainWindow::setupCombos()
{
    // 窗函数下拉框：显示名作文本，id 作 userData，取值用 currentData()
    for (const WindowDisplay& e : windowDisplayMap())
        ui.comboWindow->addItem(e.comboName, e.id);

    // 信号类型下拉框，顺序必须和 SignalType 枚举一致
    // （comboFile 不在这里填，它的内容在扫描完成后才加进去，见 onScanFinished）
    ui.comboSignal->addItem(tr("时域信号"));
    ui.comboSignal->addItem(tr("幅值谱（线性谱）"));
    ui.comboSignal->addItem(tr("自功率谱"));
}

SignalType MainWindow::currentSignalType() const
{
    // 下拉框的下标就是枚举值
    return static_cast<SignalType>(ui.comboSignal->currentIndex());
}

QString MainWindow::currentWindowName() const
{
    return ui.comboWindow->currentData().toString();
}

// 当前选择（文件 / 窗函数 / 信号类型）对应的曲线图例名
QString MainWindow::currentLabel() const
{
    return tr("%1 · %2 · %3").arg(QFileInfo(m_currentPath).completeBaseName(),
                                  windowShortName(currentWindowName()),
                                  ui.comboSignal->currentText());
}

// 可选的窗函数。id 要和 WindowFactory 里注册的名称一致；
// 库里目前只实现了矩形窗和汉宁窗，汉明窗因此先注释掉
const QVector<WindowDisplay>& MainWindow::windowDisplayMap()
{
    static const QVector<WindowDisplay> map = {
        WindowDisplay{QStringLiteral("rect"),    tr("矩形窗（等效不加窗）"), tr("矩形窗")},
        WindowDisplay{QStringLiteral("hann"),    tr("汉宁窗"),              tr("汉宁窗")},
        // WindowDisplay{QStringLiteral("hamming"), tr("汉明窗"),              tr("汉明窗")},
    };
    return map;
}

// 找不到对应项时按矩形窗处理，和 SignalCoreLib 把空名称当矩形窗的行为一致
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
    //自验窗口打开
    const bool selfTestOpen = (m_selfTestDialog != nullptr) && m_selfTestDialog->isVisible();
    //叠加勾选
    const bool overlayChecked = ui.chkOverlay->isChecked();
    //选择频谱类信号
    const bool spectral = (currentSignalType() != SignalType::TimeDomain);

    //只有选择频谱类和自验窗口没打开，叠加对比窗口才可用
    ui.chkOverlay->setEnabled(spectral && !selfTestOpen);
    //幅值谱且叠加未勾选且自验窗口未打开
    ui.btnSelfTest->setEnabled(currentSignalType() == SignalType::AmplitudeSpectrum
                               && !overlayChecked && !selfTestOpen);
}

// 选好文件夹后发起扫描，扫描在扫描线程里进行，结果由 onScanFinished 处理
void MainWindow::onImportFolder()
{
    // 可执行文件在 <构建目录>/bin/<配置>/ 下，往上三级正好是源码目录里的 samples
    QString defaultDir = QDir(QCoreApplication::applicationDirPath()).filePath("../../../samples");
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择数据源文件夹"), m_dataFolder.isEmpty() ? defaultDir : m_dataFolder);
    if (dir.isEmpty())
        return;
    // 重复导入同一个文件夹只做增量刷新；换了文件夹才清空已有内容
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

    statusBar()->showMessage(tr("正在扫描文件夹…"));
    requestScan(dir);
}

// 把扫描结果并入下拉框：没见过的文件加进去，导入过的按签名判断内容有没有变，
// 最后在状态栏给出统计
void MainWindow::onScanFinished(quint64 generation, const ScanResult &result)
{
    // 只处理最新一次导入的结果
    if (generation != m_scanGeneration->load(std::memory_order_relaxed))
        return;

    // 记下扫描前有没有选中文件
    const bool hadSelection = !m_currentPath.isEmpty();
    int added = 0;
    int duplicates = 0;
    int updated = 0;
    int skippedMissingFs = 0;
    int skippedEmpty = 0;
    bool currentFileChanged = false;

    // 往空下拉框 addItem 会自动选中第一项并触发 currentIndexChanged，先屏蔽信号
    ui.comboFile->blockSignals(true);
    for (const ScannedFile &file : result.files) {
        const auto it = m_keyByPath.find(file.path);
        if (it != m_keyByPath.end()) {
            // 重复导入同一文件夹时按路径判重：内容没变的跳过，变了的只刷新签名
            if (it.value() == file.signature) {
                ++duplicates;
                continue;
            }
            it.value() = file.signature;
            ++updated;
            if (file.path == m_currentPath)
                currentFileChanged = true;
            continue;
        }

        if (file.error == ScanError::MissingFs) {
            ++skippedMissingFs;
            continue;
        }
        if (file.error != ScanError::None) {
            ++skippedEmpty;
            continue;
        }

        m_importedPaths << file.path;
        m_keyByPath.insert(file.path, file.signature);
        ui.comboFile->addItem(QFileInfo(file.path).fileName());
        ++added;
    }
    ui.comboFile->blockSignals(false);

    if (added + skippedMissingFs + skippedEmpty == 0) {
        if (updated > 0)
            statusBar()->showMessage(tr("未发现新文件，%1 个文件内容已更新").arg(updated));
        else if (duplicates > 0)
            statusBar()->showMessage(tr("未发现新文件，已跳过 %1 个重复文件").arg(duplicates));
        else
            statusBar()->showMessage(tr("文件夹中未找到 txt 数据文件"));
    } else {
        QString summary = tr("导入完成：新增 %1 个有效文件").arg(added);
        if (updated > 0)
            summary += tr("，%1 个文件内容已更新").arg(updated);
        if (duplicates > 0)
            summary += tr("，跳过 %1 个重复文件").arg(duplicates);
        if (skippedMissingFs > 0)
            summary += tr("，跳过 %1 个缺失采样率文件").arg(skippedMissingFs);
        if (skippedEmpty > 0)
            summary += tr("，跳过 %1 个无效文件").arg(skippedEmpty);
        statusBar()->showMessage(summary);
    }

    // 导入后不自动选中文件
    if (!hadSelection && added > 0)
        ui.comboFile->setCurrentIndex(-1);

    if (currentFileChanged)
        requestCompute();
}

// 选中文件变了就重算；取消选中时清空主图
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

// 切换信号类型：已有曲线全部作废，时域下不支持叠加，勾选会被取消
void MainWindow::onSignalChanged(int index)
{
    Q_UNUSED(index);

    m_plotController->clear();
    m_selfTestOverlayLabels.clear();

    const bool spectral = (currentSignalType() != SignalType::TimeDomain);
    if (!spectral && ui.chkOverlay->isChecked())
        ui.chkOverlay->setChecked(false);
    updateSelfTestOverlayLock();

    if (!m_currentPath.isEmpty())
        requestCompute();
}

// 窗函数变了就按当前选择重算
void MainWindow::onWindowChanged(int index)
{
    Q_UNUSED(index);
    if (!m_currentPath.isEmpty())
        requestCompute();
}

// 按界面当前的选择（文件 / 信号类型 / 窗函数）组装请求并发起计算
void MainWindow::requestCompute()
{
    if (m_currentPath.isEmpty())
        return;

    ComputeRequest request;
    request.filePath = m_currentPath;
    request.signalType = currentSignalType();
    request.windowName = currentWindowName();
    request.label = currentLabel();
    requestCompute(request);
}

// 代际号先加 1：之前发出的请求即使算完，结果回到主线程也会被丢弃。
// lambda 以 m_computeTask 为上下文对象排队执行，所以运行在计算线程里
void MainWindow::requestCompute(const ComputeRequest &request)
{
    const quint64 generation = ++(*m_computeGeneration);
    QMetaObject::invokeMethod(m_computeTask, [task = m_computeTask, request, generation] {
        task->onComputeRequest(request, generation);
    }, Qt::QueuedConnection);
}

// 同 requestCompute，只是投递到扫描线程
void MainWindow::requestScan(const QString &folder)
{
    const quint64 generation = ++(*m_scanGeneration);
    QMetaObject::invokeMethod(m_scanTask, [task = m_scanTask, folder, generation] {
        task->onScanRequest(folder, generation);
    }, Qt::QueuedConnection);
}

// 计算结果回到主线程：自验结果交给自验对话框，文件结果画到主图并在状态栏显示指标
void MainWindow::onComputeFinished(quint64 generation, const ComputeResult &result)
{
    // 只处理最新一次请求的结果
    if (generation != m_computeGeneration->load(std::memory_order_relaxed))
        return;

    // 自验（内置正弦）的结果
    if (result.builtin) {
        if (m_selfTestDialog) {
            if (result.ok)
                m_selfTestDialog->applyDetection(result.peakFreq, result.peakMag);
            else
                m_selfTestDialog->reportFailure(result.error);
        }
        // 自验曲线默认叠加到主图
        if (result.ok && !m_plotController->hasResult(result.label)) {
            m_plotController->appendResult(result);
            m_selfTestOverlayLabels << result.label;
        }
        statusBar()->showMessage(
            result.ok ? tr("自验：检测谱峰 %1 Hz / %2")
                            .arg(result.peakFreq, 0, 'f', 3)
                            .arg(result.peakMag, 0, 'f', 4)
                      : tr("自验失败：%1").arg(result.error));
        return;
    }

    // 没有选中文件时，文件结果只可能来自切换文件夹之前发出的请求
    if (m_currentPath.isEmpty())
        return;

    if (!result.ok) {
        // 叠加模式下失败不清除已有曲线
        if (!ui.chkOverlay->isChecked())
            m_plotController->clear();
        statusBar()->showMessage(tr("解析失败：%1").arg(result.error));
        return;
    }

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

// 清空主图上的全部曲线，包括自验叠加上去的
void MainWindow::onClearCurves()
{
    m_plotController->clear();
    m_selfTestOverlayLabels.clear();
    statusBar()->showMessage(tr("已清空曲线"));
    // 自验对话框是懒创建的，还没打开过时不存在
    if (m_selfTestDialog)
        m_selfTestDialog->clearTable();
}

// 勾选之后的新结果会直接叠加到已有曲线上，所以勾选时不用做别的
void MainWindow::onOverlayToggled(bool checked)
{
    updateSelfTestOverlayLock();

    if (checked)
        return;

    // 取消叠加：只保留当前选择对应的那条曲线
    if (m_currentPath.isEmpty())
        m_plotController->clear();
    else
        m_plotController->keepResult(currentLabel());
    m_selfTestOverlayLabels.clear();
}


// 自验走和文件一样的计算流程，只是数据换成内置正弦，并且固定按幅值谱算
void MainWindow::onSelfTestRequested(double freq, double amp, double fs, int n)
{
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
    requestCompute(request);
}

// 自验对话框懒创建：第一次点“自验”才 new，关掉后不销毁，下次直接显示
void MainWindow::onOpenSelfTest()
{
    if (!m_selfTestDialog) {
        m_selfTestDialog = new SelfTestDialog(this);
        connect(m_selfTestDialog, &SelfTestDialog::selfTestRequested, this, &MainWindow::onSelfTestRequested);
        connect(m_selfTestDialog, &QDialog::finished, this, &MainWindow::onCloseSelfTest);
    }

    m_selfTestDialog->show();
    m_selfTestDialog->raise();
    m_selfTestDialog->activateWindow();

    // 自验期间不能叠加，也不能切换信号类型
    if (ui.chkOverlay->isChecked())
        ui.chkOverlay->setChecked(false);
    updateSelfTestOverlayLock();
    ui.comboSignal->setEnabled(false);
}

// 对话框关闭（finished）后恢复界面，并撤掉自验曲线
void MainWindow::onCloseSelfTest(){
    updateSelfTestOverlayLock();
    ui.comboSignal->setEnabled(true);
    removeSelfTestCurves();
}


// 对话框关闭时从主图撤掉自验曲线
void MainWindow::removeSelfTestCurves()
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


// 把主图当前的画面存成图片
void MainWindow::onExportImage()
{
    // 图上没有曲线就不导出，也不弹保存对话框
    if (!m_plotController->hasCurves()) {
        statusBar()->showMessage(tr("图上没有曲线，无法导出"));
        return;
    }

    // 默认文件名是“数据文件名_信号类型_窗函数.png”，放在数据文件所在的目录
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

