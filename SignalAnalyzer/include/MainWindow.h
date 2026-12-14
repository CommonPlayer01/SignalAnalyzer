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

// 窗函数的显示信息：id 是 WindowFactory 里注册的名称，comboName 显示在下拉框里，
// shortName 用在图例名和导出的文件名里
struct WindowDisplay {
    QString id;
    QString comboName;
    QString shortName;
};


// 主窗口：导入数据文件夹，按用户的选择（文件 / 信号类型 / 窗函数）发起计算。
// 扫描和计算都放在工作线程里做，结果回到主线程后交给 PlotController 画到主图上
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    void makeConnection(); // 连接界面控件和任务对象的信号
    ~MainWindow();

private slots:
    // 选好文件夹后发起扫描，扫描完成后在 onScanFinished 里把文件填进下拉框
    void onImportFolder();
    void onFileChanged(int index);
    // 切换信号类型：清掉已有曲线，再按新类型重算当前文件
    void onSignalChanged(int index);
    void onWindowChanged(int index);
    // 勾选状态变化。取消勾选时只保留当前选择对应的那条曲线
    void onOverlayToggled(bool checked);
    void onClearCurves();
    void onOpenSelfTest();
    // 自验对话框关掉后恢复界面状态，并撤掉主图上的自验曲线
    void onCloseSelfTest();
    void onExportImage();
    // 自验对话框请求“生成并检测”，据此发起一次内置正弦的计算
    void onSelfTestRequested(double freq, double amp, double fs, int n);


    // 带代际号：只处理最新一次请求的结果
    void onComputeFinished(quint64 generation, const ComputeResult &result);
    void onScanFinished(quint64 generation, const ScanResult &result);

private:
    void initUI(); // 搭界面，设置绘图控件的拖动、缩放和外观
    void setupCombos();
    void setupTasks(); // 创建计算线程和扫描线程，把任务对象移进去
    void requestCompute(); // 按界面当前的选择（文件 / 信号类型 / 窗函数）发起计算
    void requestCompute(const ComputeRequest &request); // 投递到计算线程，带上新的代际号
    void requestScan(const QString &folder); // 投递到扫描线程，带上新的代际号
    SignalType currentSignalType() const;
    QString currentWindowName() const;
    QString currentLabel() const;


    static const QVector<WindowDisplay>& windowDisplayMap();
    static QString windowShortName(const QString& id);
    void updateSelfTestOverlayLock();
    void removeSelfTestCurves();

    Ui::MainWindow ui;
    std::unique_ptr<PlotController> m_plotController; // 管理主图上的曲线

    // 计算和扫描各用一个线程，代际号也分开，切换信号类型不会打断正在进行的导入
    std::shared_ptr<std::atomic<std::uint64_t>> m_computeGeneration;
    std::shared_ptr<std::atomic<std::uint64_t>> m_scanGeneration;
    ComputeTask *m_computeTask = nullptr;
    ScanTask *m_scanTask = nullptr;
    QThread m_computeThread;
    QThread m_scanThread;

    SelfTestDialog *m_selfTestDialog = nullptr; // 懒创建
    QStringList m_selfTestOverlayLabels; // 已叠加到主图的自验曲线图例名

    QString m_dataFolder; // 最近一次导入的文件夹，下次选文件夹时从这里开始
    QStringList m_importedPaths; // 和 comboFile 的下标一一对应
    QHash<QString, QString> m_keyByPath; // 绝对路径 -> 文件签名
    QString m_currentPath; // 当前选中文件的绝对路径，为空表示没有选中
};