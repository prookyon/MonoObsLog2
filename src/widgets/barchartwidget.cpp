#include "widgets/barchartwidget.h"

#include <QFontMetricsF>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace
{
double niceStep(double maxValue, int targetIntervals = 5)
{
    if (maxValue <= 0.0)
    {
        return 1.0;
    }

    const double roughStep = maxValue / targetIntervals;
    const double magnitude = std::pow(10.0, std::floor(std::log10(roughStep)));
    const double normalized = roughStep / magnitude;

    double nice = 10.0;
    if (normalized <= 1.0)
    {
        nice = 1.0;
    }
    else if (normalized <= 2.0)
    {
        nice = 2.0;
    }
    else if (normalized <= 5.0)
    {
        nice = 5.0;
    }

    return nice * magnitude;
}

QString formatTickLabel(double value, double step)
{
    int decimals = 0;
    double scaledStep = step;
    while (std::abs(scaledStep - std::round(scaledStep)) > 1e-6 && decimals < 4)
    {
        scaledStep *= 10.0;
        ++decimals;
    }

    QString text = QString::number(value, 'f', decimals);
    if (decimals > 0)
    {
        while (text.endsWith('0'))
        {
            text.chop(1);
        }
        if (text.endsWith('.'))
        {
            text.chop(1);
        }
    }
    return text;
}
} // namespace

BarChartWidget::BarChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void BarChartWidget::setTitle(const QString &title)
{
    if (m_title == title)
    {
        return;
    }
    m_title = title;
    update();
}

QString BarChartWidget::title() const
{
    return m_title;
}

void BarChartWidget::setAxisTitles(const QString &xTitle, const QString &yTitle)
{
    setXAxisTitle(xTitle);
    setYAxisTitle(yTitle);
}

void BarChartWidget::setXAxisTitle(const QString &title)
{
    if (m_xAxisTitle == title)
    {
        return;
    }
    m_xAxisTitle = title;
    update();
}

void BarChartWidget::setYAxisTitle(const QString &title)
{
    if (m_yAxisTitle == title)
    {
        return;
    }
    m_yAxisTitle = title;
    update();
}

void BarChartWidget::setBarColor(const QColor &color)
{
    if (m_barColor == color)
    {
        return;
    }
    m_barColor = color;
    update();
}

QColor BarChartWidget::barColor() const
{
    return m_barColor;
}

void BarChartWidget::setData(const QStringList &categories, const QVector<double> &values)
{
    m_categories = categories;
    m_values = values;
    update();
}

void BarChartWidget::clear()
{
    if (m_categories.isEmpty() && m_values.isEmpty())
    {
        return;
    }
    m_categories.clear();
    m_values.clear();
    update();
}

QSize BarChartWidget::minimumSizeHint() const
{
    return {240, 240};
}

QSize BarChartWidget::sizeHint() const
{
    return {640, 420};
}

void BarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QColor backgroundColor = palette().color(QPalette::Window);
    const QColor textColor = palette().color(QPalette::WindowText);
    const QColor axisColor(90, 90, 90);
    painter.fillRect(rect(), backgroundColor);

    if (width() <= 0 || height() <= 0)
    {
        return;
    }

    QFont titleFont = font();
    titleFont.setBold(true);
    if (titleFont.pointSizeF() > 0.0)
    {
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.15);
    }
    QFont axisTitleFont = font();
    axisTitleFont.setBold(true);
    const QFont tickFont = font();

    const QFontMetricsF titleMetrics(titleFont);
    const QFontMetricsF axisTitleMetrics(axisTitleFont);
    const QFontMetricsF tickMetrics(tickFont);

    double maxValue = 0.0;
    for (const double value : m_values)
    {
        maxValue = qMax(maxValue, value);
    }
    const double yMax = maxValue > 0.0 ? maxValue * 1.05 : 1.0;
    const double yStep = niceStep(yMax);

    QVector<double> yTicks;
    for (double tick = 0.0; tick <= yMax + yStep * 1e-6; tick += yStep)
    {
        yTicks.append(tick);
    }

    double maxYTickWidth = 0.0;
    for (const double tick : yTicks)
    {
        maxYTickWidth = qMax(maxYTickWidth, tickMetrics.horizontalAdvance(formatTickLabel(tick, yStep)));
    }

    const double plotTop = m_title.isEmpty() ? 12.0 : 10.0 + titleMetrics.height() + 10.0;
    const double yTitleWidth = m_yAxisTitle.isEmpty() ? 0.0 : axisTitleMetrics.height();
    double plotLeft = 8.0;
    if (yTitleWidth > 0.0)
    {
        plotLeft += yTitleWidth + 6.0;
    }
    plotLeft += maxYTickWidth + 8.0;

    const double plotRight = width() - 14.0;
    const double xTickHeight = tickMetrics.height();
    const double xTitleHeight = axisTitleMetrics.height();

    double bottomMargin = 10.0;
    if (!m_xAxisTitle.isEmpty())
    {
        bottomMargin += xTitleHeight + 4.0;
    }
    if (!m_categories.isEmpty())
    {
        bottomMargin += xTickHeight + 6.0;
    }
    const double plotBottom = height() - bottomMargin;

    if (!m_title.isEmpty())
    {
        painter.setFont(titleFont);
        painter.setPen(textColor);
        const QRectF titleRect(0.0, 8.0, width(), titleMetrics.height());
        painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter, m_title);
    }

    if (plotRight - plotLeft < 10.0 || plotBottom - plotTop < 10.0)
    {
        return;
    }

    const QRectF plotRect(plotLeft, plotTop, plotRight - plotLeft, plotBottom - plotTop);

    // Axes
    painter.setPen(QPen(axisColor, 1.0));
    painter.drawLine(QPointF(plotRect.left(), plotRect.top()),
                     QPointF(plotRect.left(), plotRect.bottom()));
    painter.drawLine(QPointF(plotRect.left(), plotRect.bottom()),
                     QPointF(plotRect.right(), plotRect.bottom()));

    // Y axis tick marks and labels
    for (const double tick : yTicks)
    {
        const double y = plotRect.bottom() - (tick / yMax) * plotRect.height();
        painter.setPen(QPen(axisColor, 1.0));
        painter.drawLine(QPointF(plotRect.left() - 4.0, y), QPointF(plotRect.left(), y));

        painter.setFont(tickFont);
        painter.setPen(textColor);
        const QRectF labelRect(plotRect.left() - 8.0 - maxYTickWidth,
                               y - tickMetrics.height() / 2.0,
                               maxYTickWidth, tickMetrics.height());
        painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter,
                         formatTickLabel(tick, yStep));
    }

    // Y axis title
    if (!m_yAxisTitle.isEmpty())
    {
        painter.save();
        painter.setFont(axisTitleFont);
        painter.setPen(textColor);
        const QPointF center(8.0 + yTitleWidth / 2.0, plotRect.center().y());
        painter.translate(center);
        painter.rotate(-90.0);
        painter.drawText(QRectF(-plotRect.height() / 2.0, -yTitleWidth / 2.0,
                                plotRect.height(), yTitleWidth),
                         Qt::AlignCenter, m_yAxisTitle);
        painter.restore();
    }

    // Bars
    const int valueCount = m_values.size();
    const double barSlotWidth = valueCount > 0 ? plotRect.width() / valueCount : 0.0;
    if (valueCount > 0)
    {
        const double barWidth = qMax(1.0, barSlotWidth * 0.76);
        const double cornerRadius = qMin(3.0, barWidth / 2.0);

        painter.save();
        painter.setClipRect(plotRect);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_barColor);
        for (int i = 0; i < valueCount; ++i)
        {
            const double value = qMax(0.0, m_values[i]);
            const double barHeight = (value / yMax) * plotRect.height();
            if (barHeight <= 0.0)
            {
                continue;
            }
            const double barLeft = plotRect.left() + i * barSlotWidth
                                   + (barSlotWidth - barWidth) / 2.0;
            const QRectF barRect(barLeft, plotRect.bottom() - barHeight, barWidth, barHeight);
            QPainterPath barPath;
            barPath.addRoundedRect(barRect, cornerRadius, cornerRadius);
            painter.drawPath(barPath);
        }
        painter.restore();

        // Value labels above bars
        painter.setFont(tickFont);
        painter.setPen(textColor);
        for (int i = 0; i < valueCount; ++i)
        {
            const QString label = QString::number(m_values[i], 'f', 1);
            const double textWidth = tickMetrics.horizontalAdvance(label);
            if (textWidth > barSlotWidth)
            {
                continue;
            }
            const double value = qMax(0.0, m_values[i]);
            const double barHeight = (value / yMax) * plotRect.height();
            const double centerX = plotRect.left() + (i + 0.5) * barSlotWidth;
            const QRectF labelRect(centerX - textWidth / 2.0 - 2.0,
                                   plotRect.bottom() - barHeight - 4.0 - tickMetrics.height(),
                                   textWidth + 4.0, tickMetrics.height());
            painter.drawText(labelRect, Qt::AlignCenter, label);
        }
    }

    // X axis labels and title
    const int categoryCount = m_categories.size();
    const double categorySlotWidth = categoryCount > 0 ? plotRect.width() / categoryCount : 0.0;
    if (categoryCount > 0 && categorySlotWidth > 0.0)
    {
        double maxCategoryWidth = 0.0;
        for (const QString &category : m_categories)
        {
            maxCategoryWidth = qMax(maxCategoryWidth, tickMetrics.horizontalAdvance(category));
        }
        const int labelStep = qMax(1, static_cast<int>(std::ceil(
            (maxCategoryWidth + 10.0) / categorySlotWidth)));

        painter.setFont(tickFont);
        for (int i = 0; i < categoryCount; i += labelStep)
        {
            const double centerX = plotRect.left() + (i + 0.5) * categorySlotWidth;
            painter.setPen(QPen(axisColor, 1.0));
            painter.drawLine(QPointF(centerX, plotRect.bottom()),
                             QPointF(centerX, plotRect.bottom() + 4.0));

            painter.setPen(textColor);
            const double labelWidth = qMax(categorySlotWidth,
                                           tickMetrics.horizontalAdvance(m_categories[i]) + 6.0);
            const QRectF labelRect(centerX - labelWidth / 2.0, plotRect.bottom() + 6.0,
                                   labelWidth, xTickHeight);
            painter.drawText(labelRect, Qt::AlignHCenter | Qt::AlignTop, m_categories[i]);
        }

        if (!m_xAxisTitle.isEmpty())
        {
            painter.setFont(axisTitleFont);
            painter.setPen(textColor);
            const QRectF titleRect(plotRect.left(),
                                   plotRect.bottom() + 6.0 + xTickHeight + 4.0,
                                   plotRect.width(), xTitleHeight);
            painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignTop, m_xAxisTitle);
        }
    }
}
