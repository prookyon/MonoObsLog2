#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "settingsmanager.h"
#include "db/databasemanager.h"
#include "tabs/objectstab.h"
#include "tabs/sessionstab.h"
#include "tabs/camerastab.h"
#include "tabs/filtertypestab.h"
#include "tabs/filterstab.h"
#include "tabs/telescopestab.h"
#include "tabs/observationstab.h"
#include "tabs/objectstatstab.h"
#include "tabs/monthlystatstab.h"
#include "tabs/skystatstab.h"
#include "tabs/websitetab.h"
#include "tabs/settingstab.h"
#include "tabs/abouttab.h"
#include <QCloseEvent>
#include <QCoreApplication>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(const QString &dbPath, QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow),
      m_dbManager(std::make_unique<DatabaseManager>()),
      m_settingsManager(std::make_unique<SettingsManager>())
{
    ui->setupUi(this);

    // Initialize database with the provided path
    if (const auto result = m_dbManager->initialize(dbPath); !result)
    {
        QMessageBox::critical(this, "Database Error",
                              result.error().errorMessage);

        if (result.error().severity == ErrorSeverity::Critical)
            throw std::runtime_error("Failed to initialize database. Exiting");
    }

    // Initialize settings
    if (!m_settingsManager->initialize())
    {
        QMessageBox::critical(this, "Settings Error",
                              "Failed to initialize settings. Application may not function correctly.");
    }

    // Initialize all tabs
    initializeTabs();

    // Setup connections
    setupConnections();
}

MainWindow::~MainWindow()
{
    delete ui->centralwidget;
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_allowExit)
    {
        event->accept();
        return;
    }

    if (m_exitWebsiteFlowActive)
    {
        event->ignore();
        return;
    }

    if (m_websiteTab && m_websiteTab->isBusy())
    {
        QMessageBox::information(this, "Deployment Running",
                                 "A deployment command is still running.\n"
                                 "Wait for it to finish or cancel it before exiting.");
        event->ignore();
        return;
    }

    const bool autoCreateNeeded = m_settingsManager
                                  && m_settingsManager->websiteAutoOnExit()
                                  && m_websiteTab
                                  && m_websiteTab->hasDataChanges();
    if (!autoCreateNeeded)
    {
        event->accept();
        return;
    }

    event->ignore();
    m_exitWebsiteFlowActive = true;
    startExitWebsiteFlow();
}

void MainWindow::startExitWebsiteFlow()
{
    closeExitProgressDialog();
    m_exitProgressDialog = new QProgressDialog("Creating website on exit...", QString(), 0, 0, this);
    m_exitProgressDialog->setWindowTitle("Website Export");
    m_exitProgressDialog->setCancelButton(nullptr);
    m_exitProgressDialog->setWindowModality(Qt::ApplicationModal);
    m_exitProgressDialog->setMinimumDuration(0);
    m_exitProgressDialog->setAutoClose(false);
    m_exitProgressDialog->setAutoReset(false);
    m_exitProgressDialog->show();

    // Let the progress dialog paint before running the synchronous export.
    QTimer::singleShot(0, this, [this]()
                       {
                           if (!m_exitWebsiteFlowActive)
                           {
                               return;
                           }

                           QString errorMessage;
                           if (!m_websiteTab->createWebsite(errorMessage))
                           {
                               closeExitProgressDialog();
                               finishExitFlowWithFailure(
                                   QStringLiteral("Website creation on exit failed."),
                                   errorMessage, QString());
                               return;
                           }

                           const QString command = (m_settingsManager && m_settingsManager->websiteAutoDeployOnExit())
                                                       ? m_settingsManager->websiteDeployCommand().trimmed()
                                                       : QString();
                           if (command.isEmpty())
                           {
                               closeExitProgressDialog();
                               m_exitWebsiteFlowActive = false;
                               m_allowExit = true;
                               QCoreApplication::quit();
                               return;
                           }

                           if (!m_websiteTab->startDeploy(errorMessage))
                           {
                               closeExitProgressDialog();
                               WebsiteDeployResult result;
                               result.command = command;
                               result.errorMessage = errorMessage;
                               onExitWebsiteDeployFinished(result);
                               return;
                           }

                           closeExitProgressDialog();
                           m_exitProgressDialog = new QProgressDialog("Deploying website on exit...", "Cancel", 0, 0, this);
                           m_exitProgressDialog->setWindowTitle("Deploy Website");
                           m_exitProgressDialog->setWindowModality(Qt::ApplicationModal);
                           m_exitProgressDialog->setMinimumDuration(0);
                           m_exitProgressDialog->setAutoClose(false);
                           m_exitProgressDialog->setAutoReset(false);
                           connect(m_exitProgressDialog, &QProgressDialog::canceled, m_websiteTab,
                                   &WebsiteTab::cancelDeploy);
                           m_exitProgressDialog->show();
                       });
}

