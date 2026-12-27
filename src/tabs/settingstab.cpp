#include "tabs/settingstab.h"
#include "ui_settings_tab.h"
#include "settingsmanager.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QStyleFactory>
#include <QstyleHints>

SettingsTab::SettingsTab(DatabaseManager *dbManager, SettingsManager *settingsManager, QWidget *parent)
    : QWidget(parent), ui(new Ui::SettingsTab), m_dbManager(dbManager), m_settingsManager(settingsManager)
{
    ui->setupUi(this);
}

SettingsTab::~SettingsTab()
{
    delete ui;
}

void SettingsTab::initialize()
{
    ui->simbadServerComboBox->addItems(SettingsManager::SimbadServers);

    // Connect Save button
    connect(ui->saveButton, &QPushButton::clicked, this, &SettingsTab::onSaveButtonClicked);
    connect(ui->switchDatabaseButton, &QPushButton::clicked, this, &SettingsTab::onSwitchDatabaseButtonClicked);

    // Initialize the tab UI and data
    refreshData();
}

void SettingsTab::refreshData()
{
    // Load settings from SettingsManager and populate UI
    loadSettingsToUI();
}

void SettingsTab::loadSettingsToUI()
{
    if (!m_settingsManager)
    {
        return;
    }

    // Load settings values into spinboxes
    ui->moonIlluminationSpinBox->setValue(m_settingsManager->moonIlluminationWarningPercent());
    ui->moonSeparationSpinBox->setValue(m_settingsManager->moonAngularSeparationWarningDeg());
    ui->latitudeSpinBox->setValue(m_settingsManager->latitude());
    ui->longitudeSpinBox->setValue(m_settingsManager->longitude());

    ui->styleComboBox->clear();
    const auto styles = QStyleFactory::keys();
    ui->styleComboBox->addItems(styles);
    const auto currentStyle = qApp->style()->objectName();
    if (const auto styleIndex = ui->styleComboBox->findText(currentStyle, Qt::MatchFixedString); styleIndex != -1)
    {
        ui->styleComboBox->setCurrentIndex(styleIndex);
    }
    connect(ui->styleComboBox, &QComboBox::currentTextChanged, this, [](const QString &style)
            { qApp->setStyle(style); });

    ui->colorSchemeComboBox->clear();
    ui->colorSchemeComboBox->addItem(QString("System Default"), QVariant::fromValue<Qt::ColorScheme>(Qt::ColorScheme::Unknown));
    ui->colorSchemeComboBox->addItem(QString("Light"), QVariant::fromValue<Qt::ColorScheme>(Qt::ColorScheme::Light));
    ui->colorSchemeComboBox->addItem(QString("Dark"), QVariant::fromValue<Qt::ColorScheme>(Qt::ColorScheme::Dark));
    const auto currentColorScheme = qApp->styleHints()->colorScheme();
    if (const auto colorSchemeIndex = ui->colorSchemeComboBox->findData(QVariant::fromValue(currentColorScheme)); colorSchemeIndex != -1)
    {
        ui->colorSchemeComboBox->setCurrentIndex(colorSchemeIndex);
    }
    connect(ui->colorSchemeComboBox, &QComboBox::currentIndexChanged, this, [this](const int index)
            {
                const auto colorScheme = ui->colorSchemeComboBox->itemData(index).value<Qt::ColorScheme>();
                qApp->styleHints()->setColorScheme(colorScheme); });

    ui->sessionsFolderEdit->setText(m_settingsManager->sessionsFolderTemplate());
    ui->simbadServerComboBox->setCurrentText(m_settingsManager->simbadServer());
    ui->databasePathEdit->setText(m_settingsManager->databasePath());
}

void SettingsTab::onSaveButtonClicked()
{
    if (!m_settingsManager)
    {
        QMessageBox::warning(this, "Error", "Settings manager not available.");
        return;
    }

    // Get values from UI controls
    const int moonIllumination = ui->moonIlluminationSpinBox->value();
    const int moonSeparation = ui->moonSeparationSpinBox->value();
    const double latitude = ui->latitudeSpinBox->value();
    const double longitude = ui->longitudeSpinBox->value();
    const QString style = ui->styleComboBox->currentText();
    const auto colorScheme = ui->colorSchemeComboBox->currentData().value<Qt::ColorScheme>();
    const QString sessionsFolderTemplate = ui->sessionsFolderEdit->text();
    const QString simbadServer = ui->simbadServerComboBox->currentText();

    // Update settings manager
    m_settingsManager->setMoonIlluminationWarningPercent(moonIllumination);
    m_settingsManager->setMoonAngularSeparationWarningDeg(moonSeparation);
    m_settingsManager->setLatitude(latitude);
    m_settingsManager->setLongitude(longitude);
    m_settingsManager->setStyle(style);
    m_settingsManager->setColorScheme(colorScheme);
    m_settingsManager->setSessionsFolderTemplate(sessionsFolderTemplate);
    m_settingsManager->setSimbadServer(simbadServer);

    // Save to file
    if (!m_settingsManager->saveSettings())
    {
        QMessageBox::warning(this, "Error", "Failed to save settings.");
    }
}

void SettingsTab::onSwitchDatabaseButtonClicked()
{
    if (!m_settingsManager)
    {
        QMessageBox::warning(this, "Error", "Settings manager not available.");
        return;
    }

    const QString currentPath = m_settingsManager->databasePath();
    const QString defaultDir = currentPath.isEmpty()
                                   ? QDir::homePath()
                                   : QFileInfo(currentPath).absolutePath();
    const QString selectedPath = QFileDialog::getSaveFileName(
        this,
        "Select or Create Database File",
        defaultDir,
        "SQLite Database (*.db);;All Files (*.*)",
        nullptr,
        QFileDialog::DontConfirmOverwrite);

    if (selectedPath.isEmpty())
    {
        return;
    }

    const QString cleanSelectedPath = QDir::cleanPath(QFileInfo(selectedPath).absoluteFilePath());
    const QString cleanCurrentPath = QDir::cleanPath(QFileInfo(currentPath).absoluteFilePath());
#ifdef Q_OS_WIN
    const bool isSameDatabase = cleanSelectedPath.compare(cleanCurrentPath, Qt::CaseInsensitive) == 0;
#else
    const bool isSameDatabase = cleanSelectedPath == cleanCurrentPath;
#endif
    if (isSameDatabase)
    {
        QMessageBox::information(this, "Switch Database", "The selected database is already in use.");
        return;
    }

    const auto choice = QMessageBox::question(
        this,
        "Switch Database",
        QString("Switch to database:\n%1\n\n"
                "The application will restart to load the selected database. "
                "Unsaved changes will be lost. Continue?").arg(cleanSelectedPath),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (choice != QMessageBox::Yes)
    {
        return;
    }

    const QString previousPath = currentPath;
    m_settingsManager->setDatabasePath(cleanSelectedPath);
    if (!m_settingsManager->saveSettings())
    {
        m_settingsManager->setDatabasePath(previousPath);
        QMessageBox::warning(this, "Switch Database", "Failed to save the database path to settings.");
        return;
    }

    if (!QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                 QCoreApplication::arguments().mid(1),
                                 QCoreApplication::applicationDirPath()))
    {
        m_settingsManager->setDatabasePath(previousPath);
        m_settingsManager->saveSettings();
        QMessageBox::critical(this, "Switch Database",
                              "Failed to restart the application. The previous database remains selected.");
        return;
    }

    QCoreApplication::quit();
}
