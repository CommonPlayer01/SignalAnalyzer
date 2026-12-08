#pragma once
#include <QObject>
#include "SignalTypes.h"

class QCustomPlot;
class QCPGraph;

class PlotController : public QObject
{
    Q_OBJECT

public:
    explicit PlotController(QCustomPlot *plot, QObject *parent = nullptr);

    void setResult(const ComputeResult &result); // 替换成单条曲线
    void appendResult(const ComputeResult &result); // 叠加一条
    bool hasResult(const QString &label) const;
    bool removeResult(const QString &label);
    void clear();
    bool exportImage(const QString &filePath);

private:
    QCPGraph *acquireGraph();
    void resetGraphs(); // 清空数据和图例，不重绘

    QCustomPlot *m_plot;
    int m_curveCount = 0;
};