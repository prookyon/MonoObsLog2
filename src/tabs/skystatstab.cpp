#include "tabs/skystatstab.h"
#include "ui_skystats_tab.h"
#include "db/databasemanager.h"
#include "settingsmanager.h"

#include <QColor>
#include <QHeaderView>
#include <QImage>
#include <QPixmap>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    constexpr int RaBins = 12;
    constexpr int DecBins = 12;

    QColor exposureColor(double fraction)
    {
        // Interpolate the same color stops for both the cells and the legend.
        const std::array<QColor, 5> stops = {
            QColor(0, 0, 80), QColor(0, 100, 255), QColor(0, 220, 180),
            QColor(255, 230, 0), QColor(255, 0, 0)
        };
        const double position = std::clamp(fraction, 0.0, 1.0) * (stops.size() - 1);
        const int index = std::min(static_cast<int>(position), static_cast<int>(stops.size()) - 2);
        const double weight = position - index;
        const auto blend = [weight](int first, int second)
        {
            return static_cast<int>(std::lround(first + weight * (second - first)));
        };
        return {blend(stops[index].red(), stops[index + 1].red()),
                blend(stops[index].green(), stops[index + 1].green()),
                blend(stops[index].blue(), stops[index + 1].blue())};
    }

    QString signedDegrees(int degrees)
    {
        return (degrees > 0 ? "+" : "") + QString::number(degrees) + QChar(0x00b0);
    }
}

SkyStatsTab::SkyStatsTab(DatabaseManager *dbManager, SettingsManager *settingsManager, QWidget *parent)
    : QWidget(parent), ui(new Ui::SkyStatsTab), m_dbManager(dbManager), m_settingsManager(settingsManager)
{
    ui->setupUi(this);
    ui->skyStatsTable->setRowCount(DecBins);
    ui->skyStatsTable->setColumnCount(RaBins);
    ui->skyStatsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->skyStatsTable->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->skyStatsTable->horizontalHeader()->setMinimumSectionSize(55);
    ui->skyStatsTable->verticalHeader()->setMinimumSectionSize(25);

    QImage legend(256, 1, QImage::Format_RGB32);
    for (int x = 0; x < legend.width(); ++x)
        legend.setPixelColor(x, 0, exposureColor(x / 255.0));
    ui->gradientLabel->setPixmap(QPixmap::fromImage(legend));
}

SkyStatsTab::~SkyStatsTab()
{
    delete ui;
}

void SkyStatsTab::initialize()
{
    refreshData();
}

void SkyStatsTab::refreshData()
{
    // Missing location defaults to latitude 0, which uses the northern orientation.
    const bool southernHemisphere = m_settingsManager && m_settingsManager->latitude() < 0;
    const auto raBinForColumn = [southernHemisphere](int col)
    {
        return southernHemisphere ? col : RaBins - 1 - col;
    };
    const auto decBinForRow = [southernHemisphere](int row)
    {
        return southernHemisphere ? row : DecBins - 1 - row;
    };
    QStringList raHeaders;
    QStringList decHeaders;
    for (int col = 0; col < RaBins; ++col)
    {
        const int raBin = raBinForColumn(col);
        raHeaders << QString("%1–%2h").arg(raBin * 2).arg((raBin + 1) * 2);
    }
    for (int row = 0; row < DecBins; ++row)
    {
        const int decMinimum = -90 + decBinForRow(row) * 15;
        decHeaders << QString("%1 to %2").arg(signedDegrees(decMinimum), signedDegrees(decMinimum + 15));
    }
    ui->skyStatsTable->setHorizontalHeaderLabels(raHeaders);
    ui->skyStatsTable->setVerticalHeaderLabels(decHeaders);
    ui->raLabel->setText(southernHemisphere ? "Right ascension (hours) →" : "← Right ascension (hours)");

    std::array<std::array<double, RaBins>, DecBins> exposures{};
    QSqlQuery query(m_dbManager->database());
    if (!query.exec(R"(
        SELECT obj.ra, obj.dec, SUM(obs.total_exposure), COUNT(*)
        FROM observations obs
        INNER JOIN objects obj ON obj.id = obs.object_id
        GROUP BY obj.id, obj.ra, obj.dec
    )"))
    {
        ui->skyStatsTable->clearContents();
        ui->maximumLabel->setText("Unavailable");
        ui->statusLabel->setText(QString("Failed to query sky stats: %1").arg(query.lastError().text()));
        return;
    }

    qint64 skipped = 0;
    double totalSeconds = 0;
    while (query.next())
    {
        bool raOk = false;
        bool decOk = false;
        const double ra = query.value(0).toDouble(&raOk);
        const double dec = query.value(1).toDouble(&decOk);
        if (query.value(0).isNull() || query.value(1).isNull() || !raOk || !decOk ||
            !std::isfinite(ra) || !std::isfinite(dec) || ra < 0 || ra > 24 || dec < -90 || dec > 90)
        {
            skipped += query.value(3).toLongLong();
            continue;
        }

        // Lower edges are inclusive. RA 24h wraps to 0h; +90 belongs to the last Dec bin.
        const int raBin = ra == 24.0 ? 0 : static_cast<int>(ra / 2.0);
        const int decBin = std::min(static_cast<int>((dec + 90.0) / 15.0), DecBins - 1);
        const double seconds = std::max(0.0, query.value(2).toDouble());
        exposures[decBin][raBin] += seconds;
        totalSeconds += seconds;
    }

    double maximum = 0;
    for (const auto &row : exposures)
        maximum = std::max(maximum, *std::max_element(row.begin(), row.end()));

    for (int row = 0; row < DecBins; ++row)
    {
        for (int col = 0; col < RaBins; ++col)
        {
            const int raBin = raBinForColumn(col);
            const int decBin = decBinForRow(row);
            const int decMinimum = -90 + decBin * 15;
            const double seconds = exposures[decBin][raBin];
            const QColor color = exposureColor(maximum > 0 ? seconds / maximum : 0);
            auto *item = new QTableWidgetItem(QString::number(seconds / 3600.0, 'f', 2));
            item->setData(Qt::UserRole, seconds);
            item->setTextAlignment(Qt::AlignCenter);
            item->setBackground(color);
            const double brightness = 0.299 * color.red() + 0.587 * color.green() + 0.114 * color.blue();
            item->setForeground(brightness > 140 ? Qt::black : Qt::white);
            item->setToolTip(QString("RA: %1 to %2 h\nDec: %3 to %4\nExposure: %5 h (%6 s)")
                                 .arg(raBin * 2).arg((raBin + 1) * 2)
                                 .arg(signedDegrees(decMinimum), signedDegrees(decMinimum + 15))
                                 .arg(seconds / 3600.0, 0, 'f', 4).arg(seconds, 0, 'f', 0));
            ui->skyStatsTable->setItem(row, col, item);
        }
    }

    ui->maximumLabel->setText(QString("%1 h (maximum)").arg(maximum / 3600.0, 0, 'f', 2));
    ui->statusLabel->setText(QString("Total mapped exposure: %1 h. Observations excluded due to missing or invalid coordinates: %2.")
                               .arg(totalSeconds / 3600.0, 0, 'f', 2).arg(skipped));
}
