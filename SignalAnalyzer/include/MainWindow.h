#pragma once
#include <QtWidgets/QMainWindow>
#include <QHash>
#include <QStringList>
#include <QVector>
#include <memory>
#include "ui_MainWindow.h"
#include "SignalTypes.h"

class PlotController;
class SelfTestDialog;
class SignalWorker;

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
    void onExportImage();
    void onSelfTestRequested(double freq, double amp, double fs, int n, bool overlayToPlot);
    void onSelfTestOverlayCancelled();


    void onComputeFinished(const ComputeResult &result);
    void onScanFinished(const ScanResult &result);

private:
    void initUI();
    void setupCombos();
    void requestCompute();
    SignalType currentSignalType() const;
    QString currentWindowName() const;


    static const QVector<WindowDisplay>& windowDisplayMap();
    static QString windowShortName(const QString& id);
    void updateSelfTestOverlayLock();

    Ui::MainWindow ui;
    std::unique_ptr<SignalWorker> m_worker;
    std::unique_ptr<PlotController> m_plotController;

    SelfTestDialog *m_selfTestDialog = nullptr; // 懒创建
    bool m_pendingSelfTestOverlay = false;
    QStringList m_selfTestOverlayLabels; // 已叠加到主图的自验曲线图例名
    ComputeResult m_lastResult;          
    bool m_hasLastResult = false;

    QString m_dataFolder;
    QStringList m_importedPaths; // 和 comboFile 的下标一一对应
    QHash<QString, QString> m_keyByPath; // 绝对路径 -> 文件签名
    QString m_currentPath;

    // onImportFolder 里统计，onScanFinished 汇总到状态栏
    int m_pendingDuplicates = 0;
    int m_pendingUpdated = 0;
    bool m_pendingCurrentUpdate = false;
};