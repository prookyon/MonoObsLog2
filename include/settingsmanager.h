#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

class SettingsManager : public QObject
{
    Q_OBJECT

public:
    explicit SettingsManager(QObject *parent = nullptr);
    explicit SettingsManager(const QString &settingsFilePath, QObject *parent = nullptr);
    ~SettingsManager() override;

    bool initialize();

    static const QStringList SimbadServers;
    static QString getSettingsFilePath();
    [[nodiscard]] QString settingsFilePath() const;

    // Getters
    [[nodiscard]] int moonIlluminationWarningPercent() const;
    [[nodiscard]] int moonAngularSeparationWarningDeg() const;
    [[nodiscard]] double latitude() const;
    [[nodiscard]] double longitude() const;
    [[nodiscard]] QString databasePath() const;
    [[nodiscard]] QString style() const;
    [[nodiscard]] Qt::ColorScheme colorScheme() const;
    [[nodiscard]] QString sessionsFolderTemplate() const;
    [[nodiscard]] QString simbadServer() const;
    [[nodiscard]] QString websiteOutputDir() const;
    [[nodiscard]] bool websiteAutoOnExit() const;
    [[nodiscard]] QString websiteDeployCommand() const;
    [[nodiscard]] bool websiteAutoDeployOnExit() const;

    // Setters
    void setMoonIlluminationWarningPercent(int value);
    void setMoonAngularSeparationWarningDeg(int value);
    void setLatitude(double value);
    void setLongitude(double value);
    void setDatabasePath(const QString &value);
    void setStyle(const QString &value);
    void setColorScheme(Qt::ColorScheme value);
    void setSessionsFolderTemplate(const QString &value);
    void setSimbadServer(const QString &value);
    void setWebsiteOutputDir(const QString &value);
    void setWebsiteAutoOnExit(bool value);
    void setWebsiteDeployCommand(const QString &value);
    void setWebsiteAutoDeployOnExit(bool value);

    // Save settings to file
    bool saveSettings();

signals:
    void errorOccurred(const QString &error);
    void settingsInitialized();
    void settingsChanged();

private:
    bool loadSettings();
    bool createDefaultSettings();

    static QString getSettingsDirectoryPath();

    QString m_settingsFilePath;

    // Settings values
    int m_moonIlluminationWarningPercent;
    int m_moonAngularSeparationWarningDeg;
    double m_latitude;
    double m_longitude;
    QString m_databasePath;
    QString m_style;
    Qt::ColorScheme m_colorScheme;
    QString m_sessionsFolderTemplate;
    QString m_simbadServer;
    QString m_websiteOutputDir;
    bool m_websiteAutoOnExit;
    QString m_websiteDeployCommand;
    bool m_websiteAutoDeployOnExit;

    bool m_initialized;
};

#endif // SETTINGSMANAGER_H