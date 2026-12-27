#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui
{
    class MainWindow;
}
QT_END_NAMESPACE

class DatabaseManager;
class SettingsManager;
class QCloseEvent;
class QProgressDialog;
struct WebsiteDeployResult;
class ObjectsTab;
class SessionsTab;
class CamerasTab;
class FilterTypesTab;
class FiltersTab;
class TelescopesTab;
class ObservationsTab;
class ObjectStatsTab;
class MonthlyStatsTab;
class SkyStatsTab;
class WebsiteTab;
class SettingsTab;
class AboutTab;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString &dbPath = "observations.db", QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void initializeTabs();
    void setupConnections();
    void startExitWebsiteFlow();
    void onExitWebsiteDeployFinished(const WebsiteDeployResult &result);
    void finishExitFlowWithFailure(const QString &heading, const QString &excerpt, const QString &details);
    void closeExitProgressDialog();

private:
    Ui::MainWindow *ui;
    std::unique_ptr<DatabaseManager> m_dbManager;
    std::unique_ptr<SettingsManager> m_settingsManager;

    // Tab managers
    std::unique_ptr<ObjectsTab> m_objectsTab;
    std::unique_ptr<SessionsTab> m_sessionsTab;
    std::unique_ptr<CamerasTab> m_camerasTab;
    std::unique_ptr<FilterTypesTab> m_filterTypesTab;
    std::unique_ptr<FiltersTab> m_filtersTab;
    std::unique_ptr<TelescopesTab> m_telescopesTab;
    std::unique_ptr<ObservationsTab> m_observationsTab;
    std::unique_ptr<ObjectStatsTab> m_objectStatsTab;
    std::unique_ptr<MonthlyStatsTab> m_monthlyStatsTab;
    std::unique_ptr<SkyStatsTab> m_skyStatsTab;
    std::unique_ptr<WebsiteTab> m_websiteTab;
    std::unique_ptr<SettingsTab> m_settingsTab;
    std::unique_ptr<AboutTab> m_aboutTab;

    QProgressDialog *m_exitProgressDialog = nullptr;
    bool m_exitWebsiteFlowActive = false;
    bool m_allowExit = false;
};

#endif // MAINWINDOW_H
