#include "settingsmanager.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QDebug>
#include <QStandardPaths>

const QStringList SettingsManager::SimbadServers = {
    "https://simbad.u-strasbg.fr/simbad/",
    "https://simbad.cfa.harvard.edu/simbad/",
    "https://simbad.idia.ac.za/simbad/"
};

SettingsManager::SettingsManager(QObject *parent)
    : SettingsManager(getSettingsFilePath(), parent)
{
}

SettingsManager::SettingsManager(const QString &settingsFilePath, QObject *parent)
    : QObject(parent),
      m_settingsFilePath(settingsFilePath.isEmpty() ? getSettingsFilePath() : settingsFilePath),
      m_moonIlluminationWarningPercent(75),
      m_moonAngularSeparationWarningDeg(60),
      m_latitude(0.0),
      m_longitude(0.0),
      m_databasePath(""),
      m_style(""),
      m_colorScheme(Qt::ColorScheme::Unknown),
      m_sessionsFolderTemplate(""),
      m_simbadServer(SimbadServers.first()),
      m_websiteOutputDir(""),
      m_websiteAutoOnExit(false),
      m_websiteDeployCommand(""),
      m_websiteAutoDeployOnExit(false),
      m_initialized(false)
{
}

SettingsManager::~SettingsManager()
= default;

bool SettingsManager::initialize()
{
    const QString settingsFile = m_settingsFilePath;
    const QString settingsDir = QFileInfo(settingsFile).absolutePath();

    // Check if directory exists, create if not
    if (const QDir dir; !dir.exists(settingsDir))
    {
        if (!dir.mkpath(settingsDir))
        {
            emit errorOccurred(QString("Failed to create settings directory: %1").arg(settingsDir));
            return false;
        }
        qDebug() << "Created settings directory:" << settingsDir;
    }

    // Check if settings file exists

    if (const bool fileExists = QFile::exists(settingsFile); !fileExists)
    {
        // Create default settings file
        if (!createDefaultSettings())
        {
            emit errorOccurred("Failed to create default settings file");
            return false;
        }
        qDebug() << "Created default settings file:" << settingsFile;
    }
    else
    {
        // Load existing settings
        if (!loadSettings())
        {
            emit errorOccurred("Failed to load settings file");
            return false;
        }
        qDebug() << "Loaded settings from:" << settingsFile;
    }

    m_initialized = true;
    emit settingsInitialized();
    return true;
}

QString SettingsManager::getSettingsDirectoryPath() {
    const QString homePath = QDir::homePath();
    return QDir(homePath).filePath(".MonoObsLog");
}

QString SettingsManager::getSettingsFilePath()
{
    return QDir(getSettingsDirectoryPath()).filePath("settings.json");
}

QString SettingsManager::settingsFilePath() const
{
    return m_settingsFilePath;
}

bool SettingsManager::createDefaultSettings()
{
    // Set default values
    m_moonIlluminationWarningPercent = 75;
    m_moonAngularSeparationWarningDeg = 60;
    m_latitude = 0.0;
    m_longitude = 0.0;
    m_style = "";                             // use Qt default at first
    m_colorScheme = Qt::ColorScheme::Unknown; // use Qt default at first
    m_sessionsFolderTemplate = "";
    m_simbadServer = SimbadServers.first();
    m_websiteOutputDir = "";
    m_websiteAutoOnExit = false;
    m_websiteDeployCommand = "";
    m_websiteAutoDeployOnExit = false;
    // Note: m_databasePath has no default - must be set by user

    // Create JSON object with default values
    QJsonObject jsonObj;
    jsonObj["moon_illumination_warning_percent"] = m_moonIlluminationWarningPercent;
    jsonObj["moon_angular_separation_warning_deg"] = m_moonAngularSeparationWarningDeg;
    jsonObj["latitude"] = m_latitude;
    jsonObj["longitude"] = m_longitude;
    jsonObj["style"] = m_style;
    jsonObj["color_scheme"] = static_cast<int>(m_colorScheme);
    jsonObj["sessions_folder_template"] = m_sessionsFolderTemplate;
    jsonObj["simbad_server"] = m_simbadServer;
    jsonObj["website_output_dir"] = m_websiteOutputDir;
    jsonObj["website_auto_on_exit"] = m_websiteAutoOnExit;
    jsonObj["website_deploy_command"] = m_websiteDeployCommand;
    jsonObj["website_auto_deploy_on_exit"] = m_websiteAutoDeployOnExit;
    // Do not add database_path to default settings

    // Write to file
    const QJsonDocument doc(jsonObj);
    QFile file(m_settingsFilePath);

    if (!file.open(QIODevice::WriteOnly))
    {
        qDebug() << "Failed to open settings file for writing:" << file.errorString();
        return false;
    }

    if (file.write(doc.toJson(QJsonDocument::Indented)) == -1)
    {
        qDebug() << "Failed to write settings to file:" << file.errorString();
        file.close();
        return false;
    }

    file.close();
    return true;
}

