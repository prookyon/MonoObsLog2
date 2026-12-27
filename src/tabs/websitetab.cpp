#include "tabs/websitetab.h"
#include "ui_website_tab.h"
#include "db/databasemanager.h"
#include "settingsmanager.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>

namespace
{
    QString copyFileOverwrite(const QString &sourcePath, const QString &destPath)
    {
        QFile sourceFile(sourcePath);
        if (!sourceFile.open(QIODevice::ReadOnly))
        {
            return QString("Failed to read %1: %2").arg(sourcePath, sourceFile.errorString());
        }
        const QByteArray data = sourceFile.readAll();
        sourceFile.close();

        QFile destFile(destPath);
        if (!destFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            return QString("Failed to write %1: %2").arg(destPath, destFile.errorString());
        }
        if (destFile.write(data) != data.size() || !destFile.flush())
        {
            const QString reason = destFile.errorString();
            destFile.close();
            return QString("Failed to write %1: %2").arg(destPath, reason);
        }
        destFile.close();
        return {};
    }

    bool copyDirectoryTree(const QString &sourceDir, const QString &destDir, QString &errorMessage)
    {
        const QDir srcDir(sourceDir);
        if (!srcDir.exists())
        {
            errorMessage = QString("Website source folder is missing: %1").arg(sourceDir);
            return false;
        }
        if (!QDir().mkpath(destDir))
        {
            errorMessage = QString("Failed to create folder: %1").arg(destDir);
            return false;
        }

        const QFileInfoList entries = srcDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &entry : entries)
        {
            const QString targetPath = QDir(destDir).filePath(entry.fileName());
            if (entry.isDir())
            {
                if (!copyDirectoryTree(entry.absoluteFilePath(), targetPath, errorMessage))
                {
                    return false;
                }
            }
            else
            {
                errorMessage = copyFileOverwrite(entry.absoluteFilePath(), targetPath);
                if (!errorMessage.isEmpty())
                {
                    return false;
                }
            }
        }
        return true;
    }
}

QString WebsiteDeployResult::summary() const
{
    if (cancelled)
    {
        return QStringLiteral("Deployment was cancelled.");
    }
    if (!started)
    {
        return QStringLiteral("Deployment command could not be started: %1").arg(errorMessage);
    }
    if (exitStatus == QProcess::CrashExit)
    {
        return QStringLiteral("Deployment command terminated unexpectedly (exit code %1).").arg(exitCode);
    }
    if (exitCode != 0)
    {
        return QStringLiteral("Deployment command failed with exit code %1.").arg(exitCode);
    }
    return QStringLiteral("Deployment command completed successfully.");
}

QString WebsiteDeployResult::details() const
{
    QStringList parts;
    parts << QStringLiteral("Command: cmd.exe /d /c %1").arg(command);
    parts << QStringLiteral("Working directory: %1").arg(workingDirectory);
    if (!errorMessage.isEmpty())
    {
        parts << QStringLiteral("Process error: %1").arg(errorMessage);
    }
    if (started)
    {
        parts << QStringLiteral("Exit code: %1 (%2)")
                     .arg(exitCode)
                     .arg(exitStatus == QProcess::NormalExit ? QStringLiteral("normal exit")
                                                            : QStringLiteral("crash/terminated"));
    }
    parts << QStringLiteral("Standard output:\n%1")
                 .arg(standardOutput.trimmed().isEmpty() ? QStringLiteral("(empty)") : standardOutput.trimmed());
    parts << QStringLiteral("Standard error:\n%1")
                 .arg(standardError.trimmed().isEmpty() ? QStringLiteral("(empty)") : standardError.trimmed());
    return parts.join(QStringLiteral("\n\n"));
}

QString WebsiteDeployResult::errorExcerpt(const qsizetype maxLength) const
{
    if (maxLength <= 0)
    {
        return {};
    }
    QString excerpt = standardError.trimmed();
    if (excerpt.isEmpty())
    {
        excerpt = standardOutput.trimmed();
    }
    if (excerpt.isEmpty())
    {
        excerpt = errorMessage.trimmed();
    }
    if (excerpt.size() > maxLength)
    {
        excerpt = excerpt.left(maxLength) + QStringLiteral("\n...");
    }
    return excerpt;
}

