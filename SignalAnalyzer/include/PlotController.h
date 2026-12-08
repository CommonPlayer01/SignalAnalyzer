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

    // 一屏显示的点数：横轴只开到前这么多个点，其余的拖动时再看；小于等于 0 表示整条曲线
    void setVisiblePoints(int points);

    void setResult(const ComputeResult &result); // 替换成单条曲线
    void appendResult(const ComputeResult &result); // 叠加一条
    bool hasResult(const QString &label) const;
    bool removeResult(const QString &label);
    void keepResult(const QString &label); // 只保留这一条
    void clear();
    bool hasCurves() const; // 图上有没有曲线
    bool exportImage(const QString &filePath);

private:
    QCPGraph *acquireGraph();
    bool removeGraphs(const QString &label, bool keepMatching);
    void fitAxes(); // 纵轴按全部数据定范围，横轴只开到前 m_visiblePoints 个点
    void resetGraphs(); // 清空数据和图例，不重绘

    QCustomPlot *m_plot;
    int m_curveCount = 0;
    int m_visiblePoints = 1000;
};