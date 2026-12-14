#include "PlotController.h"
#include <QColor>
#include <QPen>
#include <QPixmap>
#include <QVector>
#include <Qt>
#include <iterator>
#include "qcustomplot.h"

namespace {

// 叠加曲线的配色，循环使用
const QColor kPalette[] = {
    QColor(0x1E, 0x78, 0xC8),
    QColor(0xF0, 0x8A, 0x24),
    QColor(0x2F, 0xA8, 0x4F),
    QColor(0xD6, 0x45, 0x45),
    QColor(0x94, 0x66, 0xD6),
    QColor(0x16, 0xA0, 0xA8),
    QColor(0xB0, 0x6A, 0x4B),
    QColor(0xD4, 0x57, 0xA8),
};
constexpr int kPaletteSize = static_cast<int>(std::size(kPalette));

// 结果没有带图例名时，按信号类型给的默认名称
QString graphNameFor(SignalType type)
{
    switch (type) {
    case SignalType::AmplitudeSpectrum: return QStringLiteral("幅值谱（线性谱）");
    case SignalType::PowerSpectrum:     return QStringLiteral("自功率谱");
    case SignalType::TimeDomain:
    default:                            return QStringLiteral("时域信号");
    }
}

// 坐标轴标题随信号类型变化
QString xLabelFor(SignalType type)
{
    return type == SignalType::TimeDomain ? QStringLiteral("时间 (s)")
                                          : QStringLiteral("频率 (Hz)");
}

QString yLabelFor(SignalType type)
{
    switch (type) {
    case SignalType::PowerSpectrum: return QStringLiteral("功率");
    case SignalType::AmplitudeSpectrum:
    case SignalType::TimeDomain:
    default:                        return QStringLiteral("幅值");
    }
}

} // namespace

PlotController::PlotController(QCustomPlot *plot, QObject *parent)
    : QObject(parent)
    , m_plot(plot)
{}

void PlotController::setVisiblePoints(int points)
{
    m_visiblePoints = points;

    // 图上已经有曲线的话，按新的点数重新定横轴范围
    if (m_plot == nullptr || m_curveCount <= 0)
        return;

    fitAxes();
    m_plot->replot();
}

// 按下标取曲线：这个位置上已经有就复用，没有才 addGraph；颜色按下标循环取
QCPGraph *PlotController::acquireGraph()
{
    if (m_plot == nullptr)
        return nullptr;

    QCPGraph *graph = (m_curveCount < m_plot->graphCount())
                          ? m_plot->graph(m_curveCount)
                          : m_plot->addGraph();
    // clear() 时隐藏并移出了图例，这里恢复
    graph->setVisible(true);
    graph->addToLegend();
    graph->setPen(QPen(kPalette[m_curveCount % kPaletteSize], 1.5));
    ++m_curveCount;
    return graph;
}

// 替换成单条曲线：先清空，再叠加这一条
void PlotController::setResult(const ComputeResult &result)
{
    // resetGraphs 不重绘，后面 appendResult 会整体画一次
    resetGraphs();
    appendResult(result);
}

// 叠加一条曲线。只画降采样后的 display 数据，坐标轴按全部曲线重新适配
void PlotController::appendResult(const ComputeResult &result)
{
    if (m_plot == nullptr)
        return;

    QCPGraph *graph = acquireGraph();
    if (graph == nullptr)
        return;

    graph->setName(result.label.isEmpty() ? graphNameFor(result.signalType) : result.label);
    graph->setData(result.displayX, result.displayY);

    m_plot->xAxis->setLabel(xLabelFor(result.signalType));
    m_plot->yAxis->setLabel(yLabelFor(result.signalType));
    fitAxes();
    m_plot->replot();
}

bool PlotController::hasResult(const QString &label) const
{
    if (m_plot == nullptr || label.isEmpty())
        return false;

    for (int i = 0; i < m_plot->graphCount(); ++i) {
        const QCPGraph *graph = m_plot->graph(i);
        // clear() 之后留下的隐藏空曲线不算
        if (graph != nullptr && graph->visible() && !graph->data()->isEmpty()
            && graph->name() == label)
            return true;
    }
    return false;
}