WebsiteTab::WebsiteTab(DatabaseManager *dbManager, SettingsManager *settingsManager, QWidget *parent)
    : QWidget(parent), ui(new Ui::WebsiteTab), m_dbManager(dbManager), m_settingsManager(settingsManager),
      m_deployProcess(new QProcess(this))
{
    ui->setupUi(this);

    connect(m_deployProcess, &QProcess::readyReadStandardOutput, this, &WebsiteTab::onDeployReadyReadStdout);
    connect(m_deployProcess, &QProcess::readyReadStandardError, this, &WebsiteTab::onDeployReadyReadStderr);
    connect(m_deployProcess, &QProcess::finished, this, &WebsiteTab::onDeployFinished);
    connect(m_deployProcess, &QProcess::errorOccurred, this, &WebsiteTab::onDeployErrorOccurred);
}

WebsiteTab::~WebsiteTab()
{
    if (m_deployProcess->state() != QProcess::NotRunning)
    {
        m_deployProcess->disconnect(this);
        m_deployProcess->kill();
        m_deployProcess->waitForFinished(3000);
    }
    delete ui;
}

void WebsiteTab::initialize()
{
    connect(ui->browseButton, &QPushButton::clicked, this, &WebsiteTab::onBrowseButtonClicked);
    connect(ui->saveButton, &QPushButton::clicked, this, &WebsiteTab::onSaveButtonClicked);
    connect(ui->createButton, &QPushButton::clicked, this, &WebsiteTab::onCreateButtonClicked);
    connect(ui->deployButton, &QPushButton::clicked, this, &WebsiteTab::onDeployButtonClicked);

    connect(ui->deployCommandEdit, &QLineEdit::textChanged, this, [this](const QString &)
            { updateButtonStates(); });
    connect(ui->autoOnExitCheckBox, &QCheckBox::toggled, this, [this](const bool checked)
            {
                ui->autoDeployCheckBox->setEnabled(checked);
            });

    loadSettingsToUI();
    m_syncedFingerprint = contentFingerprint();
}

void WebsiteTab::refreshData()
{
    loadSettingsToUI();
}

void WebsiteTab::loadSettingsToUI()
{
    if (!m_settingsManager)
    {
        return;
    }
    ui->outputDirEdit->setText(m_settingsManager->websiteOutputDir());
    ui->deployCommandEdit->setText(m_settingsManager->websiteDeployCommand());
    ui->autoOnExitCheckBox->setChecked(m_settingsManager->websiteAutoOnExit());
    ui->autoDeployCheckBox->setChecked(m_settingsManager->websiteAutoDeployOnExit());
    ui->autoDeployCheckBox->setEnabled(ui->autoOnExitCheckBox->isChecked());

    if (m_settingsManager->databasePath().isEmpty() == false && m_dbManager)
    {
        const QString defaultDir = QFileInfo(m_dbManager->database().databaseName())
                                       .dir().filePath("website");
        ui->outputDirEdit->setPlaceholderText(defaultDir);
    }

    updateButtonStates();
}

void WebsiteTab::saveSettingsFromUI()
{
    m_settingsManager->setWebsiteOutputDir(ui->outputDirEdit->text().trimmed());
    m_settingsManager->setWebsiteDeployCommand(ui->deployCommandEdit->text().trimmed());
    m_settingsManager->setWebsiteAutoOnExit(ui->autoOnExitCheckBox->isChecked());
    m_settingsManager->setWebsiteAutoDeployOnExit(ui->autoDeployCheckBox->isChecked());
}

bool WebsiteTab::persistSettings()
{
    if (!m_settingsManager)
    {
        QMessageBox::warning(this, "Website", "Settings manager not available.");
        return false;
    }
    saveSettingsFromUI();
    if (!m_settingsManager->saveSettings())
    {
        QMessageBox::warning(this, "Website", "Failed to save website settings.");
        return false;
    }
    return true;
}