void MainWindow::onExitWebsiteDeployFinished(const WebsiteDeployResult &result)
{
    if (!m_exitWebsiteFlowActive)
    {
        return;
    }

    closeExitProgressDialog();
    if (result.succeeded)
    {
        m_exitWebsiteFlowActive = false;
        m_allowExit = true;
        QCoreApplication::quit();
        return;
    }

    finishExitFlowWithFailure(result.summary(), result.errorExcerpt(), result.details());
}

void MainWindow::finishExitFlowWithFailure(const QString &heading, const QString &excerpt, const QString &details)
{
    closeExitProgressDialog();
    m_exitWebsiteFlowActive = false;

    QMessageBox box(this);
    box.setWindowTitle("Exit Website Task Failed");
    box.setIcon(QMessageBox::Warning);
    box.setText(heading);
    if (!excerpt.isEmpty())
    {
        box.setInformativeText(excerpt);
    }
    if (!details.isEmpty())
    {
        box.setDetailedText(details);
    }

    QPushButton *exitAnywayButton = box.addButton("Exit Anyway", QMessageBox::DestructiveRole);
    QPushButton *cancelButton = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancelButton);
    box.setEscapeButton(cancelButton);
    box.exec();

    if (box.clickedButton() == exitAnywayButton)
    {
        m_allowExit = true;
        QCoreApplication::quit();
    }
}

void MainWindow::closeExitProgressDialog()
{
    if (m_exitProgressDialog)
    {
        m_exitProgressDialog->hide();
        m_exitProgressDialog->deleteLater();
        m_exitProgressDialog = nullptr;
    }
}

