#include "widgets/polarchartwidget.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QtMath>

#include <cmath>

namespace
{
QString formatAngle(double value)
{
    const double rounded = std::round(value);
    if (std::abs(value - rounded) < 1e-6)
    {
        return QString::number(static_cast<int>(rounded));
    }
    return QString::number(value, 'f', 1);
}
} // namespace

PolarChartWidget::PolarChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumSize(minimumSizeHint());
    setAttribute(Qt::WA_OpaquePaintEvent);
    updateCursor();
}

void PolarChartWidget::setTitle(const QString &title)
{
    if (m_title == title)
    {
        return;
    }
    m_title = title;
    update();
}

QString PolarChartWidget::title() const
{
    return m_title;
}

void PolarChartWidget::setAzimuthOrigin(const double degrees)
{
    if (m_azimuthOrigin == degrees)
    {
        return;
    }
    m_azimuthOrigin = degrees;
    update();
}

double PolarChartWidget::azimuthOrigin() const
{
    return m_azimuthOrigin;
}

void PolarChartWidget::setAltitudeRange(const double minAltitude, const double maxAltitude)
{
    if (maxAltitude <= minAltitude)
    {
        return;
    }
    if (m_altitudeMin == minAltitude && m_altitudeMax == maxAltitude)
    {
        return;
    }
    m_altitudeMin = minAltitude;
    m_altitudeMax = maxAltitude;
    if (m_altitudeStep > 0.0)
    {
        regenerateLines(m_altitudeLines, m_altitudeMin, m_altitudeMax, m_altitudeStep, true);
    }
    update();
}

double PolarChartWidget::minAltitude() const
{
    return m_altitudeMin;
}

double PolarChartWidget::maxAltitude() const
{
    return m_altitudeMax;
}

void PolarChartWidget::setAzimuthStep(const double stepDegrees)
{
    m_azimuthStep = stepDegrees;
    regenerateLines(m_azimuthLines, 0.0, 360.0, m_azimuthStep, false);
    update();
}

void PolarChartWidget::setAltitudeStep(const double stepDegrees)
{
    m_altitudeStep = stepDegrees;
    regenerateLines(m_altitudeLines, m_altitudeMin, m_altitudeMax, m_altitudeStep, true);
    update();
}

void PolarChartWidget::setAzimuthLines(const QVector<double> &azimuthLines)
{
    m_azimuthLines = azimuthLines;
    update();
}

void PolarChartWidget::setAltitudeLines(const QVector<double> &altitudeLines)
{
    m_altitudeLines = altitudeLines;
    update();
}

void PolarChartWidget::setAzimuthLabelsVisible(const bool visible)
{
    if (m_showAzimuthLabels == visible)
    {
        return;
    }
    m_showAzimuthLabels = visible;
    update();
}

void PolarChartWidget::setAltitudeLabelsVisible(const bool visible)
{
    if (m_showAltitudeLabels == visible)
    {
        return;
    }
    m_showAltitudeLabels = visible;
    update();
}

void PolarChartWidget::setGridPen(const QPen &pen)
{
    m_gridPen = pen;
    update();
}

void PolarChartWidget::setPlotBackgroundColor(const QColor &color)
{
    if (m_plotBackground == color)
    {
        return;
    }
    m_plotBackground = color;
    update();
}

void PolarChartWidget::addMarker(const double azimuth, const double altitude, const QString &label)
{
    Marker marker;
    marker.azimuth = azimuth;
    marker.altitude = altitude;
    marker.label = label;
    m_markers.append(marker);
    update();
}

void PolarChartWidget::setMarkers(const QVector<Marker> &markers)
{
    m_markers = markers;
    update();
}

void PolarChartWidget::clearMarkers()
{
    if (m_markers.isEmpty())
    {
        return;
    }
    m_markers.clear();
    update();
}

void PolarChartWidget::setConstellationLines(const QVector<ConstellationLine> &lines)
{
    m_constellationLines = lines;
    update();
}

void PolarChartWidget::clearConstellationLines()
{
    if (m_constellationLines.isEmpty())
    {
        return;
    }
    m_constellationLines.clear();
    update();
}

void PolarChartWidget::resetView()
{
    m_zoom = 1.0;
    m_pan = QPointF(0.0, 0.0);
    m_dragging = false;
    updateCursor();
    update();
}

double PolarChartWidget::zoomFactor() const
{
    return m_zoom;
}

QSize PolarChartWidget::minimumSizeHint() const
{
    return {240, 240};
}

QSize PolarChartWidget::sizeHint() const
{
    return {560, 560};
}

