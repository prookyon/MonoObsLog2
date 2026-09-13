#ifndef SKYSTATSTAB_H
#define SKYSTATSTAB_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui
{
    class SkyStatsTab;
}
QT_END_NAMESPACE

class DatabaseManager;
class SettingsManager;

class SkyStatsTab : public QWidget
{
    Q_OBJECT

public:
    explicit SkyStatsTab(DatabaseManager *dbManager, SettingsManager *settingsManager = nullptr, QWidget *parent = nullptr);
    ~SkyStatsTab() override;

    void initialize();
    void refreshData();

private:
    Ui::SkyStatsTab *ui;
    DatabaseManager *m_dbManager;
    SettingsManager *m_settingsManager;
};

#endif // SKYSTATSTAB_H