bool SettingsManager::loadSettings()
{
    QFile file(m_settingsFilePath);

    if (!file.open(QIODevice::ReadOnly))
    {
        qDebug() << "Failed to open settings file for reading:" << file.errorString();
        return false;
    }

    const QByteArray data = file.readAll();
    file.close();

    const QJsonDocument doc = QJsonDocument::fromJson(data);

    if (doc.isNull() || !doc.isObject())
    {
        qDebug() << "Invalid JSON in settings file";
        return false;
    }

    const QJsonObject jsonObj = doc.object();

    // Load values with defaults if keys are missing
    m_moonIlluminationWarningPercent = jsonObj.value("moon_illumination_warning_percent").toInt(75);
    m_moonAngularSeparationWarningDeg = jsonObj.value("moon_angular_separation_warning_deg").toInt(60);
    m_latitude = jsonObj.value("latitude").toDouble(0.0);
    m_longitude = jsonObj.value("longitude").toDouble(0.0);
    // Load database_path - no default value, empty if not present
    m_databasePath = jsonObj.value("database_path").toString("");
    m_style = jsonObj.value("style").toString("");
    m_colorScheme = static_cast<Qt::ColorScheme>(jsonObj.value("color_scheme").toInt(static_cast<int>(Qt::ColorScheme::Unknown)));
    m_sessionsFolderTemplate = jsonObj.value("sessions_folder_template").toString("");
    setSimbadServer(jsonObj.value("simbad_server").toString());
    m_websiteOutputDir = jsonObj.value("website_output_dir").toString("");
    m_websiteAutoOnExit = jsonObj.value("website_auto_on_exit").toBool(false);
    m_websiteDeployCommand = jsonObj.value("website_deploy_command").toString("");
    m_websiteAutoDeployOnExit = jsonObj.value("website_auto_deploy_on_exit").toBool(false);

    return true;
}

bool SettingsManager::saveSettings()
{
    QJsonObject jsonObj;
    jsonObj["moon_illumination_warning_percent"] = m_moonIlluminationWarningPercent;
    jsonObj["moon_angular_separation_warning_deg"] = m_moonAngularSeparationWarningDeg;
    jsonObj["latitude"] = m_latitude;
    jsonObj["longitude"] = m_longitude;
    jsonObj["database_path"] = m_databasePath;
    jsonObj["style"] = m_style;
    jsonObj["color_scheme"] = static_cast<int>(m_colorScheme);
    jsonObj["sessions_folder_template"] = m_sessionsFolderTemplate;
    jsonObj["simbad_server"] = m_simbadServer;
    jsonObj["website_output_dir"] = m_websiteOutputDir;
    jsonObj["website_auto_on_exit"] = m_websiteAutoOnExit;
    jsonObj["website_deploy_command"] = m_websiteDeployCommand;
    jsonObj["website_auto_deploy_on_exit"] = m_websiteAutoDeployOnExit;

    const QJsonDocument doc(jsonObj);
    QFile file(m_settingsFilePath);

    if (!file.open(QIODevice::WriteOnly))
    {
        qDebug() << "Failed to open settings file for writing:" << file.errorString();
        emit errorOccurred(QString("Failed to save settings: %1").arg(file.errorString()));
        return false;
    }

    if (file.write(doc.toJson(QJsonDocument::Indented)) == -1)
    {
        qDebug() << "Failed to write settings to file:" << file.errorString();
        emit errorOccurred(QString("Failed to write settings: %1").arg(file.errorString()));
        file.close();
        return false;
    }

    file.close();
    emit settingsChanged();
    return true;
}

