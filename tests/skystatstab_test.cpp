#include "db/databasemanager.h"
#include "tabs/skystatstab.h"
#include "settingsmanager.h"
#include "skyexposurepalettes.h"
#include <QApplication>
#include <QLabel>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <iostream>
#include <stdexcept>

void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setFont(QFont("Segoe UI", 9));
    try
    {
        using namespace SkyExposurePalettes;
        require(color(0, Magma) == QColor("#000004"), "Magma dark endpoint");
        require(color(1, Magma) == QColor("#fcfdbf"), "Magma light endpoint");
        require(color(128.0 / 255, Magma) == QColor("#b73779"), "Magma middle sample");
        require(color(0, Viridis) == QColor("#440154"), "Viridis dark endpoint");
        require(color(1, Viridis) == QColor("#fde725"), "Viridis light endpoint");
        require(color(128.0 / 255, Viridis) == QColor("#21918c"), "Viridis middle sample");
        require(color(-1) == color(0) && color(2) == color(1), "Palette fractions clamp to endpoints");
        DatabaseManager manager;
        require(manager.initialize(":memory:").has_value(), "Initialize test database");
        SettingsManager settings; // Default location, without reading or writing user settings.
        SkyStatsTab tab(&manager, &settings);
        tab.initialize();
        auto *table = tab.findChild<QTableWidget *>("skyStatsTable");
        auto *status = tab.findChild<QLabel *>("statusLabel");
        auto *maximum = tab.findChild<QLabel *>("maximumLabel");
        require(table && status && maximum, "Find sky stats widgets");
        require(table->rowCount() == 12 && table->columnCount() == 12, "12 by 12 grid");
        const auto exposure = [table](int row, int col)
        {
            return table->item(row, col)->data(Qt::UserRole).toDouble();
        };
        for (int row = 0; row < 12; ++row)
            for (int col = 0; col < 12; ++col)
            {
                require(exposure(row, col) == 0, "Empty database has zero exposure");
                require(table->item(row, col)->background().color() == color(0), "Zero exposure uses palette dark endpoint");
            }

        const auto sql = [&manager](const QString &statement)
        {
            QSqlQuery query(manager.database());
            if (!query.exec(statement))
                throw std::runtime_error(query.lastError().text().toStdString());
        };
        // The fixture only needs objects and exposures, so disable unrelated foreign keys.
        sql("PRAGMA foreign_keys = OFF");
        sql("INSERT INTO objects(id, name, ra, dec) VALUES "
            "(1, 'South pole', 0, -90), (2, 'Below boundary', 1.9999, -75.0001), "
            "(3, 'On boundary', 2, -75), (4, 'North pole', 23.9999, 90), "
            "(5, 'RA wrap', 24, 0), (6, 'Missing RA', NULL, 0), "
            "(7, 'Missing Dec', 0, NULL), (8, 'Invalid Dec', 0, 91), "
            "(9, 'Invalid RA', -1, 0), (10, 'Too large RA', 25, 0), "
            "(11, 'Northern boundary', 22, 75), (12, 'Invalid text', 'bad', 0)");
        for (int id = 1; id <= 12; ++id)
            sql(QString("INSERT INTO observations(image_count, exposure_length, total_exposure, "
                        "session_id, object_id, camera_id, telescope_id, filter_id) "
                        "VALUES(1, 3600, 3600, 1, %1, 1, 1, 1)").arg(id));
        sql("INSERT INTO observations(image_count, exposure_length, total_exposure, "
            "session_id, object_id, camera_id, telescope_id, filter_id) VALUES(1, 7200, 7200, 2, 1, 1, 1, 2)");
        tab.refreshData();
        require(exposure(11, 11) == 14400, "Accumulate multiple objects, sessions and filters");
        require(exposure(10, 10) == 3600, "Exact RA and Dec boundaries");
        require(exposure(0, 0) == 7200, "Include north pole and northern boundary");
        require(exposure(5, 11) == 3600, "RA 24 wraps and equator goes in northern bin");
        require(table->item(11, 11)->background().color() == color(1), "Maximum uses palette light endpoint");
        require(table->item(0, 0)->background().color() == color(0.5), "Half exposure uses palette midpoint");
        require(table->item(10, 10)->background().color() == color(0.25), "Quarter exposure uses palette quarter point");
        const QImage legend = tab.findChild<QLabel *>("gradientLabel")->pixmap().toImage();
        require(legend.pixelColor(0, 0) == color(0) && legend.pixelColor(255, 0) == color(1), "Legend matches cell palette");
        require(maximum->text() == "4.00 h (maximum)", "Legend uses maximum cell total");
        require(status->text().contains("8.00 h") && status->text().endsWith("6."), "Total and excluded observations");
        double total = 0;
        for (int row = 0; row < 12; ++row)
            for (int col = 0; col < 12; ++col)
                total += exposure(row, col);
        require(total == 28800, "Exposure counted exactly once");

        tab.resize(1100, 650);
        tab.show();
        app.processEvents();
        require(tab.grab().save("sky-stats-test.png"), "Render sky stats preview");

        // All displayed cells, headers and tooltips must rotate together between hemispheres.
        QStringList northernHeaders;
        QStringList northernDecHeaders;
        QStringList northernTooltips;
        QList<double> northernExposures;
        QList<QColor> northernColors;
        for (int index = 0; index < 12; ++index)
        {
            northernHeaders << table->horizontalHeaderItem(index)->text();
            northernDecHeaders << table->verticalHeaderItem(index)->text();
            for (int col = 0; col < 12; ++col)
            {
                northernTooltips << table->item(index, col)->toolTip();
                northernExposures << exposure(index, col);
                northernColors << table->item(index, col)->background().color();
            }
        }
        require(northernHeaders.first() == "22–24h" && northernHeaders.last() == "0–2h", "Default RA increases right to left");
        require(northernDecHeaders.first() == "+75° to +90°", "Default north pole is up");
        require(tab.findChild<QLabel *>("raLabel")->text().startsWith("←"), "Northern RA arrow");
        settings.setLatitude(-33.9);
        tab.refreshData();
        require(table->horizontalHeaderItem(0)->text() == "0–2h", "Southern RA increases left to right");
        require(table->verticalHeaderItem(0)->text() == "-90° to -75°", "Southern south pole is up");
        require(tab.findChild<QLabel *>("raLabel")->text().endsWith("→"), "Southern RA arrow");
        for (int row = 0; row < 12; ++row)
        {
            require(table->verticalHeaderItem(row)->text() == northernDecHeaders[11 - row], "Dec headers reverse");
            require(table->horizontalHeaderItem(row)->text() == northernHeaders[11 - row], "RA headers reverse");
            for (int col = 0; col < 12; ++col)
            {
                const int index = (11 - row) * 12 + 11 - col;
                require(exposure(row, col) == northernExposures[index], "Exposure follows hemisphere orientation");
                require(table->item(row, col)->background().color() == northernColors[index], "Colors follow exposure");
                require(table->item(row, col)->toolTip() == northernTooltips[index], "Tooltips follow coordinates");
            }
        }
        require(maximum->text() == "4.00 h (maximum)", "Hemisphere does not change scale");
        require(tab.grab().save("sky-stats-south-test.png"), "Render southern sky stats preview");
        settings.setLatitude(59.4);
        tab.refreshData();
        require(exposure(11, 11) == 14400 && exposure(0, 0) == 7200, "Switch back to northern hemisphere");
        SkyStatsTab noSettingsTab(&manager);
        noSettingsTab.initialize();
        require(noSettingsTab.findChild<QTableWidget *>("skyStatsTable")->item(11, 11)->data(Qt::UserRole).toDouble() == 14400,
                "Missing settings manager uses northern orientation");

        sql("DELETE FROM observations");
        tab.refreshData();
        require(exposure(11, 11) == 0, "Refresh clears removed observations");
        require(table->item(11, 11)->background().color() == color(0), "Refresh resets color scale");
        require(maximum->text() == "0.00 h (maximum)", "Empty scale avoids division by zero");
        std::cout << "Sky Stats tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
