#include "mainwindow.h"
#include "settingsmanager.h"
#include "db/databasebackup.h"
#include <QApplication>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QDir>
#include <QStyleHints>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Set application information
    QApplication::setApplicationName("MonoObsLog");
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setOrganizationName("Prookyon");
    QApplication::setWindowIcon(QIcon(":/images/icon.ico"));

    // Initialize settings manager early to check database path
    SettingsManager settingsManager;
    if (!settingsManager.initialize())
    {
        QMessageBox::critical(nullptr, "Settings Error",
                              "Failed to initialize settings. Application cannot continue.");
        return 1;
    }

    // Check if database path is set and valid
    QString dbPath = settingsManager.databasePath();
    bool needsNewPath = false;

    if (dbPath.isEmpty())
    {
        needsNewPath = true;
    }
    else
    {
        // Check if file exists OR if parent directory exists (for new database creation)
        if (const QFileInfo fileInfo(dbPath); !fileInfo.exists() && !fileInfo.dir().exists())
        {
            QMessageBox::warning(nullptr, "Database Path Invalid",
                                 QString("The configured database path is invalid:\n%1\n\n"
                                         "Please select a valid location.")
                                     .arg(dbPath));
            needsNewPath = true;
        }
    }

    // Prompt user to select database file if needed
    if (needsNewPath)
    {
        QMessageBox::information(nullptr,"No database",
            "Looks like this is the first time you have run this program.\nPlease select where you would like to store the database.\nIf you have an existing database file then select that.",
            QMessageBox::Ok);
        const QString selectedPath = QFileDialog::getSaveFileName(
            nullptr,
            "Select or Create Database File",
            QDir::homePath() + "/MonoObsLog.db",
            "SQLite Database (*.db);;All Files (*.*)",
            nullptr, QFileDialog::DontConfirmOverwrite);

        if (selectedPath.isEmpty())
        {
            // User cancelled - cannot proceed without database
            QMessageBox::critical(nullptr, "Database Required",
                                  "A database file is required to run the application.");
            return 1;
        }

        // Save the selected path to settings
        settingsManager.setDatabasePath(selectedPath);
        if (!settingsManager.saveSettings())
        {
            QMessageBox::warning(nullptr, "Settings Warning",
                                 "Failed to save database path to settings.\n"
                                 "The path will need to be selected again next time.");
        }
        dbPath = selectedPath;
    }

    if (QFile::exists(dbPath))
    { // skip the backup when a new database file has not been created yet

        // Check and create database backup if needed
        DatabaseBackup backupManager;
        QString backupErrorMessage;
        if (!backupManager.checkAndBackupIfNeeded(dbPath, backupErrorMessage, SettingsManager::getSettingsFilePath()))
        {
            // Backup failed, but we can still continue - just warn the user
            QMessageBox::warning(nullptr, "Backup Warning",
                                 QString("Failed to create database backup:\n%1\n\n"
                                         "The application will continue, but your database may not be backed up.")
                                     .arg(backupErrorMessage));
        }
    }

    QString style = settingsManager.style();
    if (!style.isEmpty())
    {
        QApplication::setStyle(style);
    }

    auto colorScheme = settingsManager.colorScheme();
    if (colorScheme != Qt::ColorScheme::Unknown)
    {
        qApp->styleHints()->setColorScheme(colorScheme);
    }

    MainWindow window(dbPath);
    window.show();

    return QApplication::exec();
}