void WebsiteTab::updateButtonStates()
{
    const bool busy = isBusy();
    ui->createButton->setEnabled(!busy);
    ui->deployButton->setEnabled(!busy && !ui->deployCommandEdit->text().trimmed().isEmpty());
    ui->saveButton->setEnabled(!busy);
    ui->browseButton->setEnabled(!busy);
    ui->outputDirEdit->setEnabled(!busy);
    ui->autoOnExitCheckBox->setEnabled(!busy);
    ui->autoDeployCheckBox->setEnabled(!busy && ui->autoOnExitCheckBox->isChecked());
}

bool WebsiteTab::isBusy() const
{
    return m_deployRunning;
}

QString WebsiteTab::bundledWebsiteDir() const
{
    return QDir(QCoreApplication::applicationDirPath()).filePath("website");
}

QString WebsiteTab::resolvedOutputDir() const
{
    QString dir = m_settingsManager ? m_settingsManager->websiteOutputDir().trimmed() : QString();
    if (dir.isEmpty() && m_dbManager)
    {
        dir = QFileInfo(m_dbManager->database().databaseName()).dir().filePath("website");
    }
    return QDir(dir).absolutePath();
}

QString WebsiteTab::contentFingerprint() const
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!m_dbManager || !m_dbManager->isOpen())
    {
        return QString();
    }

    // Only tables whose contents are displayed by the website. Using a content
    // hash because Qt's QSQLITE driver does not return a row for PRAGMA total_changes.
    static const QStringList tables = {
        QStringLiteral("observations"), QStringLiteral("sessions"), QStringLiteral("objects"),
        QStringLiteral("filters"), QStringLiteral("filter_types"), QStringLiteral("cameras"),
        QStringLiteral("telescopes")
    };

    for (const QString &table : tables)
    {
        QSqlQuery query(m_dbManager->database());
        if (!query.exec(QStringLiteral("SELECT * FROM %1 ORDER BY id").arg(table)))
        {
            return QString();
        }
        const int colCount = query.record().count();
        while (query.next())
        {
            for (int col = 0; col < colCount; ++col)
            {
                const QVariant value = query.value(col);
                const QByteArray chunk = value.isNull()
                                             ? QByteArray("\x00NULL\x1E")
                                             : value.toString().toUtf8() + QByteArray(1, '\x1E');
                hash.addData(chunk);
            }
            hash.addData(QByteArray(1, '\x1F'));
        }
        query.finish();
    }
    return QString::fromLatin1(hash.result().toHex());
}

bool WebsiteTab::hasDataChanges() const
{
    const QString current = contentFingerprint();
    return !current.isEmpty() && current != m_syncedFingerprint;
}

bool WebsiteTab::copyWebsiteFiles(const QString &sourceDir, const QString &outputDir, QString &errorMessage) const
{
    for (const QString &subDir : {QStringLiteral("css"), QStringLiteral("js"), QStringLiteral("vendor")})
    {
        if (!copyDirectoryTree(QDir(sourceDir).filePath(subDir), QDir(outputDir).filePath(subDir), errorMessage))
        {
            return false;
        }
    }

    for (const QString &fileName : {QStringLiteral("index.html"), QStringLiteral("favicon.svg")})
    {
        errorMessage = copyFileOverwrite(QDir(sourceDir).filePath(fileName), QDir(outputDir).filePath(fileName));
        if (!errorMessage.isEmpty())
        {
            return false;
        }
    }
    return true;
}

