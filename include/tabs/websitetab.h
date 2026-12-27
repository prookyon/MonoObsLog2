#ifndef WEBSITETAB_H
#define WEBSITETAB_H

#include <QProcess>
#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui
{
    class WebsiteTab;
}
QT_END_NAMESPACE

class DatabaseManager;
class SettingsManager;
class QProgressDialog;

struct WebsiteDeployResult
{
    bool started = false;
    bool succeeded = false;
    bool cancelled = false;
    int exitCode = 0;
    QProcess::ExitStatus exitStatus = QProcess::NormalExit;
    QString command;
    QString workingDirectory;
    QString standardOutput;
    QString standardError;
    QString errorMessage;

    [[nodiscard]] QString summary() const;
    [[nodiscard]] QString details() const;
    [[nodiscard]] QString errorExcerpt(qsizetype maxLength = 1200) const;
};

class WebsiteTab : public QWidget
{
    Q_OBJECT

public:
    explicit WebsiteTab(DatabaseManager *dbManager, SettingsManager *settingsManager, QWidget *parent = nullptr);
    ~WebsiteTab() override;

    void initialize();
    void refreshData();

    // Used by MainWindow for automatic run on exit (uses saved settings).
    [[nodiscard]] bool hasDataChanges() const;
    [[nodiscard]] bool isBusy() const;
    bool createWebsite(QString &errorMessage);
    bool startDeploy(QString &errorMessage);
    void cancelDeploy();

signals:
    void deployFinished(const WebsiteDeployResult &result);

private slots:
    void onBrowseButtonClicked();
    void onSaveButtonClicked();
    void onCreateButtonClicked();
    void onDeployButtonClicked();
    void onDeployReadyReadStdout();
    void onDeployReadyReadStderr();
    void onDeployFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onDeployErrorOccurred(QProcess::ProcessError error);

private:
    void loadSettingsToUI();
    void saveSettingsFromUI();
    bool persistSettings();
    void updateButtonStates();
    void finalizeDeploy(bool started, int exitCode, QProcess::ExitStatus exitStatus);
    void showDeployResultMessage(const WebsiteDeployResult &result);
    void closeManualProgressDialog();

    [[nodiscard]] QString bundledWebsiteDir() const;
    [[nodiscard]] QString resolvedOutputDir() const;
    [[nodiscard]] QString contentFingerprint() const;
    bool copyWebsiteFiles(const QString &sourceDir, const QString &outputDir, QString &errorMessage) const;
    bool writeWebsiteSettings(const QString &sourceDir, const QString &outputDir, QString &errorMessage) const;
    bool exportDatabase(const QString &outputDir, QString &errorMessage);
    static void showFailureDialog(QWidget *parent, const QString &title, const QString &heading,
                                  const QString &excerpt, const QString &details);

    Ui::WebsiteTab *ui;
    DatabaseManager *m_dbManager;
    SettingsManager *m_settingsManager;

    QProcess *m_deployProcess;
    QProgressDialog *m_manualProgressDialog = nullptr;
    QByteArray m_deployStdout;
    QByteArray m_deployStderr;
    QString m_deployProcessError;
    QString m_deployCommand;
    QString m_deployWorkingDir;
    bool m_deployRunning = false;
    bool m_manualDeployActive = false;
    bool m_deployCancelRequested = false;

    QString m_syncedFingerprint;
};

#endif // WEBSITETAB_H
