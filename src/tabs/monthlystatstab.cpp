#include "tabs/monthlystatstab.h"
#include "ui_monthlystats_tab.h"
#include "db/databasemanager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QMap>
#include <QDate>
#include <QMessageBox>

MonthlyStatsTab::MonthlyStatsTab(DatabaseManager *dbManager, QWidget *parent)
    : QWidget(parent), ui(new Ui::MonthlyStatsTab), m_dbManager(dbManager)
{
    ui->setupUi(this);
}

MonthlyStatsTab::~MonthlyStatsTab()
{
    delete ui;
}

void MonthlyStatsTab::initialize()
{
    // Initialize the tab UI and data
    refreshData();
}

void MonthlyStatsTab::refreshData()
{
    // Refresh data from database and recreate the chart
    createChart();
}

void MonthlyStatsTab::createChart()
{
    ui->chartView->setTitle("Monthly Cumulative Exposure Time");
    ui->chartView->setAxisTitles("Month", "Exposure Time (hours)");
    ui->chartView->setBarColor(QColor(63, 148, 224));

    // Query database to get monthly exposure times
    QSqlQuery query(m_dbManager->database());

    const QString sql = R"(
        SELECT 
            strftime('%Y-%m', s.start_date) AS month,
            SUM(o.total_exposure) AS total_seconds
        FROM observations o
        INNER JOIN sessions s ON o.session_id = s.id
        GROUP BY month
        ORDER BY month ASC
    )";

    if (!query.exec(sql))
    {
        QMessageBox::warning(this, "Error",
                             QString("Failed to query monthly stats: %1").arg(query.lastError().text()));
        return;
    }

    // Collect data: month -> total hours
    QMap<QString, double> monthlyData;
    while (query.next())
    {
        QString month = query.value("month").toString();
        const int totalSeconds = query.value("total_seconds").toInt();
        const double totalHours = totalSeconds / 3600.0; // Convert seconds to hours
        monthlyData[month] = totalHours;
    }

    // test for extreme amount of data
    /*for (int i = 1; i < 24; i++) {
        auto month = QDateTime::currentDateTime().addMonths(i);
        auto key = month.toString("yyyy-MM");
        auto value = static_cast<double>( rand()%100) + 0.1;
        monthlyData[key] = value;
    }*/

    if (monthlyData.isEmpty())
    {
        ui->chartView->clear();
        return;
    }

    // Prepare categories (month labels) and values
    QStringList categories;
    QVector<double> values;
    for (auto it = monthlyData.constBegin(); it != monthlyData.constEnd(); ++it)
    {
        const QString& monthStr = it.key();

        // Format month as "MM/yyyy" (e.g., "01/2024")
        QDate date = QDate::fromString(monthStr + "-01", "yyyy-MM-dd");
        if (date.isValid())
        {
            categories << date.toString("MM/yyyy");
        }
        else
        {
            categories << monthStr;
        }

        values << it.value();
    }

    ui->chartView->setData(categories, values);
}