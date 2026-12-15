#include "SelfTestDialog.h"
#include <QHeaderView>
#include <QPushButton>
#include <QTableWidgetItem>

namespace {
// 结果表的行号：第 0 行是频率，第 1 行是幅值
constexpr int kFreqRow = 0;
constexpr int kAmpRow = 1;
} // namespace

SelfTestDialog::SelfTestDialog(QWidget *parent)
    : QDialog(parent)
{
    ui.setupUi(this);

    // 表头的拉伸方式在 Designer 里没有对应属性，只能写在代码里
    ui.tableResult->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui.tableResult->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);

    // 对话框只负责收参数和显示结果，真正的计算由主窗口完成
    connect(ui.btnGenerate, &QPushButton::clicked, this, &SelfTestDialog::onGenerateClicked);
}

// 先把理论值填进表格，检测值一栏写“检测中…”，等主窗口回传结果；
// 这期间禁用按钮，避免重复提交
void SelfTestDialog::onGenerateClicked()
{
    m_theoryFreq = ui.spinFreq->value();
    m_theoryAmp = ui.spinAmp->value();
    const double fs = ui.spinFs->value();
    const int n = ui.spinN->value();

    ui.tableResult->setItem(kFreqRow, 0, new QTableWidgetItem(QString::number(m_theoryFreq, 'f', 3)));
    ui.tableResult->setItem(kAmpRow, 0, new QTableWidgetItem(QString::number(m_theoryAmp, 'f', 4)));
    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem(QStringLiteral("检测中…")));
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem(QStringLiteral("检测中…")));
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem(QStringLiteral("—")));
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem(QStringLiteral("—")));
    // 新的一次检测开始，上一轮的失败原因不再显示
    ui.lblError->hide();

    ui.btnGenerate->setEnabled(false);
    emit selfTestRequested(m_theoryFreq, m_theoryAmp, fs, n);
}

void SelfTestDialog::applyDetection(double detFreq, double detMag)
{
    ui.btnGenerate->setEnabled(true);

    // 偏差 = 检测值 - 理论值
    const double freqErr = detFreq - m_theoryFreq;
    const double ampErr = detMag - m_theoryAmp;

    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem(QString::number(detFreq, 'f', 3)));
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem(QString::number(freqErr, 'f', 3)));
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem(QString::number(detMag, 'f', 4)));
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem(QString::number(ampErr, 'f', 4)));
}

// 主窗口回传失败：检测值一栏标成“失败”，原因显示在表格下面，按钮恢复可点
void SelfTestDialog::reportFailure(const QString &error)
{
    ui.btnGenerate->setEnabled(true);

    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem(QStringLiteral("失败")));
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem(QStringLiteral("失败")));
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem(QStringLiteral("—")));
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem(QStringLiteral("—")));

    // 原因是一整句话，表格的格子放不下，显示在表格下面那行红字里（自动换行）
    ui.lblError->setText(QStringLiteral("失败原因：") + error);
    ui.lblError->show();
}

// 清空结果表的全部单元格和失败原因。表里不再有在等的结果，所以顺便恢复按钮：主窗口清空曲线时会发起新的计算，
// 还在计算的旧自验结果回来后会被丢弃，不会再有人来恢复它
void SelfTestDialog::clearTable()
{
    ui.btnGenerate->setEnabled(true);
    ui.tableResult->setItem(kFreqRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem());

    ui.lblError->setText(QString());
    ui.lblError->hide();
}