// Getters
int SettingsManager::moonIlluminationWarningPercent() const
{
    return m_moonIlluminationWarningPercent;
}

int SettingsManager::moonAngularSeparationWarningDeg() const
{
    return m_moonAngularSeparationWarningDeg;
}

double SettingsManager::latitude() const
{
    return m_latitude;
}

double SettingsManager::longitude() const
{
    return m_longitude;
}

QString SettingsManager::databasePath() const
{
    return m_databasePath;
}

QString SettingsManager::style() const
{
    return m_style;
}

Qt::ColorScheme SettingsManager::colorScheme() const
{
    return m_colorScheme;
}

QString SettingsManager::sessionsFolderTemplate() const {
    return m_sessionsFolderTemplate;
}

QString SettingsManager::simbadServer() const
{
    return m_simbadServer;
}

QString SettingsManager::websiteOutputDir() const
{
    return m_websiteOutputDir;
}

bool SettingsManager::websiteAutoOnExit() const
{
    return m_websiteAutoOnExit;
}

QString SettingsManager::websiteDeployCommand() const
{
    return m_websiteDeployCommand;
}

bool SettingsManager::websiteAutoDeployOnExit() const
{
    return m_websiteAutoDeployOnExit;
}

// Setters
void SettingsManager::setMoonIlluminationWarningPercent(const int value)
{
    if (m_moonIlluminationWarningPercent != value)
    {
        m_moonIlluminationWarningPercent = value;
    }
}

void SettingsManager::setMoonAngularSeparationWarningDeg(const int value)
{
    if (m_moonAngularSeparationWarningDeg != value)
    {
        m_moonAngularSeparationWarningDeg = value;
    }
}

void SettingsManager::setLatitude(const double value)
{
    if (m_latitude != value)
    {
        m_latitude = value;
    }
}

void SettingsManager::setLongitude(const double value)
{
    if (m_longitude != value)
    {
        m_longitude = value;
    }
}

void SettingsManager::setDatabasePath(const QString &value)
{
    if (m_databasePath != value)
    {
        m_databasePath = value;
    }
}

void SettingsManager::setStyle(const QString &value)
{
    if (m_style != value)
    {
        m_style = value;
    }
}

void SettingsManager::setColorScheme(const Qt::ColorScheme value)
{
    if (m_colorScheme != value)
    {
        m_colorScheme = value;
    }
}

void SettingsManager::setSessionsFolderTemplate(const QString &value) {
    if (m_sessionsFolderTemplate != value) {
        m_sessionsFolderTemplate = value;
    }
}

void SettingsManager::setSimbadServer(const QString &value)
{
    m_simbadServer = SimbadServers.contains(value) ? value : SimbadServers.first();
}

void SettingsManager::setWebsiteOutputDir(const QString &value)
{
    m_websiteOutputDir = value;
}

void SettingsManager::setWebsiteAutoOnExit(const bool value)
{
    m_websiteAutoOnExit = value;
}

void SettingsManager::setWebsiteDeployCommand(const QString &value)
{
    m_websiteDeployCommand = value;
}

void SettingsManager::setWebsiteAutoDeployOnExit(const bool value)
{
    m_websiteAutoDeployOnExit = value;
}