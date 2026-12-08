#pragma once
#include <QtWidgets/QMainWindow>
#include <QHash>
#include <QStringList>
#include <QThread>
#include <QVector>
#include <atomic>
#include <cstdint>
#include <memory>
#include "ui_MainWindow.h"
#include "SignalTypes.h"

class PlotController;
class SelfTestDialog;
class ComputeTask;
class ScanTask;

struct WindowDisplay {
    QString id;
    QString comboName;
    QString shortName;
};


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    void makeConnection();
    ~MainWindow();

private slots:
    void onImportFolder();
    void onFileChanged(int index);
    void onSignalChanged(int index);
    void onWindowChanged(int index);
    void onOverlayToggled(bool checked);
    void onClearCurves();
    void onOpenSelfTest();
    void onCloseSelfTest();
    void onExportImage();
    void onSelfTestRequested(double freq, double amp, double fs, int n);


    // 带代际号：只处理最新一次请求的结果
    void onComputeFinished(quint64 generation, const ComputeResult &result);
    void onScanFinished(quint64 generation, const ScanResult &result);

private:
    void initUI();
    void setupCombos();
    void setupTasks();
    void requestCompute();
    void requestCompute(const ComputeRequest &request);
    void requestScan(const QString &folder);
    SignalType currentSignalType() const;
    QString currentWindowName() const;
    QString currentLabel() const;


    static const QVector<WindowDisplay>& windowDisplayMap();
    static QString windowShortName(const QString& id);
    void updateSelfTestOverlayLock();
    void removeSelfTestCurves();

    Ui::MainWindow ui;
    std::unique_ptr<PlotController> m_plotController;

    // 计算和扫描各用一个线程，代际号也分开，切换信号类型不会打断正在进行的导入
    std::shared_ptr<std::atomic<std::uint64_t>> m_computeGeneration;
    std::shared_ptr<std::atomic<std::uint64_t>> m_scanGeneration;
    ComputeTask *m_computeTask = nullptr;
    ScanTask *m_scanTask = nullptr;
    QThread m_computeThread;
    QThread m_scanThread;

    SelfTestDialog *m_selfTestDialog = nullptr; // 懒创建
    QStringList m_selfTestOverlayLabels; // 已叠加到主图的自验曲线图例名

    QString m_dataFolder;
    QStringList m_importedPaths; // 和 comboFile 的下标一一对应
    QHash<QString, QString> m_keyByPath; // 绝对路径 -> 文件签名
    QString m_currentPath;
};