#ifndef BARCHARTWIDGET_H
#define BARCHARTWIDGET_H

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class BarChartWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BarChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    QString title() const;

    void setAxisTitles(const QString &xTitle, const QString &yTitle);
    void setXAxisTitle(const QString &title);
    void setYAxisTitle(const QString &title);

    void setBarColor(const QColor &color);
    QColor barColor() const;

    void setData(const QStringList &categories, const QVector<double> &values);
    void clear();

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_title;
    QString m_xAxisTitle;
    QString m_yAxisTitle;
    QColor m_barColor{63, 148, 224};
    QStringList m_categories;
    QVector<double> m_values;
};

#endif // BARCHARTWIDGET_H
