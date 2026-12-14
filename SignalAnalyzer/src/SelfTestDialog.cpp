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

void SelfTestDialog::reportFailure(const QString &error)
{
    ui.btnGenerate->setEnabled(true);
    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem(QStringLiteral("失败")));
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem(QStringLiteral("失败")));
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem(error));
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem(QString()));

    clearTable();
}

// 清空结果表的全部单元格
void SelfTestDialog::clearTable()
{
    ui.tableResult->setItem(kFreqRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem());
}