#pragma once
#include <QDialog>
#include "ui_SelfTestDialog.h"

// 自验对话框：输入正弦参数，对比理论值和检测到的谱峰
class SelfTestDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SelfTestDialog(QWidget *parent = nullptr);

public slots:
    // 主窗口回传检测结果：填入检测值和偏差
    void applyDetection(double detFreq, double detMag);
    // 主窗口回传失败：检测值一栏标成失败，原因显示在表格下面
    void reportFailure(const QString &error);

    // 清空结果表的全部单元格和失败原因，并恢复“生成并检测”按钮
    void clearTable();

signals:
    // 用户点了“生成并检测”，参数是正弦的频率、幅值、采样率、点数
    void selfTestRequested(double freq, double amp, double fs, int n);

private slots:
    void onGenerateClicked();

private:
    Ui::SelfTestDialog ui;

    // 最近一次点击“生成并检测”时输入的理论值，回传结果时用来算偏差
    double m_theoryFreq = 0.0;
    double m_theoryAmp = 0.0;
};