bool WebsiteTab::writeWebsiteSettings(const QString &sourceDir, const QString &outputDir, QString &errorMessage) const
{
    QJsonObject settingsObj;
    QFile templateFile(QDir(sourceDir).filePath("settings.json"));
    if (templateFile.open(QIODevice::ReadOnly))
    {
        const QJsonDocument doc = QJsonDocument::fromJson(templateFile.readAll());
        if (doc.isObject())
        {
            settingsObj = doc.object();
        }
        templateFile.close();
    }

    settingsObj[QStringLiteral("title")] = settingsObj.value(QStringLiteral("title")).toString(QStringLiteral("ObsLog"));
    settingsObj[QStringLiteral("database_path")] = QStringLiteral("data/observations.db");
    if (m_settingsManager)
    {
        settingsObj[QStringLiteral("moon_illumination_warning_percent")] = m_settingsManager->moonIlluminationWarningPercent();
        settingsObj[QStringLiteral("moon_angular_separation_warning_deg")] = m_settingsManager->moonAngularSeparationWarningDeg();
    }

    const QString targetPath = QDir(outputDir).filePath("settings.json");
    QFile outFile(targetPath);
    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        errorMessage = QString("Failed to write %1: %2").arg(targetPath, outFile.errorString());
        return false;
    }
    const QByteArray data = QJsonDocument(settingsObj).toJson(QJsonDocument::Indented);
    if (outFile.write(data) != data.size() || !outFile.flush())
    {
        const QString reason = outFile.errorString();
        outFile.close();
        errorMessage = QString("Failed to write %1: %2").arg(targetPath, reason);
        return false;
    }
    outFile.close();
    return true;
}

bool WebsiteTab::exportDatabase(const QString &outputDir, QString &errorMessage)
{
    if (!m_dbManager || !m_dbManager->isOpen())
    {
        errorMessage = QStringLiteral("Database is not open.");
        return false;
    }

    const QString dataDirPath = QDir(outputDir).filePath("data");
    if (!QDir().mkpath(dataDirPath))
    {
        errorMessage = QString("Failed to create folder: %1").arg(dataDirPath);
        return false;
    }

    const QString finalDbPath = QDir(dataDirPath).filePath("observations.db");
    const QString tempDbPath = QDir(dataDirPath).filePath(
        QStringLiteral("observations_tmp_%1.db").arg(QCoreApplication::applicationPid()));

    Qt::CaseSensitivity caseSensitivity =
#ifdef Q_OS_WIN
        Qt::CaseInsensitive;
#else
        Qt::CaseSensitive;
#endif
    if (QDir(finalDbPath).absolutePath().compare(QDir(m_dbManager->database().databaseName()).absolutePath(),
                                                 caseSensitivity) == 0)
    {
        errorMessage = QStringLiteral("Refusing to overwrite the live database file.");
        return false;
    }

    if (QFile::exists(tempDbPath) && !QFile::remove(tempDbPath))
    {
        errorMessage = QString("Failed to remove leftover temporary file: %1").arg(tempDbPath);
        return false;
    }

    QString sqlPath = QDir::fromNativeSeparators(tempDbPath);
    sqlPath.replace(QLatin1Char('\''), QStringLiteral("''"));

    QSqlQuery query(m_dbManager->database());
    if (!query.exec(QStringLiteral("VACUUM INTO '%1'").arg(sqlPath)))
    {
        query.finish();
        QFile::remove(tempDbPath);
        errorMessage = QString("Failed to export database snapshot: %1").arg(query.lastError().text());
        return false;
    }
    query.finish();

    if (QFile::exists(finalDbPath) && !QFile::remove(finalDbPath))
    {
        QFile::remove(tempDbPath);
        errorMessage = QString("Could not replace %1 — the file may be locked by another program.").arg(finalDbPath);
        return false;
    }
    if (!QFile::rename(tempDbPath, finalDbPath))
    {
        QFile::remove(tempDbPath);
        errorMessage = QString("Failed to move exported database into place at %1.").arg(finalDbPath);
        return false;
    }

    m_syncedFingerprint = contentFingerprint();
    return true;
}

bool WebsiteTab::createWebsite(QString &errorMessage)
{
    const QString sourceDir = QDir(bundledWebsiteDir()).absolutePath();
    const QString outputDir = resolvedOutputDir();

    if (!QFileInfo::exists(QDir(sourceDir).filePath("index.html")))
    {
        errorMessage = QString("Bundled website files were not found in %1. "
                               "Make sure the application was built or installed with the website assets.").arg(sourceDir);
        return false;
    }

    Qt::CaseSensitivity caseSensitivity =
#ifdef Q_OS_WIN
        Qt::CaseInsensitive;
#else
        Qt::CaseSensitive;
#endif
    if (sourceDir.compare(outputDir, caseSensitivity) == 0)
    {
        errorMessage = QString("Output folder cannot be the application's own website folder (%1).").arg(sourceDir);
        return false;
    }

    if (!QDir().mkpath(outputDir))
    {
        errorMessage = QString("Failed to create output folder: %1").arg(outputDir);
        return false;
    }

    if (!copyWebsiteFiles(sourceDir, outputDir, errorMessage))
    {
        return false;
    }
    if (!writeWebsiteSettings(sourceDir, outputDir, errorMessage))
    {
        return false;
    }
    if (!exportDatabase(outputDir, errorMessage))
    {
        return false;
    }

    return true;
}

