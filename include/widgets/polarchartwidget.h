#ifndef POLARCHARTWIDGET_H
#define POLARCHARTWIDGET_H

#include <QColor>
#include <QPen>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QWidget>

class PolarChartWidget : public QWidget
{
    Q_OBJECT

public:
    struct Marker
    {
        double azimuth = 0.0;
        double altitude = 0.0;
        QString label;
        QColor color = QColor(255, 255, 0);
    };

    struct ConstellationLine
    {
        double azimuth1 = 0.0;
        double altitude1 = 0.0;
        double azimuth2 = 0.0;
        double altitude2 = 0.0;
    };

    explicit PolarChartWidget(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    QString title() const;

    void setAzimuthOrigin(double degrees);
    double azimuthOrigin() const;

    void setAltitudeRange(double minAltitude, double maxAltitude);
    double minAltitude() const;
    double maxAltitude() const;

    void setAzimuthStep(double stepDegrees);
    void setAltitudeStep(double stepDegrees);
    void setAzimuthLines(const QVector<double> &azimuthLines);
    void setAltitudeLines(const QVector<double> &altitudeLines);

    void setAzimuthLabelsVisible(bool visible);
    void setAltitudeLabelsVisible(bool visible);
    void setGridPen(const QPen &pen);
    void setPlotBackgroundColor(const QColor &color);

    void addMarker(double azimuth, double altitude, const QString &label);
    void setMarkers(const QVector<Marker> &markers);
    void clearMarkers();

    void setConstellationLines(const QVector<ConstellationLine> &lines);
    void clearConstellationLines();

    void resetView();
    double zoomFactor() const;

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    struct Layout
    {
        QPointF center;
        double radius = 0.0;
        double titleHeight = 0.0;
    };

    Layout computeLayout() const;
    QPointF plotCenter(const Layout &layout) const;
    double projectedRadiusNorm(double altitude) const;
    QPointF polarToScreen(double azimuth, double altitude, const Layout &layout) const;
    void clampPan();
    void updateCursor();
    static void regenerateLines(QVector<double> &lines, double start, double end, double step, bool includeEnd);

    QString m_title;
    double m_azimuthOrigin = 90.0;
    double m_altitudeMin = 0.0;
    double m_altitudeMax = 90.0;
    double m_azimuthStep = 30.0;
    double m_altitudeStep = 30.0;
    QVector<double> m_azimuthLines{0.0, 30.0, 60.0, 90.0, 120.0, 150.0, 180.0, 210.0, 240.0, 270.0, 300.0, 330.0};
    QVector<double> m_altitudeLines{0.0, 30.0, 60.0, 90.0};
    bool m_showAzimuthLabels = true;
    bool m_showAltitudeLabels = true;
    QPen m_gridPen{QColor(255, 255, 255, 160), 1.0};
    QColor m_plotBackground{0, 66, 124};

    QVector<Marker> m_markers;
    QVector<ConstellationLine> m_constellationLines;

    double m_zoom = 1.0;
    QPointF m_pan{0.0, 0.0};
    bool m_dragging = false;
    QPointF m_dragStartPos;
    QPointF m_dragStartPan;
};

#endif // POLARCHARTWIDGET_H