bool PlotController::removeResult(const QString &label)
{
    return removeGraphs(label, false);
}

void PlotController::keepResult(const QString &label)
{
    removeGraphs(label, true);
}

// keepMatching 为 true 时保留同名的、删掉其余曲线，否则只删同名的
bool PlotController::removeGraphs(const QString &label, bool keepMatching)
{
    if (m_plot == nullptr || label.isEmpty())
        return false;

    bool removed = false;
    // 倒着删，removeGraph 会让后面的下标前移
    for (int i = m_plot->graphCount() - 1; i >= 0; --i) {
        QCPGraph *graph = m_plot->graph(i);
        // clear() 之后留下的隐藏空曲线不算
        if (!graph->visible() || graph->data()->isEmpty())
            continue;
        if ((graph->name() == label) == keepMatching)
            continue;

        m_plot->removeGraph(graph);
        --m_curveCount;
        removed = true;
    }

    if (!removed)
        return false;

    if (m_curveCount < 0)
        m_curveCount = 0;

    // 删除后颜色重新按顺序分配，和曲线下标保持对应
    for (int i = 0; i < m_curveCount && i < m_plot->graphCount(); ++i)
        m_plot->graph(i)->setPen(QPen(kPalette[i % kPaletteSize], 1.5));

    fitAxes();
    m_plot->replot();
    return true;
}

void PlotController::fitAxes()
{
    m_plot->rescaleAxes();
    if (m_visiblePoints <= 0)
        return;

    // 右端取各条曲线第 m_visiblePoints 个点里最小的那个，这样一屏内每条曲线都不超过这么多点
    bool found = false;
    bool limited = false;
    double lower = 0.0;
    double upper = 0.0;
    for (int i = 0; i < m_plot->graphCount(); ++i) {
        const QCPGraph *graph = m_plot->graph(i);
        // clear() 之后留下的隐藏空曲线不算
        if (!graph->visible() || graph->data()->isEmpty())
            continue;

        const double first = graph->data()->begin()->key;
        lower = found ? qMin(lower, first) : first;
        found = true;

        if (graph->data()->size() > m_visiblePoints) {
            const double nth = graph->data()->at(m_visiblePoints - 1)->key;
            upper = limited ? qMin(upper, nth) : nth;
            limited = true;
        }
    }

    if (limited && upper > lower)
        m_plot->xAxis->setRange(lower, upper);
}

// 清空全部曲线并立即重绘
void PlotController::clear()
{
    if (m_plot == nullptr)
        return;

    resetGraphs();
    m_plot->replot();
}

void PlotController::resetGraphs()
{
    if (m_plot == nullptr)
        return;

    // 曲线对象留着给 acquireGraph 复用，这里只清数据、隐藏、移出图例
    for (int i = 0; i < m_plot->graphCount(); ++i) {
        m_plot->graph(i)->data()->clear();
        m_plot->graph(i)->setName(QString());
        m_plot->graph(i)->removeFromLegend();
        m_plot->graph(i)->setVisible(false);
    }
    m_curveCount = 0;
}

bool PlotController::hasCurves() const
{
    if (m_plot == nullptr)
        return false;

    for (int i = 0; i < m_plot->graphCount(); ++i) {
        const QCPGraph *graph = m_plot->graph(i);
        // clear() 之后留下的隐藏空曲线不算
        if (graph->visible() && !graph->data()->isEmpty())
            return true;
    }
    return false;
}

bool PlotController::exportImage(const QString &filePath)
{
    if (m_plot == nullptr || filePath.isEmpty())
        return false;

    // 按 2 倍分辨率导出，格式由文件扩展名决定
    const QPixmap pixmap = m_plot->toPixmap(0, 0, 2.0);
    return pixmap.save(filePath);
}