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

    // Tab widgets are owned by the Qt parent-child hierarchy
    ObjectsTab *m_objectsTab = nullptr;
    SessionsTab *m_sessionsTab = nullptr;
    CamerasTab *m_camerasTab = nullptr;
    FilterTypesTab *m_filterTypesTab = nullptr;
    FiltersTab *m_filtersTab = nullptr;
    TelescopesTab *m_telescopesTab = nullptr;
    ObservationsTab *m_observationsTab = nullptr;
    ObjectStatsTab *m_objectStatsTab = nullptr;
    MonthlyStatsTab *m_monthlyStatsTab = nullptr;
    SkyStatsTab *m_skyStatsTab = nullptr;
    WebsiteTab *m_websiteTab = nullptr;
    SettingsTab *m_settingsTab = nullptr;
    AboutTab *m_aboutTab = nullptr;

    // Page containers for tabs that refresh when activated
    QWidget *m_sessionsPage = nullptr;
    QWidget *m_filtersPage = nullptr;
    QWidget *m_observationsPage = nullptr;
    QWidget *m_objectStatsPage = nullptr;
    QWidget *m_monthlyStatsPage = nullptr;
    QWidget *m_skyStatsPage = nullptr;

    QProgressDialog *m_exitProgressDialog = nullptr;
    bool m_exitWebsiteFlowActive = false;
    bool m_allowExit = false;
};

#endif // MAINWINDOW_H
