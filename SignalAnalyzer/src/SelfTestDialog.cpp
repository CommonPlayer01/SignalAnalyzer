#include "SelfTestDialog.h"
#include <QHeaderView>
#include <QPushButton>
#include <QTableWidgetItem>

namespace {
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

    connect(ui.btnGenerate, &QPushButton::clicked, this, &SelfTestDialog::onGenerateClicked);
}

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

void SelfTestDialog::clearTable()
{
    ui.tableResult->setItem(kFreqRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 0, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 1, new QTableWidgetItem());
    ui.tableResult->setItem(kFreqRow, 2, new QTableWidgetItem());
    ui.tableResult->setItem(kAmpRow, 2, new QTableWidgetItem());
}