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
    void applyDetection(double detFreq, double detMag);
    void reportFailure(const QString &error);

signals:
    void selfTestRequested(double freq, double amp, double fs, int n, bool overlayToPlot);
    void overlayCancelled();

private slots:
    void onGenerateClicked();

private:
    Ui::SelfTestDialog ui;

    double m_theoryFreq = 0.0;
    double m_theoryAmp = 0.0;
};