bool WebsiteTab::startDeploy(QString &errorMessage)
{
    if (m_deployRunning)
    {
        errorMessage = QStringLiteral("A deployment command is already running.");
        return false;
    }

    const QString command = m_settingsManager ? m_settingsManager->websiteDeployCommand().trimmed() : QString();
    if (command.isEmpty())
    {
        errorMessage = QStringLiteral("Deployment command is empty.");
        return false;
    }

    const QString workingDir = resolvedOutputDir();
    if (!QDir(workingDir).exists())
    {
        errorMessage = QString("Output folder does not exist: %1\nRun Create first to create it.").arg(workingDir);
        return false;
    }

    m_deployCommand = command;
    m_deployWorkingDir = workingDir;
    m_deployStdout.clear();
    m_deployStderr.clear();
    m_deployProcessError.clear();
    m_deployCancelRequested = false;
    m_deployRunning = true;

    m_deployProcess->setProgram(QStringLiteral("cmd.exe"));
    m_deployProcess->setArguments(QStringList{QStringLiteral("/d"), QStringLiteral("/c"), command});
    m_deployProcess->setWorkingDirectory(workingDir);
    m_deployProcess->setProcessChannelMode(QProcess::SeparateChannels);
    m_deployProcess->start();
    return true;
}

void WebsiteTab::cancelDeploy()
{
    if (!m_deployRunning || m_deployProcess->state() == QProcess::NotRunning)
    {
        return;
    }
    m_deployCancelRequested = true;
    m_deployProcess->kill();
}

void WebsiteTab::onDeployReadyReadStdout()
{
    m_deployStdout += m_deployProcess->readAllStandardOutput();
}

void WebsiteTab::onDeployReadyReadStderr()
{
    m_deployStderr += m_deployProcess->readAllStandardError();
}

void WebsiteTab::onDeployFinished(const int exitCode, const QProcess::ExitStatus exitStatus)
{
    if (!m_deployRunning)
    {
        return;
    }
    finalizeDeploy(true, exitCode, exitStatus);
}

void WebsiteTab::onDeployErrorOccurred(const QProcess::ProcessError error)
{
    if (!m_deployRunning)
    {
        return;
    }
    m_deployProcessError = m_deployProcess->errorString();
    if (error == QProcess::FailedToStart)
    {
        // failed to start is not followed by finished()
        finalizeDeploy(false, 0, QProcess::NormalExit);
    }
}