void MainWindow::initializeTabs()
{
    // Create tab widgets and add them to tabWidget
    auto *objectsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *objectsLayout = new QVBoxLayout(objectsTabWidget);
    objectsTabWidget->setLayout(objectsLayout);
    objectsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(objectsTabWidget, "Objects");

    auto *sessionsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *sessionsLayout = new QVBoxLayout(sessionsTabWidget);
    sessionsTabWidget->setLayout(sessionsLayout);
    sessionsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(sessionsTabWidget, "Sessions");
    m_sessionsPage = sessionsTabWidget;

    auto *camerasTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *camerasLayout = new QVBoxLayout(camerasTabWidget);
    camerasTabWidget->setLayout(camerasLayout);
    camerasLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(camerasTabWidget, "Cameras");

    auto *filterTypesTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *filterTypesLayout = new QVBoxLayout(filterTypesTabWidget);
    filterTypesTabWidget->setLayout(filterTypesLayout);
    filterTypesLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(filterTypesTabWidget, "Filter Types");

    auto *filtersTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *filtersLayout = new QVBoxLayout(filtersTabWidget);
    filtersTabWidget->setLayout(filtersLayout);
    filtersLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(filtersTabWidget, "Filters");
    m_filtersPage = filtersTabWidget;

    auto *telescopesTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *telescopesLayout = new QVBoxLayout(telescopesTabWidget);
    telescopesTabWidget->setLayout(telescopesLayout);
    telescopesLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(telescopesTabWidget, "Telescopes");

    auto *observationsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *observationsLayout = new QVBoxLayout(observationsTabWidget);
    observationsTabWidget->setLayout(observationsLayout);
    observationsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(observationsTabWidget, "Observations");
    m_observationsPage = observationsTabWidget;

    auto *objectStatsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *objectStatsLayout = new QVBoxLayout(objectStatsTabWidget);
    objectStatsTabWidget->setLayout(objectStatsLayout);
    objectStatsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(objectStatsTabWidget, "Object Stats");
    m_objectStatsPage = objectStatsTabWidget;

    auto *monthlyStatsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *monthlyStatsLayout = new QVBoxLayout(monthlyStatsTabWidget);
    monthlyStatsTabWidget->setLayout(monthlyStatsLayout);
    monthlyStatsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(monthlyStatsTabWidget, "Monthly Stats");
    m_monthlyStatsPage = monthlyStatsTabWidget;

    auto *skyStatsTabWidget = new QWidget();
    auto *skyStatsLayout = new QVBoxLayout(skyStatsTabWidget);
    skyStatsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(skyStatsTabWidget, "Sky Stats");
    m_skyStatsPage = skyStatsTabWidget;

    auto *websiteTabWidget = new QWidget();
    auto *websiteLayout = new QVBoxLayout(websiteTabWidget);
    websiteLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(websiteTabWidget, "Website");

    auto *settingsTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *settingsLayout = new QVBoxLayout(settingsTabWidget);
    settingsTabWidget->setLayout(settingsLayout);
    settingsLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(settingsTabWidget, "Settings");

    auto *aboutTabWidget = new QWidget();
    // ReSharper disable once CppDFAMemoryLeak
    auto *aboutLayout = new QVBoxLayout(aboutTabWidget);
    aboutTabWidget->setLayout(aboutLayout);
    aboutLayout->setContentsMargins(0, 0, 0, 0);
    ui->tabWidget->addTab(aboutTabWidget, "About");

    // Create tab instances with the newly created widgets
    m_objectsTab = new ObjectsTab(m_dbManager.get(), m_settingsManager.get(), objectsTabWidget);
    objectsLayout->addWidget(m_objectsTab);

    m_sessionsTab = new SessionsTab(m_dbManager.get(), m_settingsManager.get(), sessionsTabWidget);
    sessionsLayout->addWidget(m_sessionsTab);

    m_camerasTab = new CamerasTab(m_dbManager.get(), camerasTabWidget);
    camerasLayout->addWidget(m_camerasTab);

    m_filterTypesTab = new FilterTypesTab(m_dbManager.get(), filterTypesTabWidget);
    filterTypesLayout->addWidget(m_filterTypesTab);

    m_filtersTab = new FiltersTab(m_dbManager.get(), filtersTabWidget);
    filtersLayout->addWidget(m_filtersTab);

    m_telescopesTab = new TelescopesTab(m_dbManager.get(), telescopesTabWidget);
    telescopesLayout->addWidget(m_telescopesTab);

    m_observationsTab = new ObservationsTab(m_dbManager.get(), m_settingsManager.get(), observationsTabWidget);
    observationsLayout->addWidget(m_observationsTab);

    m_objectStatsTab = new ObjectStatsTab(m_dbManager.get(), objectStatsTabWidget);
    objectStatsLayout->addWidget(m_objectStatsTab);

    m_monthlyStatsTab = new MonthlyStatsTab(m_dbManager.get(), monthlyStatsTabWidget);
    monthlyStatsLayout->addWidget(m_monthlyStatsTab);

    m_skyStatsTab = new SkyStatsTab(m_dbManager.get(), m_settingsManager.get(), skyStatsTabWidget);
    skyStatsLayout->addWidget(m_skyStatsTab);

    m_websiteTab = new WebsiteTab(m_dbManager.get(), m_settingsManager.get(), websiteTabWidget);
    websiteLayout->addWidget(m_websiteTab);

    m_settingsTab = new SettingsTab(m_dbManager.get(), m_settingsManager.get(), settingsTabWidget);
    settingsLayout->addWidget(m_settingsTab);

    m_aboutTab = new AboutTab(m_dbManager.get(), aboutTabWidget);
    aboutLayout->addWidget(m_aboutTab);

    // Initialize each tab
    m_objectsTab->initialize();
    m_sessionsTab->initialize();
    m_camerasTab->initialize();
    m_filterTypesTab->initialize();
    m_filtersTab->initialize();
    m_telescopesTab->initialize();
    m_observationsTab->initialize();
    m_objectStatsTab->initialize();
    m_monthlyStatsTab->initialize();
    m_skyStatsTab->initialize();
    m_websiteTab->initialize();
    m_settingsTab->initialize();
    m_aboutTab->initialize();
}

void MainWindow::setupConnections()
{
    connect(m_websiteTab, &WebsiteTab::deployFinished, this, &MainWindow::onExitWebsiteDeployFinished);

    // Connect database signals if needed
    connect(m_dbManager.get(), &DatabaseManager::errorOccurred, this, [this](const QString &error)
            { QMessageBox::warning(this, "Database Error", error); });

    // Connect tab switching to refresh data
    connect(ui->tabWidget, &QTabWidget::currentChanged, this, [this](const int index)
            {
        QWidget *currentPage = ui->tabWidget->widget(index);
        if (!currentPage)
        {
            return;
        }

        if (currentPage == m_sessionsPage && m_sessionsTab)
        {
            m_sessionsTab->refreshData();
        }
        else if (currentPage == m_filtersPage && m_filtersTab)
        {
            m_filtersTab->refreshData();
        }
        else if (currentPage == m_observationsPage && m_observationsTab)
        {
            m_observationsTab->refreshData();
        }
        else if (currentPage == m_objectStatsPage && m_objectStatsTab)
        {
            m_objectStatsTab->refreshData();
        }
        else if (currentPage == m_monthlyStatsPage && m_monthlyStatsTab)
        {
            m_monthlyStatsTab->refreshData();
        }
        else if (currentPage == m_skyStatsPage && m_skyStatsTab)
        {
            m_skyStatsTab->refreshData();
        } });
}
