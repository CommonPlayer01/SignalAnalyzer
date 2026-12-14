#pragma once
#include "SignalTypes.h"
#include <QObject>

class QCustomPlot;
class QCPGraph;

// 管理主图（QCustomPlot）上的曲线：显示、叠加、删除、清空，以及坐标轴范围和导出图片。
// 只在主线程使用
class PlotController : public QObject
{
	Q_OBJECT

public:
	explicit PlotController(QCustomPlot *plot, QObject *parent = nullptr);

	// 一屏显示的点数：横轴只开到前这么多个点，其余的拖动时再看；小于等于 0 表示整条曲线
	void setVisiblePoints(int points);

	void setResult(const ComputeResult &result); // 替换成单条曲线
	void appendResult(const ComputeResult &result); // 叠加一条
	bool hasResult(const QString &label) const; // 图上有没有这个图例名的曲线
	bool removeResult(const QString &label); // 删掉这个图例名的曲线，返回是否真的删了
	void keepResult(const QString &label); // 只保留这一条
	void clear(); // 清空全部曲线
	bool hasCurves() const; // 图上有没有曲线
	bool exportImage(const QString &filePath); // 保存为图片，格式看文件扩展名

private:
	// 取第 m_curveCount 条曲线，没有就新建；clear() 留下的隐藏曲线会被重新用上
	QCPGraph *acquireGraph();
	// keepMatching 为 true 时保留同名的、删掉其余曲线，否则只删同名的
	bool removeGraphs(const QString &label, bool keepMatching);
	void fitAxes(); // 纵轴按全部数据定范围，横轴只开到前 m_visiblePoints 个点
	void resetGraphs(); // 清空数据和图例，不重绘

	QCustomPlot *m_plot;
	int m_curveCount = 0; // 当前在用的曲线条数，也是下一条曲线的下标
	int m_visiblePoints = 1000; // 一屏显示的点数，默认 1000
};