void WebsiteTab::finalizeDeploy(const bool started, const int exitCode, const QProcess::ExitStatus exitStatus)
{
    m_deployStdout += m_deployProcess->readAllStandardOutput();
    m_deployStderr += m_deployProcess->readAllStandardError();

    WebsiteDeployResult result;
    result.started = started;
    result.cancelled = m_deployCancelRequested;
    result.exitCode = exitCode;
    result.exitStatus = exitStatus;
    result.succeeded = started && !result.cancelled && exitStatus == QProcess::NormalExit && exitCode == 0;
    result.command = m_deployCommand;
    result.workingDirectory = m_deployWorkingDir;
    result.standardOutput = QString::fromUtf8(m_deployStdout);
    result.standardError = QString::fromUtf8(m_deployStderr);
    result.errorMessage = m_deployProcessError;

    const bool wasManual = m_manualDeployActive;
    m_deployRunning = false;
    m_manualDeployActive = false;
    m_deployCancelRequested = false;
    closeManualProgressDialog();
    updateButtonStates();

    if (wasManual)
    {
        if (result.succeeded)
        {
            ui->statusLabel->setText(QString("Deployment completed successfully (%1).")
                                        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")));
        }
        else
        {
            ui->statusLabel->setText(result.cancelled ? "Deployment cancelled." : "Deployment failed.");
            if (!result.cancelled)
            {
                showDeployResultMessage(result);
            }
        }
    }

    emit deployFinished(result);
}

void WebsiteTab::showDeployResultMessage(const WebsiteDeployResult &result)
{
    showFailureDialog(this, result.succeeded ? QStringLiteral("Deployment Succeeded") : QStringLiteral("Deployment Failed"),
                      result.summary(), result.errorExcerpt(), result.details());
}

void WebsiteTab::showFailureDialog(QWidget *parent, const QString &title, const QString &heading,
                                   const QString &excerpt, const QString &details)
{
    QMessageBox box(parent);
    box.setWindowTitle(title);
    box.setIcon(QMessageBox::Critical);
    box.setText(heading);
    if (!excerpt.isEmpty())
    {
        box.setInformativeText(excerpt);
    }
    if (!details.isEmpty())
    {
        box.setDetailedText(details);
    }
    box.setStandardButtons(QMessageBox::Ok);
    box.exec();
}

void WebsiteTab::closeManualProgressDialog()
{
    if (m_manualProgressDialog)
    {
        m_manualProgressDialog->hide();
        m_manualProgressDialog->deleteLater();
        m_manualProgressDialog = nullptr;
    }
}

void WebsiteTab::onBrowseButtonClicked()
{
    QString startDir = ui->outputDirEdit->text().trimmed();
    if (startDir.isEmpty())
    {
        startDir = resolvedOutputDir();
    }
    const QString selected = QFileDialog::getExistingDirectory(this, "Select Website Output Folder", startDir);
    if (!selected.isEmpty())
    {
        ui->outputDirEdit->setText(QDir::toNativeSeparators(selected));
    }
}

void WebsiteTab::onSaveButtonClicked()
{
    if (persistSettings())
    {
        ui->statusLabel->setText("Website settings saved.");
    }
}

void WebsiteTab::onCreateButtonClicked()
{
    if (isBusy())
    {
        return;
    }
    if (!persistSettings())
    {
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString errorMessage;
    const bool ok = createWebsite(errorMessage);
    QApplication::restoreOverrideCursor();

    if (ok)
    {
        ui->statusLabel->setText(QString("Website created in %1 (%2).")
                                    .arg(QDir::toNativeSeparators(resolvedOutputDir()),
                                         QDateTime::currentDateTime().toString("HH:mm:ss")));
    }
    else
    {
        ui->statusLabel->setText("Website creation failed.");
        showFailureDialog(this, QStringLiteral("Website Creation Failed"), errorMessage, QString(), QString());
    }
}

void WebsiteTab::onDeployButtonClicked()
{
    if (isBusy())
    {
        return;
    }
    if (!persistSettings())
    {
        return;
    }

    QString errorMessage;
    if (!startDeploy(errorMessage))
    {
        WebsiteDeployResult result;
        result.command = m_settingsManager->websiteDeployCommand();
        result.workingDirectory = resolvedOutputDir();
        result.errorMessage = errorMessage;
        ui->statusLabel->setText("Deployment could not be started.");
        showDeployResultMessage(result);
        return;
    }

    m_manualDeployActive = true;
    updateButtonStates();
    ui->statusLabel->setText("Running deployment command...");

    m_manualProgressDialog = new QProgressDialog("Running deployment command...", "Cancel", 0, 0, this);
    m_manualProgressDialog->setWindowTitle("Deploy Website");
    m_manualProgressDialog->setWindowModality(Qt::ApplicationModal);
    m_manualProgressDialog->setMinimumDuration(0);
    m_manualProgressDialog->setAutoClose(false);
    m_manualProgressDialog->setAutoReset(false);
    connect(m_manualProgressDialog, &QProgressDialog::canceled, this, &WebsiteTab::cancelDeploy);
    m_manualProgressDialog->show();
}