PolarChartWidget::Layout PolarChartWidget::computeLayout() const
{
    Layout layout;
    const double titleHeight = m_title.isEmpty() ? 6.0 : 30.0;
    const double labelMargin = 26.0;
    const double availableWidth = width() - 2.0 * labelMargin;
    const double availableHeight = height() - titleHeight - 2.0 * labelMargin;
    const double side = qMin(availableWidth, availableHeight);

    layout.titleHeight = titleHeight;
    layout.radius = qMax(0.0, side / 2.0);
    layout.center = QPointF(width() / 2.0, titleHeight + (height() - titleHeight) / 2.0);
    return layout;
}

QPointF PolarChartWidget::plotCenter(const Layout &layout) const
{
    return layout.center + m_pan;
}

double PolarChartWidget::projectedRadiusNorm(const double altitude) const
{
    const double span = m_altitudeMax - m_altitudeMin;
    if (span <= 0.0)
    {
        return 0.0;
    }

    const double zenithDistance = qBound(0.0, m_altitudeMax - altitude, span);
    const double halfAngle = qDegreesToRadians(zenithDistance / 2.0);
    const double maxHalfAngle = qDegreesToRadians(span / 2.0);
    return std::tan(halfAngle) / std::tan(maxHalfAngle);
}

QPointF PolarChartWidget::polarToScreen(const double azimuth, const double altitude, const Layout &layout) const
{
    const double theta = qDegreesToRadians(azimuth + m_azimuthOrigin);
    const double distance = layout.radius * m_zoom * projectedRadiusNorm(altitude);

    return layout.center + m_pan
           + QPointF(std::cos(theta) * distance, -std::sin(theta) * distance);
}

void PolarChartWidget::clampPan()
{
    if (m_zoom <= 1.0)
    {
        m_pan = QPointF(0.0, 0.0);
        return;
    }

    const Layout layout = computeLayout();
    const double maxPan = (m_zoom - 1.0) * layout.radius;
    const double length = std::hypot(m_pan.x(), m_pan.y());
    if (length > maxPan && length > 0.0)
    {
        m_pan *= maxPan / length;
    }
}

void PolarChartWidget::updateCursor()
{
    if (m_dragging)
    {
        setCursor(Qt::ClosedHandCursor);
    }
    else if (m_zoom > 1.0)
    {
        setCursor(Qt::OpenHandCursor);
    }
    else
    {
        setCursor(Qt::ArrowCursor);
    }
}

void PolarChartWidget::regenerateLines(QVector<double> &lines, const double start, const double end,
                                       const double step, const bool includeEnd)
{
    lines.clear();
    if (step <= 0.0 || end < start)
    {
        return;
    }

    const double epsilon = 1e-9;
    for (double value = start; value <= end + epsilon; value += step)
    {
        if (!includeEnd && value >= end - epsilon)
        {
            break;
        }
        lines.append(value);
        if (lines.size() > 10000)
        {
            break;
        }
    }
}

void PolarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.fillRect(rect(), palette().color(QPalette::Window));

    const Layout layout = computeLayout();
    if (layout.radius <= 0.0)
    {
        return;
    }

    const QPointF center = plotCenter(layout);
    const double radius = layout.radius * m_zoom;
    const QRectF contentRect(0.0, layout.titleHeight, width(), height() - layout.titleHeight);
    const QFontMetricsF metrics(painter.font());

    painter.save();
    painter.setClipRect(contentRect);

    painter.setPen(Qt::NoPen);
    painter.setBrush(m_plotBackground);
    painter.drawEllipse(center, radius, radius);

    painter.save();
    QPainterPath diskPath;
    diskPath.addEllipse(center, radius, radius);
    painter.setClipPath(diskPath, Qt::IntersectClip);
    painter.setBrush(Qt::NoBrush);

    // Altitude rings
    const double altitudeSpan = m_altitudeMax - m_altitudeMin;
    if (altitudeSpan > 0.0)
    {
        painter.setPen(m_gridPen);
        for (const double altitude : m_altitudeLines)
        {
            const double circleRadius = radius * projectedRadiusNorm(altitude);
            if (circleRadius > 0.5)
            {
                painter.drawEllipse(center, circleRadius, circleRadius);
            }
        }
    }

    // Azimuth spokes
    painter.setPen(m_gridPen);
    for (const double azimuth : m_azimuthLines)
    {
        painter.drawLine(center, polarToScreen(azimuth, m_altitudeMin, layout));
    }

    // Constellation lines
    painter.setPen(QPen(Qt::cyan, 1.0));
    for (const ConstellationLine &line : m_constellationLines)
    {
        const QPointF first = polarToScreen(line.azimuth1, line.altitude1, layout);
        const QPointF second = polarToScreen(line.azimuth2, line.altitude2, layout);
        painter.drawLine(first, second);
    }

    // Constellation stars (line endpoints)
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(220, 220, 220));
    for (const ConstellationLine &line : m_constellationLines)
    {
        painter.drawEllipse(polarToScreen(line.azimuth1, line.altitude1, layout), 1.5, 1.5);
        painter.drawEllipse(polarToScreen(line.azimuth2, line.altitude2, layout), 1.5, 1.5);
    }

    // Marker symbols
    for (const Marker &marker : m_markers)
    {
        painter.setPen(QPen(Qt::white, 1.0));
        painter.setBrush(marker.color);
        painter.drawEllipse(polarToScreen(marker.azimuth, marker.altitude, layout), 2.5, 2.5);
    }

    painter.restore();

    // Marker labels
    for (const Marker &marker : m_markers)
    {
        if (marker.label.isEmpty())
        {
            continue;
        }

        const QPointF position = polarToScreen(marker.azimuth, marker.altitude, layout);
        const double textWidth = metrics.horizontalAdvance(marker.label);
        const double textHeight = metrics.height();
        const double padX = 3.0;
        const double padY = 1.0;
        const double gap = 5.0;

        const QRectF labelRect(position.x() - textWidth / 2.0 - padX,
                               position.y() - gap - textHeight - 2.0 * padY,
                               textWidth + 2.0 * padX,
                               textHeight + 2.0 * padY);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 128));
        painter.drawRect(labelRect);

        painter.setPen(Qt::white);
        painter.drawText(labelRect, Qt::AlignCenter, marker.label);
    }

    // Altitude labels along the downward radius
    if (m_showAltitudeLabels && altitudeSpan > 0.0)
    {
        for (const double altitude : m_altitudeLines)
        {
            if (altitude <= m_altitudeMin + 1e-6)
            {
                continue;
            }

            const double radiusNorm = projectedRadiusNorm(altitude);
            const double y = center.y() + radius * radiusNorm;
            const QRectF labelRect(center.x() - 44.0, y - metrics.height() / 2.0,
                                   40.0, metrics.height());
            painter.setPen(Qt::white);
            painter.drawText(labelRect, Qt::AlignRight | Qt::AlignVCenter, formatAngle(altitude));
        }
    }

    // Azimuth labels around the outer edge
    if (m_showAzimuthLabels)
    {
        painter.setPen(palette().color(QPalette::WindowText));
        for (const double azimuth : m_azimuthLines)
        {
            const QPointF edge = polarToScreen(azimuth, m_altitudeMin, layout);
            const QPointF direction = edge - center;
            const double length = std::hypot(direction.x(), direction.y());
            const QPointF labelPosition = length > 0.0
                                              ? edge + direction * (12.0 / length)
                                              : edge;
            const QRectF labelRect(labelPosition.x() - 24.0,
                                   labelPosition.y() - metrics.height() / 2.0,
                                   48.0, metrics.height());
            painter.drawText(labelRect, Qt::AlignCenter, formatAngle(azimuth));
        }
    }

    painter.restore();

    // Title
    if (!m_title.isEmpty())
    {
        QFont titleFont = font();
        titleFont.setBold(true);
        if (titleFont.pointSizeF() > 0.0)
        {
            titleFont.setPointSizeF(titleFont.pointSizeF() * 1.15);
        }
        painter.setFont(titleFont);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(QRectF(0.0, 4.0, width(), layout.titleHeight - 8.0),
                         Qt::AlignHCenter | Qt::AlignVCenter, m_title);
    }
}

void PolarChartWidget::wheelEvent(QWheelEvent *event)
{
    double delta = static_cast<double>(event->angleDelta().y());
    if (qFuzzyIsNull(delta))
    {
        delta = static_cast<double>(event->pixelDelta().y());
    }
    if (qFuzzyIsNull(delta))
    {
        event->ignore();
        return;
    }

    const Layout layout = computeLayout();
    if (layout.radius <= 0.0)
    {
        event->ignore();
        return;
    }

    const double newZoom = qBound(1.0, m_zoom * std::pow(1.0015, delta), 64.0);
    if (std::abs(newZoom - m_zoom) < 1e-12)
    {
        event->accept();
        return;
    }

    if (newZoom <= 1.0)
    {
        m_zoom = 1.0;
        m_pan = QPointF(0.0, 0.0);
    }
    else
    {
        const QPointF cursor = event->position();
        const QPointF anchor = (cursor - (layout.center + m_pan)) / m_zoom;
        m_pan = cursor - layout.center - anchor * newZoom;
        m_zoom = newZoom;
        clampPan();
    }

    updateCursor();
    update();
    event->accept();
}

void PolarChartWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_zoom > 1.0)
    {
        m_dragging = true;
        m_dragStartPos = event->position();
        m_dragStartPan = m_pan;
        updateCursor();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void PolarChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging)
    {
        if (!(event->buttons() & Qt::LeftButton))
        {
            m_dragging = false;
            updateCursor();
        }
        else
        {
            m_pan = m_dragStartPan + (event->position() - m_dragStartPos);
            clampPan();
            update();
            event->accept();
            return;
        }
    }
    QWidget::mouseMoveEvent(event);
}

void PolarChartWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton)
    {
        m_dragging = false;
        updateCursor();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void PolarChartWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
    {
        resetView();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}
