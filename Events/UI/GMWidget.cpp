/* *****************************************************************************
Copyright (c) 2016-2021, The Regents of the University of California (Regents).
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

The views and conclusions contained in the software and documentation are those
of the authors and should not be interpreted as representing official policies,
either expressed or implied, of the FreeBSD Project.

REGENTS SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
THE SOFTWARE AND ACCOMPANYING DOCUMENTATION, IF ANY, PROVIDED HEREUNDER IS
PROVIDED "AS IS". REGENTS HAS NO OBLIGATION TO PROVIDE MAINTENANCE, SUPPORT,
UPDATES, ENHANCEMENTS, OR MODIFICATIONS.

*************************************************************************** */

// Written by: Stevan Gavrilovic, Frank McKenna

#include "CSVReaderWriter.h"
#include "GMWidget.h"
#include "GmAppConfig.h"
#include "GmAppConfigWidget.h"
#include "GmCommon.h"
#include "GridNode.h"
#include "Utils/ProgramOutputDialog.h"
#include "MapViewSubWidget.h"
#include "NGAW2Converter.h"
#include "RecordSelectionWidget.h"
#include "SimCenterPreferences.h"
#include "SiteGridWidget.h"
#include "SiteScatterWidget.h"
#include "GMSiteWidget.h"
#include "GMERFWidget.h"
#include "RuptureWidget.h"
#include "SiteWidget.h"
#include "VisualizationWidget.h"
#include "WorkflowAppR2D.h"
#include "PeerNgaWest2Client.h"
#include "PeerLoginDialog.h"
#include "ZipUtils.h"
#include "QGISSiteInputWidget.h"
#include "SiteConfig.h"
#include "SiteConfigWidget.h"
#include "ScenarioSelectionWidget.h"
#include "GroundMotionModelsWidget.h"
#include "IntensityMeasure.h"
#include "ModularPython.h"
#include "GroundFailureWidget.h"


#ifdef INCLUDE_USER_PASS
#include "R2DUserPass.h"
#else
#include "SampleUserPass.h"
#endif

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGroupBox>
#include <QLineEdit>
#include <QJsonDocument>
#include <QMessageBox>
#include <QFileInfo>
#include <QList>
#include <QPlainTextEdit>
#include <QDialog>
#include <QJsonObject>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStringList>
#include <QString>
#include <QTabWidget>
#include <QScrollArea>
#include <QtGlobal>

// GIS includes
#include "SimCenterMapcanvasWidget.h"
#include "QGISVisualizationWidget.h"
#include "MapViewWindow.h"
#include <qgsmapcanvas.h>
#include <qgsvectorlayer.h>


GMWidget::GMWidget(QGISVisualizationWidget* visWidget, QWidget *parent) : SimCenterAppWidget(parent), theVisualizationWidget(visWidget)
{

    mapViewSubWidget = nullptr;
    userGrid = nullptr;

    initAppConfig();

    simulationComplete = false;

    process = new QProcess(this);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, &GMWidget::handleProcessFinished);
    connect(process, &QProcess::started, this, &GMWidget::handleProcessStarted);

    this->m_selectionconfig = new RecordSelectionConfig(this);
    this->m_selectionWidget = new RecordSelectionWidget(*this->m_selectionconfig);

    m_runButton = new QPushButton(tr("&Run Hazard Simulation"));

    // Load & Save, shown with Forecast & Run beside Close by ToolDialog (see getToolButtons)
    m_loadButton = new QPushButton(tr("Load"));
    m_saveButton = new QPushButton(tr("Save"));
    connect(m_loadButton, &QPushButton::clicked, this, &GMWidget::loadToolFile);
    connect(m_saveButton, &QPushButton::clicked, this, &GMWidget::saveToolFile);
    //m_settingButton = new QPushButton(tr("&Path Settings"));

    
    theTabWidget = new QTabWidget();

    QWidget     *mainGroup = new QWidget();
    auto *mainLayout = new QVBoxLayout(mainGroup);

    //    QLabel *generalDescriptionLabel = new QLabel("\n Steps Involved in Obtaining a Set of Motions for a Set of Sites given a Rupture: "
    //                                                 "\n --> Earthquake - specyfying source and ground motion models"
    //                                                 "\n --> Sites - specifying locations and soil conditions for sites"
    //                                                 "\n --> Selection - specifying ground motion database and intensity measure correlations between sites for selected records");

    //    mainLayout->addWidget(generalDescriptionLabel, 0, 0);

    // Create the site tab widget
    siteWidget = new GMSiteWidget(theVisualizationWidget);
    theTabWidget->addTab(siteWidget, "Sites");

    // Create the earthquake rupture forecast widget
    erfWidget = new GMERFWidget(theVisualizationWidget, m_appConfig,"Scenario");
    theTabWidget->addTab(erfWidget, "Earthquake Rupture");

//    erfWidget->processRuptureScenarioResults();

    scenarioSelectWidget = new ScenarioSelectionWidget("Generator", erfWidget);
    firstForecastTab = theTabWidget->addTab(scenarioSelectWidget, "Scenario Selection");

    groundMotionModelsWidget = new GroundMotionModelsWidget();
    theTabWidget->addTab(groundMotionModelsWidget, "Ground Motion Models");

    groundFailureWidget = new GroundFailureWidget();
    theTabWidget->addTab(groundFailureWidget, "Ground Failure Models");

    QWidget *imWidget = new QWidget();
    QVBoxLayout *imLayout=new QVBoxLayout();
    imLayout->addWidget(m_selectionWidget);
//    imLayout->addWidget(m_eventGMDir);

    // work directory, the runs create (and empty) its Input & Output folders
    QGroupBox* workDirGroupBox = new QGroupBox(tr("Work Directory"));
    QHBoxLayout* workDirLayout = new QHBoxLayout(workDirGroupBox);
    m_workDirLineEdit = new QLineEdit(m_appConfig->getWorkDirectoryPath());
    m_workDirLineEdit->setToolTip(tr("Directory the forecast and hazard simulation run in, its Input and Output folders are emptied for each forecast"));
    QPushButton* workDirButton = new QPushButton(tr("Browse"));
    workDirLayout->addWidget(m_workDirLineEdit);
    workDirLayout->addWidget(workDirButton);
    imLayout->addWidget(workDirGroupBox);

    connect(workDirButton, &QPushButton::clicked, this, [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, tr("Select Work Directory"), m_workDirLineEdit->text());
        if (!dir.isEmpty())
            this->setWorkDirectory(dir);
    });
    connect(m_workDirLineEdit, &QLineEdit::editingFinished, this, [this]() {
        this->setWorkDirectory(m_workDirLineEdit->text());
    });
    connect(m_appConfig, &GmAppConfig::workingDirectoryPathChanged, m_workDirLineEdit, &QLineEdit::setText);
    imLayout->addStretch();
    
    imWidget->setLayout(imLayout);
    theTabWidget->addTab(imWidget, "Record Selection and Run");

    // Scenario Selection and following tabs need the forecast rupture scenarios
    this->setForecastComplete(false);

    
    mainLayout->addWidget(theTabWidget);


    QScrollArea *scrollArea = new QScrollArea();
    scrollArea->setWidgetResizable(true);
    scrollArea->setLineWidth(1);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setWidget(mainGroup);
    // scrollArea->setMaximumWidth(windowWidth + 25);

    QVBoxLayout *layout = new QVBoxLayout();
    layout->addWidget(scrollArea);
    this->setLayout(layout);

    
    setupConnections();
}


GMWidget::~GMWidget()
{

}


void GMWidget::setAppConfig(void)
{
    GmAppConfigWidget* configWidget = new GmAppConfigWidget(m_appConfig, this);
    configWidget->show();
}


void GMWidget::setupConnections()
{

    //Connecting the run button
    connect(m_runButton, &QPushButton::clicked, this, &GMWidget::runHazardSimulation);


    //Connecting the run button
    connect(erfWidget->getForecastRupScenButton(), &QPushButton::clicked, this, &GMWidget::runScenarioForecast );

    // ruptures loaded, after a forecast or a load
    connect(erfWidget, &GMERFWidget::ruptureFileReady, this, [this](QString) { this->setForecastComplete(true); });

    // scenario specific needs a source & rupture before the hazard simulation can be run
    connect(scenarioSelectWidget, &ScenarioSelectionWidget::runnableChanged, this, [this]() { this->updateRunButton(); });


    connect(&peerClient, &PeerNgaWest2Client::statusUpdated, this, [this](QString statusUpdate)
            {
                this->statusMessage(statusUpdate);
        QApplication::processEvents();
            });

    //connect(m_settingButton, &QPushButton::clicked, this, &GMWidget::setAppConfig);

    // connect output director path change to EventGMDirWidget
    connect(m_appConfig, &GmAppConfig::outputDirectoryPathChanged, m_eventGMDir, &EventGMDirWidget::setEventFile);
    connect(m_appConfig, &GmAppConfig::outputDirectoryPathChanged, m_eventGMDir, &EventGMDirWidget::setMotionDir);

    connect(siteWidget->siteConfigWidget()->getSiteGridWidget(), &SiteGridWidget::selectGridOnMap, this, &GMWidget::showGISWindow);


    connect(&peerClient, &PeerNgaWest2Client::recordsDownloaded, this, [this](QString zipFile)
            {
                this->parseDownloadedRecords(zipFile);
                this->getProgressDialog()->hideProgressBar();
            });

    // record selection / download from PEER failed, the hazard simulation has ended
    connect(&peerClient, &PeerNgaWest2Client::selectionFailed, this, [this](QString message)
            {
                this->errorMessage(message);
                this->getProgressDialog()->hideProgressBar();
                this->showRunCompleteDialog(false, message);
            });

    // PEER session expired part way through the downloads: log in again and redo the batch
    connect(&peerClient, &PeerNgaWest2Client::sessionExpired, this, [this]()
            {
                PeerLoginDialog loginDialog(&peerClient, this);
                loginDialog.setWindowModality(Qt::ApplicationModal);
                if (loginDialog.exec() == QDialog::Accepted && !lastRecordsBatch.isEmpty())
                    peerClient.selectRecords(lastRecordsBatch);
                else
                {
                    this->getProgressDialog()->hideProgressBar();
                    this->showRunCompleteDialog(false, "PEER login cancelled, ground motion records not downloaded");
                }
            });

    // connect use event and ground motion dir to Hazard widget to switch
    connect(m_eventGMDir, &EventGMDirWidget::useEventFileMotionDir, this, &GMWidget::sendEventFileMotionDir);

    // connect configuration change to simulation tag updating
    connect(this, &GMWidget::configUpdated, this, &GMWidget::updateSimulationTag);

}


void GMWidget::initAppConfig()
{
    m_appConfig = new GmAppConfig(this);
    // Adding the EventGMDir widget
    this->m_eventGMDir = new EventGMDirWidget();

    //First, We will look into settings
    QSettings settings;
    m_appConfig->setWorkDirectoryPath(settings.value("WorkingDirectoryPath", "").toString());
    m_appConfig->setInputFilePath(settings.value("InputFilePath", "").toString());
    m_appConfig->setOutputFilePath(settings.value("OutputFilePath", "").toString());
    m_appConfig->setUsername(settings.value("RDBUsername", "").toString());
    m_appConfig->setPassword(settings.value("RDBPassword", "").toString());
    m_eventGMDir->setEventFile(settings.value("OutputFilePath", "").toString());
    m_eventGMDir->setMotionDir(settings.value("OutputFilePath", "").toString());

    //If path is missing, create a working directory in Applications working directory
    if(m_appConfig->getWorkDirectoryPath().isEmpty() || !QFile::exists(m_appConfig->getWorkDirectoryPath()))
    {

        QString workingDir = SimCenterPreferences::getInstance()->getLocalWorkDir();

        if(workingDir.isEmpty())
        {
            QString errorMessage = QString("Set the Local Jobs Directory location in preferences.");

            this->errorMessage(errorMessage);

            return;
        }

        QDir dirWork(workingDir);

        if (!dirWork.exists())
            if (!dirWork.mkpath(workingDir))
            {
                QString errorMessage = QString("Could not load the Working Directory: ") + workingDir
                                       + QString(". Change the Local Jobs Directory location in preferences.");

                this->errorMessage(errorMessage);

                return;
            }

        // Store data in a ground motions folder under hazard simulation
        workingDir += QDir::separator() + QString("HazardSimulation") + QDir::separator() + QString("GroundMotions");

        m_appConfig->setWorkDirectoryPath(workingDir);

    }

    if(m_appConfig->getInputDirectoryPath().isEmpty() || !QFile::exists(m_appConfig->getInputDirectoryPath()))
    {

        QString workingDir = SimCenterPreferences::getInstance()->getLocalWorkDir();

        if(workingDir.isEmpty())
        {
            QString errorMessage = QString("Set the Local Jobs Directory location in preferences.");

            this->errorMessage(errorMessage);

            return;
        }

        QDir dirWork(workingDir);

        if (!dirWork.exists())
            if (!dirWork.mkpath(workingDir))
            {
                QString errorMessage = QString("Could not load the Input File Directory: ") + workingDir
                                       + QString(". Change the Local Jobs Directory location in preferences.");

                this->errorMessage(errorMessage);

                return;
            }

        QString inputFilePath = workingDir + QDir::separator() + "HazardSimulation" +  QDir::separator() + "GroundMotions" +  QDir::separator() +  "Input";

        m_appConfig->setInputFilePath(inputFilePath);

    }

    if(m_appConfig->getOutputDirectoryPath().isEmpty() || !QFile::exists(m_appConfig->getOutputDirectoryPath()))
    {

        QString workingDir = SimCenterPreferences::getInstance()->getLocalWorkDir();

        if(workingDir.isEmpty())
        {
            QString errorMessage = QString("Set the Local Jobs Directory location in preferences.");

            this->errorMessage(errorMessage);

            return;
        }

        QDir dirWork(workingDir);

        if (!dirWork.exists())
            if (!dirWork.mkpath(workingDir))
            {
                QString errorMessage = QString("Could not load the Input File Directory: ") + workingDir
                                       + QString(". Change the Local Jobs Directory location in preferences.");

                this->errorMessage(errorMessage);

                return;
            }

        QString outputFilePath = workingDir + QDir::separator() + "HazardSimulation" +  QDir::separator() + "GroundMotions" +  QDir::separator() +  "Output";

        m_appConfig->setOutputFilePath(outputFilePath);
        eventPath = outputFilePath + QDir::separator() + "EventGrid.csv";
        motionFolder = outputFilePath;
        m_eventGMDir->setEventFile(eventPath);
        m_eventGMDir->setMotionDir(motionFolder);
    }

}


// copy the files and folders in source into dest, files already in dest with the same name are replaced, other files are left
static bool copyDirectory(const QString& source, const QString& dest)
{
    QDir sourceDir(source);
    if (!sourceDir.exists())
        return true;

    // dest inside source would copy forever
    QString sourcePath = QFileInfo(source).canonicalFilePath() + "/";
    QString destPath = QFileInfo(dest).absoluteFilePath() + "/";
    if (destPath.startsWith(sourcePath) || !QDir().mkpath(dest))
        return false;

    for (const QFileInfo& entry : sourceDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot))
    {
        QString destEntry = dest + QDir::separator() + entry.fileName();
        if (entry.isDir())
        {
            if (!copyDirectory(entry.absoluteFilePath(), destEntry))
                return false;
        }
        else
        {
            if (QFile::exists(destEntry))
                QFile::remove(destEntry);
            if (!QFile::copy(entry.absoluteFilePath(), destEntry))
                return false;
        }
    }
    return true;
}


bool GMWidget::setWorkDirectory(const QString& dir)
{
    QString currentDir = m_appConfig->getWorkDirectoryPath();
    QString workDir = QDir::cleanPath(dir.trimmed());

    if (workDir == currentDir)
        return true;

    if (hazardRunning)
    {
        this->errorMessage("Earthquake Event Generation - the work directory can not be changed while the hazard simulation is running");
        m_workDirLineEdit->setText(currentDir);
        return false;
    }

    if (workDir.isEmpty() || !QDir().mkpath(workDir))
    {
        this->errorMessage("Earthquake Event Generation - could not create the work directory " + dir);
        m_workDirLineEdit->setText(currentDir);
        return false;
    }

    QString previousInputDir = m_appConfig->getInputDirectoryPath();
    QString previousOutputDir = m_appConfig->getOutputDirectoryPath();
    QString inputDir = workDir + QDir::separator() + "Input";
    QString outputDir = workDir + QDir::separator() + "Output";

    m_appConfig->setWorkDirectoryPath(workDir);
    m_appConfig->setInputFilePath(inputDir);
    m_appConfig->setOutputFilePath(outputDir);
    eventPath = outputDir + QDir::separator() + "EventGrid.csv";
    motionFolder = outputDir;

    // the forecast results are in the previous work directory, copy them so the
    // forecast does not need to be run again
    if (forecastComplete)
    {
        bool copied = copyDirectory(previousInputDir, inputDir) && copyDirectory(previousOutputDir, outputDir);
        if (copied)
        {
            this->statusMessage("Earthquake Event Generation - forecast results copied from " + previousInputDir + " and " + previousOutputDir);
        }
        else
        {
            this->setForecastComplete(false);
            scenarioSelectWidget->clear();
            this->errorMessage("Earthquake Event Generation - could not copy the forecast results to the new work directory, run Forecast Rupture Scenarios again (or Load a saved file)");
        }
    }

    this->statusMessage("Earthquake Event Generation - work directory: " + workDir);
    return true;
}


void GMWidget::saveAppSettings(void)
{
    QSettings settings;
    settings.setValue("WorkingDirectoryPath", m_appConfig->getWorkDirectoryPath());
    settings.setValue("InputFilePath", m_appConfig->getInputDirectoryPath());
    settings.setValue("OutputFilePath", m_appConfig->getOutputDirectoryPath());
    settings.setValue("RDBUsername", m_appConfig->getUsername());
    settings.setValue("RDBPassword", m_appConfig->getPassword());
}


void GMWidget::resetAppSettings(void)
{
    QSettings settings;
    settings.setValue("WorkingDirectoryPath", "");
    settings.setValue("InputFilePath", "");
    settings.setValue("OutputFilePath", "");
    settings.setValue("RDBUsername", "");
    settings.setValue("RDBPassword","");
}


void GMWidget::showGISWindow(void)
{
    //    theVisualizationWidget->testNewMapCanvas();

    if(mapViewSubWidget == nullptr)
    {
        auto mapViewWidget = theVisualizationWidget->getMapViewWidget("Select grid on map");
        mapViewSubWidget = new MapViewWindow(mapViewWidget);

        auto mapCanvas = mapViewWidget->mapCanvas();

        userGrid = new RectangleGrid(mapCanvas);

        // Also important to get events from QGIS
        mapCanvas->setMapTool(userGrid);
        userGrid->createGrid();
        userGrid->setSiteGridConfig(siteWidget->siteConfig());
        userGrid->setVisualizationWidget(theVisualizationWidget);
    }


    mapViewSubWidget->show();
    userGrid->show();
}


bool
GMWidget::outputAppDataToJSON(QJsonObject &jsonObj) {

    emit eventTypeChangedSignal("Earthquake");

    jsonObj["Application"] = "EQSS";

    if(simulationComplete == false)
    {
        this->errorMessage("Earthquake Event Generation is not completed - please click \"Run Hazard Simulation\"");
        return false;
    }
    QJsonObject appData;
    QFileInfo theFile(eventPath);
    qDebug() << eventPath;
    if (theFile.exists()) {
        appData["eventFile"]=theFile.fileName();
        appData["eventFileDir"]=theFile.path();
    } else {
        appData["eventFile"]=eventPath; // may be valid on others computer
        appData["eventFileDir"]=QString("");
    }
    QFileInfo theDir(motionFolder);
    qDebug() << motionFolder;
    if (theDir.exists()) {
        appData["motionDir"]=theDir.absoluteFilePath();
    } else {
        appData["motionDir"]=QString("None");
    }
    jsonObj["ApplicationData"]=appData;

    return true;
}

bool GMWidget::inputAppDataFromJSON(QJsonObject &jsonObj)
{
    if (jsonObj.contains("ApplicationData")) {
        QJsonObject appData = jsonObj["ApplicationData"].toObject();

        QString fileName;
        QString pathToFile;

        if (appData.contains("eventFile"))
            fileName = appData["eventFile"].toString();
        if (appData.contains("eventFileDir"))
            pathToFile = appData["eventFileDir"].toString();
        else
            pathToFile=QDir::currentPath();

        QString fullFilePath= pathToFile + QDir::separator() + fileName;

        if (!QFileInfo::exists(fullFilePath)){
            fullFilePath = pathToFile + QDir::separator() + "input_data" + QDir::separator() + fileName;

            if (!QFile::exists(fullFilePath)) {
                this->errorMessage("GMWidget - could not find event file");
                return false;
            }
        }

        eventPath = fullFilePath;
        m_eventGMDir->setEventFile(eventPath);

        if (appData.contains("motionDir"))
            motionFolder = appData["motionDir"].toString();

        QDir motionD(motionFolder);

        if (!motionD.exists()){
            QString trialDir = QDir::currentPath() +
                               QDir::separator() + "input_data" + motionFolder;
            if (motionD.exists(trialDir)) {
                motionFolder = trialDir;
                m_eventGMDir->setMotionDir(motionFolder);
            } else {
                this->errorMessage("GMWidget - could not find motion dir" + motionFolder + " " + trialDir);
                return false;
            }
        } else {
            m_eventGMDir->setMotionDir(motionFolder);
        }

        //this->loadUserGMData();

        return true;
    }

    return false;
}

bool GMWidget::outputToJSON(QJsonObject &jsonObj)
{

    QJsonObject unitsObj;

    // Only IMs
    if (m_selectionconfig->getDatabase().size() == 0)
    {
        auto IMType = groundMotionModelsWidget->intensityMeasure()->type();
        unitsObj[IMType] = "g";
    }
    else // Time history download selected
    {
        unitsObj["TH_file"] = "g";
        unitsObj["factor"] = "scalar";
    }

    jsonObj["units"] = unitsObj;

    return true;
}


bool GMWidget::inputFromJSON(QJsonObject &/*jsonObject*/){

    return true;
}


QVector<QStringList> GMWidget::getSiteGridData(void)
{
    // the grid sites from the Sites tab grid (min, max & divisions), set when the
    // grid is drawn on the map or loaded from a tool file
    QVector<QStringList> gridData;

    QStringList headerRow = {"Station", "Latitude", "Longitude"};

    gridData.push_back(headerRow);

    auto& siteGrid = siteWidget->siteConfig()->siteGrid();
    int numLatDivisions = siteGrid.latitude().divisions();
    int numLonDivisions = siteGrid.longitude().divisions();
    double latMin = siteGrid.latitude().min();
    double lonMin = siteGrid.longitude().min();
    double latStep = (siteGrid.latitude().max() - latMin) / numLatDivisions;
    double lonStep = (siteGrid.longitude().max() - lonMin) / numLonDivisions;

    int station = 0;
    for(int i = 0; i <= numLonDivisions; ++i)
    {
        for(int j = 0; j <= numLatDivisions; ++j)
        {
            QStringList stationRow;

            // The station id
            stationRow.push_back(QString::number(station++));

            // The latitude and longitude
            stationRow.push_back(QString::number(latMin + j*latStep, 'f', 6));
            stationRow.push_back(QString::number(lonMin + i*lonStep, 'f', 6));

            gridData.push_back(stationRow);
        }
    }

    return gridData;
}


QVector<QStringList> GMWidget::getSingleLocationGridData(void)
{
    QVector<QStringList> gridData;

    QStringList headerRow = {"Station", "Latitude", "Longitude"};

    gridData.push_back(headerRow);

    QStringList stationRow;

    // The station id
    stationRow.push_back(QString::number(0));

    // The latitude and longitude
    auto longitude = siteWidget->siteConfig()->site().location().longitude();
    auto latitude = siteWidget->siteConfig()->site().location().latitude();

    stationRow.push_back(QString::number(latitude));
    stationRow.push_back(QString::number(longitude));

    gridData.push_back(stationRow);

    return gridData;
}


void GMWidget::setForecastComplete(bool complete)
{
    forecastComplete = complete;

    for (int i = firstForecastTab; i < theTabWidget->count(); ++i)
        theTabWidget->setTabEnabled(i, complete);

    this->updateRunButton();

    // don't leave the user on a tab just disabled
    if (!complete && theTabWidget->currentIndex() >= firstForecastTab)
        theTabWidget->setCurrentIndex(firstForecastTab - 1);
}


void GMWidget::updateRunButton(void)
{
    m_runButton->setEnabled(forecastComplete && !hazardRunning && scenarioSelectWidget->isRunnable());
}


void GMWidget::showRunCompleteDialog(bool success, const QString& message)
{
    // the hazard simulation (incl. any record download) has ended
    hazardRunning = false;
    this->updateRunButton();

    QMessageBox msgBox(this);
    msgBox.setWindowTitle("Earthquake Event Generation");

    if (success)
    {
        // EventGrid.csv in output dir when records downloaded, else only the IMs one
        QString outputDir = m_appConfig->getOutputDirectoryPath() + QDir::separator();
        QString eventFile = outputDir + "EventGrid.csv";
        if (!QFile::exists(eventFile))
            eventFile = outputDir + "IMs" + QDir::separator() + "EventGrid.csv";

        msgBox.setIcon(QMessageBox::Information);
        msgBox.setText("Run Hazard Simulation complete: Success");
        msgBox.setInformativeText("Event file saved: " + QDir::toNativeSeparators(eventFile));
    }
    else
    {
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setText("Run Hazard Simulation complete: Failure");
        msgBox.setInformativeText(message + "\n\nSee the program output for details.");
    }

    msgBox.exec();
}


QList<QPushButton*> GMWidget::getToolButtons(void)
{
    return {m_loadButton, m_saveButton, erfWidget->getForecastRupScenButton(), m_runButton};
}


void GMWidget::saveToolFile(void)
{
    QString fileName = QFileDialog::getSaveFileName(this, tr("Save Earthquake Event Generation File"), "", "JSON file (*.json)");
    if (fileName.isEmpty())
        return;

    QJsonObject jsonObj;
    jsonObj["Tool"] = "Earthquake Event Generation";
    jsonObj["WorkDirectory"] = m_appConfig->getWorkDirectoryPath();

    auto pathToInputDir = m_appConfig->getInputDirectoryPath() + QDir::separator();
    auto pathToOutputDir = m_appConfig->getOutputDirectoryPath() + QDir::separator();

    // Sites tab: site definition (as used in runScenarioForecast) + Vs30, Z1pt0, Z2pt5
    // for single location & grid only the definition is saved, SiteFile.csv is created
    // from it (grid on map) each time the rupture scenarios are forecast
    QJsonObject siteObj;
    if (siteWidget->siteConfig()->getType() == SiteConfig::SiteType::UserCSV)
    {
        siteObj["Type"] = "UserCSV";
        siteObj["input_file"] = siteWidget->siteConfigWidget()->getCsvSiteWidget()->getPathToComponentFile();
        siteObj["filter"] = siteWidget->siteConfigWidget()->getFilter();
    }
    else
    {
        siteWidget->siteConfig()->outputToJSON(siteObj);
    }
    siteWidget->outputToJson(siteObj);
    jsonObj["Site"] = siteObj;

    // Rupture tab + siteFile: the site model created by ScenarioForecast.py when the
    // rupture scenarios were forecast
    QJsonObject ruptureObj;
    erfWidget->outputToJSON(ruptureObj);
    // OpenQuake ERF: outputToJSON writes only the source file name, keep its full path
    QString openQuakeSourceFile = erfWidget->getOpenQuakeSourceFile();
    if (!openQuakeSourceFile.isEmpty())
        ruptureObj["openQuakeSourceFile"] = QFileInfo(openQuakeSourceFile).absoluteFilePath();
    QString pathToSiteModelFile = pathToInputDir + "SimCenterSiteModel.csv";
    if (forecastComplete && QFile::exists(pathToSiteModelFile))
        ruptureObj["siteFile"] = pathToSiteModelFile;
    jsonObj["Rupture"] = ruptureObj;

    QJsonObject scenarioObj;
    scenarioSelectWidget->outputToJSON(scenarioObj);

    // ruptures created by ScenarioForecast.py; users can copy this file elsewhere to keep it
    QString pathToRupFile = pathToOutputDir + "RupFile.geojson";
    if (forecastComplete && QFile::exists(pathToRupFile))
        scenarioObj["sourceFile"] = pathToRupFile;
    jsonObj["Scenario"] = scenarioObj;

    // same Event object as written to EQHazardConfiguration.json in runHazardSimulation
    QJsonObject eventObj;
    if (!groundMotionModelsWidget->outputToJSON(eventObj)
        || !groundFailureWidget->outputToJSON(eventObj)
        || !m_selectionWidget->outputToJSON(eventObj))
    {
        this->errorMessage("Earthquake Event Generation - file not saved, see errors above");
        return;
    }
    jsonObj["Event"] = eventObj;

    QFile file(fileName);
    if (!file.open(QFile::WriteOnly | QFile::Text))
    {
        this->errorMessage(QString("Cannot write file %1: %2").arg(fileName, file.errorString()));
        return;
    }
    file.write(QJsonDocument(jsonObj).toJson(QJsonDocument::Indented));
    file.close();

    this->statusMessage("Earthquake Event Generation - saved " + fileName);
}


void GMWidget::loadToolFile(void)
{
    QString fileName = QFileDialog::getOpenFileName(this, tr("Open Earthquake Event Generation File"), "", "JSON file (*.json)");
    if (fileName.isEmpty())
        return;

    QJsonObject jsonObj = this->loadJsonFile(fileName);
    if (jsonObj.isEmpty())
    {
        this->errorMessage("Earthquake Event Generation - could not read " + fileName);
        return;
    }

    // saveToolFile writes the tool name and an object for each section
    if (jsonObj["Tool"].toString() != "Earthquake Event Generation")
    {
        this->errorMessage("Earthquake Event Generation - " + fileName + " is not an Earthquake Event Generation file (no \"Tool\": \"Earthquake Event Generation\")");
        return;
    }
    for (const QString& section : {"Site", "Rupture", "Scenario", "Event"})
    {
        if (!jsonObj[section].isObject())
        {
            this->errorMessage("Earthquake Event Generation - " + fileName + " has no \"" + section + "\" object");
            return;
        }
    }

    // the work directory first, the forecast results are restored into it
    if (jsonObj.contains("WorkDirectory"))
    {
        if (!jsonObj["WorkDirectory"].isString() || !this->setWorkDirectory(jsonObj["WorkDirectory"].toString()))
        {
            this->errorMessage("Earthquake Event Generation - loading " + fileName + " stopped, invalid \"WorkDirectory\"");
            return;
        }
    }

    // each tab reads its part, stop at the first tab with a problem in its input
    auto inputTab = [this, &fileName](SimCenterWidget* tab, QJsonObject& tabObj, const QString& tabName) -> bool {
        if (tab->inputFromJSON(tabObj))
            return true;
        this->errorMessage("Earthquake Event Generation - loading " + fileName + " stopped, invalid input for the " + tabName + " tab");
        return false;
    };

    QJsonObject siteObj = jsonObj["Site"].toObject();
    if (!this->inputSiteFromJSON(siteObj))
    {
        this->errorMessage("Earthquake Event Generation - loading " + fileName + " stopped, invalid input for the Sites tab");
        return;
    }

    QJsonObject ruptureObj = jsonObj["Rupture"].toObject();
    if (!inputTab(erfWidget, ruptureObj, "Earthquake Rupture"))
        return;
    if (ruptureObj.contains("openQuakeSourceFile"))
    {
        // e.g. a file on another machine, leave the source file as it is
        QString openQuakeSourceFile = ruptureObj["openQuakeSourceFile"].toString();
        if (QFileInfo::exists(openQuakeSourceFile))
            erfWidget->setOpenQuakeSourceFile(openQuakeSourceFile);
        else
            this->errorMessage("Earthquake Rupture: OpenQuake source file not found, input not changed: " + openQuakeSourceFile);
    }

    QJsonObject eventObj = jsonObj["Event"].toObject();
    if (!inputTab(groundMotionModelsWidget, eventObj, "Ground Motion Models")
        || !inputTab(groundFailureWidget, eventObj, "Ground Failure")
        || !inputTab(m_selectionWidget, eventObj, "Record Selection"))
        return;

    // forecast results (site model & ruptures) back in the work dir, the scenario
    // tables are filled from them, so the scenario selection is read after this
    QJsonObject scenarioObj = jsonObj["Scenario"].toObject();
    QString loadedMsg = "Earthquake Event Generation - loaded " + fileName;
    if (this->restoreForecastResults(ruptureObj, scenarioObj))
        loadedMsg += "; forecast results restored from " + scenarioObj["sourceFile"].toString();
    else
        loadedMsg += "; no forecast results restored, run Forecast Rupture Scenarios";

    if (!inputTab(scenarioSelectWidget, scenarioObj, "Scenario Selection"))
        return;

    this->statusMessage(loadedMsg);
}


bool GMWidget::inputSiteFromJSON(QJsonObject& siteObj)
{
    // mirror of the Sites part of saveToolFile: the user CSV file & filter, or the
    // single location / grid (SiteConfig), then Vs30, Z1pt0 & Z2pt5 (GMSiteWidget)
    QString type = siteObj["Type"].toString();
    if (type == "UserCSV")
    {
        if (!siteObj["input_file"].isString() || (siteObj.contains("filter") && !siteObj["filter"].isString()))
        {
            this->errorMessage("Sites: \"UserCSV\" needs an \"input_file\" and a \"filter\" string");
            return false;
        }
        siteWidget->siteConfig()->setType(SiteConfig::SiteType::UserCSV);

        // e.g. a file on another machine, leave the site file as it is
        QString inputFile = siteObj["input_file"].toString();
        if (!QFileInfo::exists(inputFile))
        {
            this->errorMessage("Sites: site file not found, input not changed: " + inputFile);
        }
        else
        {
            QJsonObject appData;
            appData["soilGridParametersFile"] = inputFile;
            if (siteObj.contains("filter"))
                appData["filter"] = siteObj["filter"];
            QJsonObject appObj;
            appObj["ApplicationData"] = appData;
            if (!siteWidget->siteConfigWidget()->getCsvSiteWidget()->inputAppDataFromJSON(appObj))
                return false;
        }
    }
    else if (siteObj.contains("Type") && !siteWidget->siteConfig()->inputFromJSON(siteObj))
    {
        this->errorMessage("Sites: invalid site input, \"Type\" needs to be SingleLocation, Grid or UserCSV, with a latitude in [-90,90], "
                           "a longitude in [-180,180], and for a grid Min < Max and at least 1 division");
        return false;
    }

    // a loaded grid is a defined grid, the forecast creates SiteFile.csv from it
    if (type == "Grid")
        siteWidget->siteConfigWidget()->getSiteGridWidget()->setGridCreated(true);

    QString errMsg;
    if (!siteWidget->inputFromJson(siteObj, errMsg))
    {
        this->errorMessage("Sites: " + errMsg);
        return false;
    }

    return true;
}


bool GMWidget::restoreForecastResults(QJsonObject& ruptureObj, QJsonObject& scenarioObj)
{
    // saveToolFile writes the forecast result files only when a forecast was run
    QString siteModelFile = ruptureObj["siteFile"].toString();
    QString rupFile = scenarioObj["sourceFile"].toString();
    QJsonObject eqRupObj = ruptureObj["Scenario"].toObject()["EqRupture"].toObject();

    if (siteModelFile.isEmpty() || rupFile.isEmpty() || eqRupObj.isEmpty())
        return false;

    if (!QFile::exists(siteModelFile) || !QFile::exists(rupFile))
    {
        this->errorMessage("Earthquake Event Generation - the forecast result files " + siteModelFile + " and/or " + rupFile + " no longer exist");
        return false;
    }

    auto pathToInputDir = m_appConfig->getInputDirectoryPath() + QDir::separator();
    auto pathToOutputDir = m_appConfig->getOutputDirectoryPath() + QDir::separator();
    QDir().mkpath(pathToInputDir);
    QDir().mkpath(pathToOutputDir);

    // copy file to the work dir, nothing to do if it is already there
    auto copyToWorkDir = [this](const QString& source, const QString& dest) -> bool {
        if (QFileInfo(source).canonicalFilePath() == QFileInfo(dest).canonicalFilePath())
            return true;
        if (QFile::exists(dest))
            QFile::remove(dest);
        if (!QFile::copy(source, dest)) {
            this->errorMessage("Earthquake Event Generation - could not copy " + source + " to " + dest);
            return false;
        }
        return true;
    };

    if (!copyToWorkDir(siteModelFile, pathToInputDir + "SimCenterSiteModel.csv")
        || !copyToWorkDir(rupFile, pathToOutputDir + "RupFile.geojson"))
        return false;

    // EQRupture.json is written by GMERFWidget::run_button_pressed from the Rupture tab
    QFile eqRupFile(pathToOutputDir + "EQRupture.json");
    if (!eqRupFile.open(QFile::WriteOnly | QFile::Text))
    {
        this->errorMessage("Earthquake Event Generation - cannot write " + eqRupFile.fileName());
        return false;
    }
    eqRupFile.write(QJsonDocument(eqRupObj).toJson(QJsonDocument::Indented));
    eqRupFile.close();

    // show the ruptures on the map and fill the scenario selection tables
    erfWidget->processRuptureScenarioResults();

    return true;
}


QJsonObject GMWidget::loadJsonFile(const QString& filePath)
{

    // Read the JSON file
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        qDebug() << "Failed to open file: " << file.errorString();
        return QJsonObject();
    }

    // Read the contents of the file
    QByteArray jsonData = file.readAll();
    file.close();

    // Parse the JSON data
    QJsonParseError error;
    QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonData, &error);
    if (error.error != QJsonParseError::NoError)
    {
        qDebug() << "Error parsing JSON: " << error.errorString();
        return QJsonObject();
    }

    // Convert the QJsonDocument to QJsonObject
    QJsonObject jsonObject = jsonDoc.object();

    return jsonObject;
}


void GMWidget::runHazardSimulation(void)
{

    auto pathToInputDir = m_appConfig->getInputDirectoryPath() + QDir::separator();
    auto pathToOutputDir = m_appConfig->getOutputDirectoryPath() + QDir::separator();
    auto pathToWorkDir = m_appConfig->getWorkDirectoryPath() + QDir::separator();

    //TODO: Check to see if the scenario SIM ran before this!!
    // Get the previous scenario object
    auto eqRupObject = loadJsonFile(pathToOutputDir+"EQRupture.json");
    if(eqRupObject.isEmpty())
    {
        this->errorMessage("Missing the earthquake scenario rupture file. Please run rupture scenarios first");
        return;
    }

    auto pathToRupFile = pathToOutputDir + "RupFile.geojson";
    if(!QFile::exists(pathToRupFile))
    {
        this->errorMessage("Missing the earthquake ruptures (RupFile.geojson). Please run rupture scenarios first");
        return;
    }


    auto pathToSiteModelFile = pathToInputDir + "SimCenterSiteModel.csv";
    if(!QFile::exists(pathToSiteModelFile))
    {
        this->errorMessage("Missing the earthquake site model file (SimCenterSiteModel.csv). Please run rupture scenarios first");
        return;
    }


    QJsonObject configFile;

    configFile["Directory"] = pathToWorkDir;
    QJsonObject siteObj;
    siteObj["siteFile"] = pathToSiteModelFile;
    configFile["Site"] = siteObj;

    // populate the config file
    QJsonObject eventObj;

    // get the spatial correlation, IM, and GMPEs
    if (!groundMotionModelsWidget->outputToJSON(eventObj)){
        return;
    }

    if(!groundFailureWidget->outputToJSON(eventObj)){
        return;
    }

    // Get the database, scaling, and number of events per site
    if (!m_selectionWidget->outputToJSON(eventObj)){
        return;
    }

    // Some hardcoded things
    eventObj["SaveIM"]=true;
    eventObj["OutputFormat"]="SimCenterEvent";


    // kz: only contact PEER NGA when the databse is set to "NGA West"
    // PEER's site (Cloudflare protected) needs a browser login; the dialog hands the session
    // to peerClient (and auto-fills if Events/UI/PeerMasterLogin.h exists at build time)
    if(this->m_selectionconfig->getDatabase().compare("NGAWest2")==0) {
        if(!peerClient.loggedIn()) {
            PeerLoginDialog loginDialog(&peerClient, this);
            loginDialog.setWindowModality(Qt::ApplicationModal);
            if(loginDialog.exec() != QDialog::Accepted) {
                this->errorMessage("Hazard simulation not run: a PEER NGA West 2 login is needed to download the ground motions");
                return;
            }
        }
//        eventObj["Database"] = "NGAWest2";
    }

    configFile["Event"]=eventObj;

    // Get the scenario object
    QJsonObject scenarioObj;
    scenarioSelectWidget->outputToJSON(scenarioObj);

    // Add the eq rupture object to the scenario file
    scenarioObj["EqRupture"] = eqRupObject;
    scenarioObj["sourceFile"] = pathToRupFile;
    scenarioObj["Type"] = "Earthquake";

    configFile["Scenario"]=scenarioObj;

    // Assemble the path to the config file
    QString pathToConfigFile = pathToInputDir + QDir::separator() + "EQHazardConfiguration.json";

    QFile file(pathToConfigFile);

    QString strFromObj = QJsonDocument(configFile).toJson(QJsonDocument::Indented);

    if(!file.open(QIODevice::WriteOnly))
    {
        file.close();
    }
    else
    {
        QTextStream out(&file); out << strFromObj;
        file.close();
    }

    QString scriptPath = SimCenterPreferences::getInstance()->getAppDir() + QDir::separator()
                         + "applications" + QDir::separator() + "performRegionalEventSimulation" + QDir::separator()
                         + "regionalGroundMotion" + QDir::separator() + "HazardSimulationEQ.py";


    QStringList scriptArgs;
    scriptArgs << QString("--hazard_config")  << pathToConfigFile;

    std::unique_ptr<ModularPython> thePy = std::make_unique<ModularPython>(pathToOutputDir);

    connect(thePy.get(),SIGNAL(runComplete()),this,SLOT(handleProcessFinished()));

    this->handleProcessStarted();
    thePy->run(scriptPath,scriptArgs);

    disconnect(thePy.get(),SIGNAL(runComplete()),this,SLOT(handleProcessFinished()));

    /***
        // Here you need the file "PEERUserPass.h", it is not included in the repo. Set your own username and password below.
        QString userName = getPEERUserName();
        QString password = getPEERPassWord();

        peerClient.signIn(userName, password);
        ***/

//    simulationComplete = false;

//    QString pathToGMFilesDirectory = m_appConfig->getOutputDirectoryPath() + QDir::separator();

//    // Remove old csv files in the output folder
//    const QFileInfo existingFilesInfo(pathToGMFilesDirectory);

//    // Get the existing files in the folder to see if we already have the record
//    QStringList acceptableFileExtensions = {"*.csv"};
//    QStringList existingCSVFiles = existingFilesInfo.dir().entryList(acceptableFileExtensions, QDir::Files);

//    // Remove the csv files - in case we have less sites that previous and they are not overwritten
//    for(auto&& it : existingCSVFiles)
//    {
//        QFile file(pathToGMFilesDirectory + it);
//        file.remove();
//    }

//    // Clean out any existing input files
//    auto pathToInputDir = m_appConfig->getInputDirectoryPath() + QDir::separator();

//    QStringList nameFilters = {"SiteFile.csv","OpenQuakeSiteModel.csv","sites_oq.csv","EQHazardConfiguration.json","oq_job.ini","rupture_model_example.xml"};

//    QDir dir(pathToInputDir);
//    dir.setNameFilters(nameFilters);
//    dir.setFilter(QDir::Files);
//    foreach(QString dirFile, dir.entryList())
//    {
//        dir.remove(dirFile);
//    }

//    // Remove the grid from the visualization screen
//    if(userGrid)
//        userGrid->hide();

//    // First check if the settings are valid
//    QString err;
//    if(!m_appConfig->validate(err))
//    {
//        this->errorMessage(err);
//        return;
//    }

//    //int maxID = siteWidget->siteConfig()->siteGrid().getNumSites() - 1;
//    int minID = 0;
//    int maxID = 1;
//    if(siteWidget->siteConfig()->getType() == SiteConfig::SiteType::Grid)
//    {
//        maxID = siteWidget->siteConfig()->siteGrid().getNumSites() - 1;
//    }
//    else if(siteWidget->siteConfig()->getType() == SiteConfig::SiteType::Scatter)
//    {
//        minID = siteWidget->siteConfigWidget()->getSiteScatterWidget()->getMinID();
//        maxID = siteWidget->siteConfigWidget()->getSiteScatterWidget()->getMaxID();
//    }
//    else if(siteWidget->siteConfig()->getType() == SiteConfig::SiteType::UserCSV)
//    {
//        QString filterIDs = siteWidget->siteConfigWidget()->getCsvSiteWidget()->getFilterString();
//        if (filterIDs.isEmpty())
//        {
//            this->statusMessage("Warning: no filters defined - will load all sites.");
//            siteWidget->siteConfigWidget()->getCsvSiteWidget()->selectAllComponents();
//            filterIDs = siteWidget->siteConfigWidget()->getCsvSiteWidget()->getFilterString();
//        }
//        QStringList IDs = filterIDs.split(QRegExp(",|-"), QString::SkipEmptyParts);
//        qDebug() << IDs;
//        int tmpMin = 10000000;
//        int tmpMax = 0;
//        for (int i = 0; i < IDs.size(); i++) {
//            if (IDs[i].toInt() > tmpMax)
//                tmpMax = IDs[i].toInt();
//            if (IDs[i].toInt() < tmpMin)
//                tmpMin = IDs[i].toInt();
//        }
//        minID = tmpMin;
//        maxID = tmpMax;
//    }

//    //    maxID = 5;


//    QJsonObject siteObj;
//    siteObj.insert("Type", "From_CSV");
//    siteObj.insert("input_file", "SiteFile.csv");
//    siteObj.insert("min_ID", minID);
//    siteObj.insert("max_ID", maxID);
//    // add an output_file field for preparing OpenQuake site model
//    siteObj.insert("output_file", "OpenQuakeSiteModel.csv");





//    // Get the GMPE Json object
//    QJsonObject GMPEobj;
//    //    qDebug() << QString(erfWidget->ruptureWidget()->getWidgetType());
//    //    if (erfWidget->ruptureWidget()->getWidgetType().compare("OpenQuake Classical")==0 || erfWidget->ruptureWidget()->getWidgetType().compare("OpenQuake User-Specified")==0)
//    //    {
//    //        GMPEobj.insert("Type", "LogicTree");
//    //        GMPEobj.insert("Parameters", erfWidget->ruptureWidget()->getGMPELogicTree());
//    //    }
//    //    else
//    //    {
//    //        m_gmpe->outputToJSON(GMPEobj);
//    //    }





//    auto numGM =  m_selectionWidget->getNumberOfGMPerSite();

//    if(numGM == -1)
//    {
//        QString err = "Error in getting the number of ground motions at a site";
//        this->errorMessage(err);
//        return;
//    }

//    QJsonObject eventObj;
//    eventObj.insert("NumberPerSite", numGM);
//    eventObj.insert("GMPE", GMPEobj);
//    eventObj.insert("SaveIM", true);
//    eventObj.insert("Database",  m_selectionconfig->getDatabase());
//    eventObj.insert("OutputFormat", "SimCenterEvent");

//    QJsonObject configFile;
//    configFile.insert("Site",siteObj);
//    erfWidget->outputToJSON(configFile);
//    configFile.insert("Event",eventObj);
//    configFile.insert("Directory",m_appConfig->getJson());

//    // Get the type of site definition, i.e., single or grid


//    QString strFromObj = QJsonDocument(configFile).toJson(QJsonDocument::Indented);

//    // Hazard sim
//    QString pathToConfigFile = pathToInputDir + QDir::separator() + "EQHazardConfiguration.json";

//    QFile file(pathToConfigFile);

//    if(!file.open(QIODevice::WriteOnly))
//    {
//        file.close();
//    }
//    else
//    {
//        QTextStream out(&file); out << strFromObj;
//        file.close();
//    }

//    auto pythonPath = SimCenterPreferences::getInstance()->getPython();

//    // TODO: make this a relative link once we figure out the folder structure
//    // auto pathToHazardSimScript = "/Users/steve/Desktop/SimCenter/HazardSimulation/HazardSimulation.py";
//    // auto pathToHazardSimScript = "/Users/fmckenna/release/HazardSimulation/HazardSimulation.py";
//    QString pathToHazardSimScript = SimCenterPreferences::getInstance()->getAppDir() + QDir::separator()
//                                    + "applications" + QDir::separator() + "performRegionalEventSimulation" + QDir::separator()
//                                    + "regionalGroundMotion" + QDir::separator() + "HazardSimulation.py";

//    QFileInfo hazardFileInfo(pathToHazardSimScript);
//    if (!hazardFileInfo.exists()) {
//        QString errorMessage = QString("ERROR - hazardApp does not exist") + pathToHazardSimScript;
//        this->errorMessage(errorMessage);
//        qDebug() << errorMessage;
//        return;
//    }
//    QStringList args = {pathToHazardSimScript,"--hazard_config",pathToConfigFile};

//    qDebug()<<"Hazard Simulation Command:"<<args[0]<<" "<<args[1]<<" "<<args[2];

//    this->getProgressDialog()->showProgressBar();

//    process->start(pythonPath, args);
//    //process->waitForStarted();
//    process->waitForFinished();
}


void GMWidget::handleProcessFinished()
{
//    if(exitStatus == QProcess::ExitStatus::CrashExit)
//    {
//        QString errText("Error, the process running the hazard simulation script crashed");
//        this->errorMessage(errText);
//        this->getProgressDialog()->hideProgressBar();

//        return;
//    }

//    if(exitCode != 0)
//    {
//        QString errText("An error occurred in the Hazard Simulation script, the exit code is " + QString::number(exitCode));
//        this->errorMessage(errText);
//        this->getProgressDialog()->hideProgressBar();

//        return;
//    }

    // Checking if the ground motion selection is requested by the user
    if (m_selectionconfig->getDatabase().size() == 0)
    {
        // ground motion selection is not requested -> completed the job
        simulationComplete = true;
        // Saving the event grid path
        auto eventGridFile = m_appConfig->getOutputDirectoryPath() + QDir::separator() + QString("EventGrid.csv");
        emit outputDirectoryPathChanged(m_appConfig->getOutputDirectoryPath(), eventGridFile);

        // Load the results
        QString errMsg;
        auto res = this->processDownloadedRecords(errMsg);
        if(res != 0)
        {
            this->errorMessage("Failed to process event grid file with the following error: " + errMsg);
        }
        else
        {
            this->statusMessage("The folder containing the results: "+m_appConfig->getOutputDirectoryPath() + "\n");
            this->statusMessage("Earthquake hazard simulation complete.\n");
        }

        this->getProgressDialog()->hideProgressBar();

        this->showRunCompleteDialog(res == 0, errMsg);

        return;
    }

    this->statusMessage("Contacting PEER server to download ground motion records.");

    QApplication::processEvents();

    numDownloaded = 0;
    downloadComplete = false;
    recordsListToDownload.clear();
    NGA2Results = QJsonObject();

    auto res = this->downloadRecords();

    if(res != 0)
    {
        QString errText("Error downloading the ground motion records");
        this->errorMessage(errText);
        this->getProgressDialog()->hideProgressBar();
        this->showRunCompleteDialog(false, errText);
    }

}


void GMWidget::handleProcessStarted(void)
{
    this->statusMessage("Running script in the background");
    hazardRunning = true;
    this->updateRunButton();
}

void GMWidget::clear(){
    this->setForecastComplete(false);
    siteWidget->clear();
    erfWidget->clear();
    scenarioSelectWidget->clear();
}


int GMWidget::downloadRecords(void)
{
    QString pathToGMFilesDirectory = m_appConfig->getOutputDirectoryPath() + QDir::separator();

    // read file of selected record and create a list containing records to download
    recordsListToDownload.clear();

    QStringList recordsToDownload;

    QString recordsListFilename = QString(pathToGMFilesDirectory + QString("RSN.csv"));
    QFile theRecordsListFile = QFile(recordsListFilename);

    if (!theRecordsListFile.exists())
    {
        QString errorMessage = QString("GMWidget::Record selection failed, no file ") +  recordsListFilename + QString(" exists");
        this->errorMessage(errorMessage);
        return -1;
    }

    if (theRecordsListFile.open(QIODevice::ReadOnly))
    {
        //file opened successfully, parse csv file for records
        while (!theRecordsListFile.atEnd())
        {
            QByteArray line = theRecordsListFile.readLine();
            foreach (const QByteArray &item, line.split(','))
            {
                recordsToDownload.append(QString::fromLocal8Bit(item).trimmed()); // Assuming local 8-bit.
            }
        }
    }

    theRecordsListFile.close();

    qDebug()<<QString::number(recordsListToDownload.empty());

    // Check if any of the records exist, do not need to download them again
    const QFileInfo existingFilesInfo(pathToGMFilesDirectory);

    // Get the existing files in the folder to see if we already have the record
    QStringList acceptableFileExtensions = {"*.json"};
    QStringList existingFiles = existingFilesInfo.dir().entryList(acceptableFileExtensions, QDir::Files);

    if(!existingFiles.empty())
    {
        for(auto&& it : recordsToDownload)
        {
            auto fileToCheck = "RSN" + it + ".json";
            if(!existingFiles.contains(fileToCheck))
                recordsListToDownload.append(it);
        }
    }
    else
    {
        recordsListToDownload = recordsToDownload;
    }


    qDebug()<<QString::number(recordsListToDownload.isEmpty());
    qDebug()<<QString::number(recordsListToDownload.empty());
    if (!recordsListToDownload.isEmpty())
    {
        this->downloadRecordBatch();
    }

    return 0;
}


void GMWidget::downloadRecordBatch(void)
{
    if(recordsListToDownload.empty())
        return;

    auto maxBatchSize = 100;

    if(recordsListToDownload.size() < maxBatchSize)
    {
        lastRecordsBatch = recordsListToDownload;
        peerClient.selectRecords(recordsListToDownload);
        numDownloaded = recordsListToDownload.size();

        recordsListToDownload.clear();
    }
    else
    {
        auto recordsBatch = recordsListToDownload.mid(0,maxBatchSize-1);

        numDownloaded += recordsBatch.size();

        lastRecordsBatch = recordsBatch;
        peerClient.selectRecords(recordsBatch);

        recordsListToDownload = recordsListToDownload.mid(maxBatchSize-1,recordsListToDownload.size()-1);
    }
}
int GMWidget::processDownloadedRecords(QString& errorMessage)
{

    auto qgisVizWidget = static_cast<QGISVisualizationWidget*>(theVisualizationWidget);

    if(qgisVizWidget == nullptr)
    {
        qDebug()<<"Failed to cast to QGISVisualizationWidget";
        return -1;
    }

    QString pathToOutputDirectory = m_appConfig->getOutputDirectoryPath() + QDir::separator();

    // Account for the different directory structure if only want IMs
//    if(m_selectionconfig->getDatabase().size() == 0)
    QString pathToOutputEventGrid = pathToOutputDirectory+ "IMs" + QString(QDir::separator());

    pathToOutputEventGrid += "EventGrid.csv";

    const QFileInfo inputFile(pathToOutputEventGrid);

    if (!inputFile.exists() || !inputFile.isFile())
    {
        errorMessage ="A file does not exist at the path: " + pathToOutputEventGrid;
        return -1;
    }

    QStringList acceptableFileExtensions = {"*.CSV", "*.csv"};

    QStringList inputFiles = inputFile.dir().entryList(acceptableFileExtensions,QDir::Files);

    if(inputFiles.empty())
    {
        errorMessage ="No files with .csv extensions were found at the path: "+pathToOutputEventGrid;
        return -1;
    }

    // Load the downsampling errors
    QList<double> RupSampledError;
    QList<double> GMSampledError;
    qDebug() << this->scenarioSelectWidget->getCurrentComboName();
    if (this->scenarioSelectWidget->getCurrentComboName().compare("Hazard Consistant Downsampling")==0){
        QString pathToRupSampled = pathToOutputDirectory + "RupSampled.json";
        QFile RupSampleFile(pathToRupSampled);
        if (!RupSampleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qDebug() << "Failed to open file :" <<pathToRupSampled<< " " << RupSampleFile.errorString();
        } else {
            // Load the JSON data into a QJsonDocument
            QByteArray jsonData = RupSampleFile.readAll();
            QJsonDocument jsonDocument = QJsonDocument::fromJson(jsonData);
            if (!jsonDocument.isNull()){
                QJsonObject RupSampled = jsonDocument.object();
                try
                {
                    QJsonArray RupSampledArray = RupSampled["MeanSquareError"].toArray();
                    for (const QJsonValue &value : RupSampledArray) {
                        RupSampledError.append(value.toDouble());
                        qDebug() << "RupSampledError defined." << value.toDouble();
                        qDebug() << "RupSampledError defined." << QString::number(value.toDouble());
                    }
                    qDebug() << "RupSampledError defined." << RupSampledArray.size();

                }
                catch(QString msg)
                {
                    errorMessage = "Error getting sampled rupture error array with msg: " + msg;
                    return -1;
                }
            }
            RupSampleFile.close();
        }
        QString pathToGMSampled = pathToOutputDirectory + "InfoSampledGM.json";
        QFile GMSampleFile(pathToGMSampled);
        if (!GMSampleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qDebug() << "Failed to open file:" <<pathToRupSampled<< " " << GMSampleFile.errorString();
        } else {
            // Load the JSON data into a QJsonDocument
            QByteArray jsonData = GMSampleFile.readAll();
            QJsonDocument jsonDocument = QJsonDocument::fromJson(jsonData);
            if (!jsonDocument.isNull()){
                QJsonObject InfoSampledGM = jsonDocument.object();
                try
                {
                    QJsonArray GMSampledArray = InfoSampledGM["MeanSquareError"].toArray();
                    for (const QJsonValue &value : GMSampledArray) {
                        GMSampledError.append(value.toDouble());
                    }
                }
                catch(QString msg)
                {
                    errorMessage = "Error getting sampled ground motion error array with msg: " + msg;
                    return -1;
                }
            }
            GMSampleFile.close();
        }
    }

    // QString fileName = inputFile.fileName();

    CSVReaderWriter csvTool;

    QString err;
    QVector<QStringList> data = csvTool.parseCSVFile(pathToOutputEventGrid,err);

    if(!err.isEmpty())
    {
        errorMessage = err;
        return -1;
    }

    if(data.empty())
        return -1;

    auto motionDir = inputFile.dir().absolutePath() ;

    QApplication::processEvents();

    this->getProgressDialog()->setProgressBarRange(0,inputFiles.size());
    this->getProgressDialog()->setProgressBarValue(0);

    QApplication::processEvents();

    // Get the headers in the first station file - assume that the rest will be the same
    auto rowStr = data.at(1);
    auto stationName = rowStr[0];

    // Path to station files, e.g., site0.csv
    auto stationFilePath = motionDir + QDir::separator() + stationName;

    QString err2;
    QVector<QStringList> sampleStationData = csvTool.parseCSVFile(stationFilePath,err);

    // Return if there is an error or the station data is empty
    if(!err2.isEmpty())
    {
        errorMessage = "Could not parse the first station with the following error: "+err2;
        return -1;
    }

    if(sampleStationData.size() < 2)
    {
        errorMessage = "The file " + stationFilePath + " is empty";
        return -1;
    }

    // Get the header file
    auto stationDataHeadings = sampleStationData.first();
    if (!RupSampledError.isEmpty()){
        qDebug() << "RupSampleMSE appended before." << stationDataHeadings.size();
        stationDataHeadings.append("RupSampleMSE");
        qDebug() << "RupSampleMSE appended after." << stationDataHeadings.size();
    }
    if (!GMSampledError.isEmpty()){
        stationDataHeadings.append("GMSampleMSE");
    }

    // Create the fields
    QList<QgsField> attribFields;
    attribFields.push_back(QgsField("AssetType", QVariant::String));
    attribFields.push_back(QgsField("TabName", QVariant::String));
    attribFields.push_back(QgsField("Station Name", QVariant::String));
    attribFields.push_back(QgsField("Latitude", QVariant::Double));
    attribFields.push_back(QgsField("Longitude", QVariant::Double));

    // Pop off the row that contains the header information
    data.pop_front();

    auto numRows = data.size();

    int count = 0;

    auto maxToDisp = 20;

    QgsFeatureList featureList;
    // Get the data
    for(int i = 0; i<numRows; ++i)
    {
        auto rowStr = data.at(i);

        auto stationName = rowStr[0];

        // Path to station files, e.g., site0.csv
        auto stationPath = motionDir + QDir::separator() + stationName;

        bool ok;
        auto lon = rowStr[1].toDouble(&ok);

        if(!ok)
        {
            errorMessage = "Error longitude to a double, check the value";
            return -1;
        }

        auto lat = rowStr[2].toDouble(&ok);

        if(!ok)
        {
            errorMessage = "Error latitude to a double, check the value";
            return -1;
        }

        GroundMotionStation GMStation(stationPath,lat,lon);

        try
        {
            GMStation.importGroundMotions();
        }
        catch(QString msg)
        {
            errorMessage = "Error importing ground motion file: " + stationName+"\n"+msg;
            return -1;
        }

        auto stationData = GMStation.getStationData();
        qDebug() << "station data size before: "<<stationData.front().size();
        if (!RupSampledError.isEmpty()){
//            QString stationRupError = RupSampledError[i];
//            qDebug() << "GMStation: "<< i<< " Rup Sample Error: " << stationRupError;
            for (int rlz_i = 0; rlz_i < stationData.size(); ++rlz_i) {
                stationData[rlz_i].append("0"); // place holder
            }
        }
        if (!GMSampledError.isEmpty()){
//            QString stationGMError = GMSampledError[i];
//            qDebug() << "GMStation: "<< i<< " Rup GM Error: " << stationGMError;
            for (int rlz_i = 0; rlz_i < stationData.size(); ++rlz_i) {
                stationData[rlz_i].append("0"); // place holder
            }
        }

        // The number of headings in the file
        auto numParams = stationData.front().size();

        maxToDisp = (maxToDisp<stationData.size() ? maxToDisp : stationData.size());

        QVector<QString> dataStrs(numParams);
        QVector<double> dataDouble(numParams);
        int num_rows = stationData.size();
        for (int j = 0; j<numParams; j++){
            double value = 0;
            for(int row_i = 0; row_i<num_rows; row_i++){
                auto stationParams = stationData[row_i];
                QString valString = stationParams[j];
                bool isNumber;
                double valDouble = valString.toDouble(&isNumber);
                if (isNumber && (stationDataHeadings[j].compare("factor")!=0)){
                    value += valDouble;
                } else {
                    value = qQNaN();
                }
            }
            value = value/num_rows;
            if (stationDataHeadings[j].compare("RupSampleMSE")==0){
                value = RupSampledError[i];
            }
            if (stationDataHeadings[j].compare("GMSampleMSE")==0){
                value = GMSampledError[i];
            }
            dataDouble[j] = value;
        }

        for(int ii = 0; ii<maxToDisp-1; ++ii)
        {
            auto stationParams = stationData[ii];

            for(int j = 0; j<numParams; ++j)
            {
                if (qIsNaN(dataDouble[j])){
                    dataStrs[j] += stationParams[j] + ", ";
                } else {
//                    dataStrs[j] = QString::number(dataDouble[j]);
                    break;
                }

            }
        }
        // create the feature attributes
        if (i==0){
            for(int j = 0; j<numParams; ++j){
                if (qIsNaN(dataDouble[j])){
                    attribFields.push_back(QgsField(stationDataHeadings[j], QVariant::String));
                } else {
                    attribFields.push_back(QgsField(stationDataHeadings[j], QVariant::Double));
                }
            }
        }

        QgsAttributes featAttributes(attribFields.size());

        auto latitude = GMStation.getLatitude();
        auto longitude = GMStation.getLongitude();

        featAttributes[0] = "GroundMotionGridPoint";     // "AssetType"
        featAttributes[1] = "Ground Motion Grid Point";  // "TabName"
        featAttributes[2] = stationName;                 // "Station Name"
        featAttributes[3] = latitude;                    // "Latitude"
        featAttributes[4] = longitude;                   // "Longitude"
        for(int j = 0; j<numParams; ++j)
        {
            if(qIsNaN(dataDouble[j])){
                auto str = dataStrs[j] ;
                str += stationData[maxToDisp-1][j];
                if((qIsNaN(dataDouble[j]))&&(maxToDisp<stationData.size())){
                    str += "...";
                }
                featAttributes[5+j] = str;
            } else {
                featAttributes[5+j] = dataDouble[j];
            }

        }
        // Create the feature
        QgsFeature feature;
        feature.setGeometry(QgsGeometry::fromPointXY(QgsPointXY(longitude,latitude)));
        feature.setAttributes(featAttributes);
        featureList.append(feature);

        ++count;
        this->getProgressDialog()->setProgressBarValue(count);

        QApplication::processEvents();
    }


    auto vectorLayer = qgisVizWidget->addVectorLayer("Point", "Ground Motion Grid");

    if(vectorLayer == nullptr)
    {
        errorMessage = "Error creating a layer";
        return -1;
    }

    auto dProvider = vectorLayer->dataProvider();
    auto res = dProvider->addAttributes(attribFields);

    if(!res)
    {
        errorMessage = "Error adding attribute fields to layer";
        qgisVizWidget->removeLayer(vectorLayer);
        return -1;
    }

    vectorLayer->updateFields(); // tell the vector layer to fetch changes from the provider

    dProvider->addFeatures(featureList);
    vectorLayer->updateExtents();

    qgisVizWidget->createSymbolRenderer(Qgis::MarkerShape::Cross,Qt::black,2.0,vectorLayer);

    return 0;
}


int GMWidget::parseDownloadedRecords(QString zipFile)
{
    QString pathToOutputDirectory = m_appConfig->getOutputDirectoryPath();
    bool result =  ZipUtils::UnzipFile(zipFile, pathToOutputDirectory);
    if (result == false)
    {
        QString errMsg = "Error in unziping the downloaded ground motion files";
        this->errorMessage(errMsg);
        this->showRunCompleteDialog(false, errMsg);
        return -1;
    }

    NGAW2Converter tool;

    // Import the search results overview file provided by the PEER Ground Motion Database for this batch - this file will get overwritten on the next batch
    QString errMsg;
    auto res1 = tool.parseNGAW2SearchResults(pathToOutputDirectory,NGA2Results,errMsg);
    if(res1 != 0)
    {
        this->errorMessage(errMsg);
        this->showRunCompleteDialog(false, errMsg);
        return -1;
    }

    // if more records to download due to 100 record limit .. go download them
    if (!recordsListToDownload.empty())
    {
        this->downloadRecordBatch();
        return 0;
    }

    QJsonObject createdRecords;
    auto res = tool.convertToSimCenterEvent(pathToOutputDirectory + QDir::separator(), NGA2Results, errMsg, &createdRecords);
    if(res != 0)
    {
        if(res == -2)
        {
            errMsg.prepend("Error downloading ground motion files from PEER server.\n");
        }

        this->errorMessage(errMsg);
        this->showRunCompleteDialog(false, errMsg);
        return res;
    }

    auto res2 = this->processDownloadedRecords(errMsg);
    if(res2 != 0)
    {
        this->errorMessage("Failed to process event grid file with the following error: " + errMsg);
        this->showRunCompleteDialog(false, errMsg);
        return res2;
    }

    this->statusMessage("Download and parsing of ground motion records complete.");

    this->statusMessage("The folder containing the results: "+m_appConfig->getOutputDirectoryPath());

    this->statusMessage("Earthquake hazard simulation complete.");

    simulationComplete = true;
    auto eventGridFile = m_appConfig->getOutputDirectoryPath() + QDir::separator() + QString("EventGrid.csv");

    emit outputDirectoryPathChanged(m_appConfig->getOutputDirectoryPath(), eventGridFile);

    this->getProgressDialog()->hideProgressBar();

    this->showRunCompleteDialog(true);

    return 0;
}


GmAppConfig *GMWidget::appConfig() const
{
    return m_appConfig;
}


void GMWidget::sendEventFileMotionDir(const QString &eventFile, const QString &motionDir)
{
    eventPath = eventFile;
    motionFolder = motionDir;
    m_appConfig->setOutputFilePath(motionDir);
    emit useEventFileMotionDir(motionDir, eventFile);
}


bool GMWidget::copyFiles(QString &destDir)
{
    // checking if the simulation is done
    // this helps to avoid copy previous run's files
    if (!simulationComplete) {
        // try to run the Hazard Simulation first
        m_runButton->animateClick();
    }
    // create dir and copy motion files
    QDir destDIR(destDir);
    if (!destDIR.exists()) {
        qDebug() << "GMWidget::copyFiles dest dir does not exist: " << destDir;
        return false;
    }

    QFileInfo eventFileInfo(eventPath);
    if (eventFileInfo.exists()) {
        this->copyFile(eventPath, destDir);
    } else {
        qDebug() << "GMWidget::copyFiles eventFile does not exist: " << eventPath;
        return false;
    }

    QDir motionDirInfo(motionFolder);
    if (motionDirInfo.exists()) {
        return this->copyPath(motionFolder, destDir, false);
    } else {
        qDebug() << "GMWidget::copyFiles motionFolder does not exist: " << motionFolder;
        return false;
    }

    // should never get here
    return false;
}


void GMWidget::updateSimulationTag()
{
    simulationComplete = false;
}


bool GMWidget::getSimulationStatus()
{
    bool tmp = simulationComplete;
    return tmp;
}


void GMWidget::runScenarioForecast(void)
{

    QString sitefile = "";
    // Get the type of site definition, i.e., single or grid
    auto type = siteWidget->siteConfig()->getType();

    if(type == SiteConfig::SiteType::Single)
    {
        auto lon = siteWidget->siteConfig()->site().location().longitude();
        auto lat = siteWidget->siteConfig()->site().location().latitude();

        if(lon == 0.0 || lat == 0.0)
        {
            QString msg = "Please set the latitude and longitude in the Sites panel";
            this->infoMessage(msg);
            return;
        }
    }
    else if(type == SiteConfig::SiteType::Grid)
    {
        if(!siteWidget->siteConfigWidget()->getSiteGridWidget()->getGridCreated())
        {
            QString msg = "Please select a grid before continuing in the Sites panel";
            this->errorMessage(msg);
            return;
        }
    }
    else if(type == SiteConfig::SiteType::Scatter)
    {
        if(!siteWidget->siteConfigWidget()->getSiteScatterWidget()->siteFileExists())
        {
            QString msg = "Please choose a site file before continuing in the Sites panel";
            this->errorMessage(msg);
            return;
        }
    }
    else if(type == SiteConfig::SiteType::UserCSV)
    {
        sitefile = siteWidget->siteConfigWidget()->getCsvSiteWidget()->getPathToComponentFile();
        QFileInfo fileInfo;
        if(!fileInfo.exists(sitefile)){
            QString msg = "Please choose a site file before continuing in the Sites panel";
            this->errorMessage(msg);
            return;
        }
    }


    auto pathToInputDir = m_appConfig->getInputDirectoryPath();
    auto pathToOutputDir = m_appConfig->getOutputDirectoryPath();
    this->setForecastComplete(false);

    // rupture selections (scenario specific source & rupture, monte carlo range) and
    // tables refer to the old ruptures; tables are refilled when the forecast completes
    scenarioSelectWidget->clear();

    QDir inputDir(pathToInputDir);
    inputDir.removeRecursively();
    QDir outputDir(pathToOutputDir);
    outputDir.removeRecursively();

//    // Remove old csv files in the output folder
//    const QFileInfo existingFilesInfo(pathToInputDir);

//    // Get the existing files in the folder to see if we already have the record
//    QStringList acceptableFileExtensions = {"*.csv", "EQScenarioConfiguration.json"};
//    QStringList existingCSVFiles = existingFilesInfo.dir().entryList(acceptableFileExtensions, QDir::Files);

//    // Remove the csv files - in case we have less sites that previous and they are not overwritten
//    for(auto&& it : existingCSVFiles)
//    {
//        QFile file(pathToInputDir + it);
//        file.remove();
//    }


    // Remove the grid from the visualization screen
    if(userGrid)
        userGrid->hide();

    // First check if the settings are valid
    QString err;
    if(!m_appConfig->validate(err))
    {
        this->errorMessage(err);
        return;
    }

    //int maxID = siteWidget->siteConfig()->siteGrid().getNumSites() - 1;
    int minID = 0;
    int maxID = 1;
    QString filter = QString::number(minID) + "-" + QString::number(maxID);
    if(siteWidget->siteConfig()->getType() == SiteConfig::SiteType::Grid)
    {
        maxID = siteWidget->siteConfig()->siteGrid().getNumSites() - 1;
        filter = QString::number(minID) + "-" + QString::number(maxID);
    }
    else if(siteWidget->siteConfig()->getType() == SiteConfig::SiteType::UserCSV)
    {
        filter = siteWidget->siteConfigWidget()->getFilter();
    }


    QString pathToSiteLocationFile;
    if(type == SiteConfig::SiteType::UserCSV)
    {
        QFileInfo siteFileInfo(sitefile);
        pathToSiteLocationFile = pathToInputDir + QDir::separator() + siteFileInfo.fileName();
        QFile siteFileWorkDir(pathToSiteLocationFile);
        if(siteFileWorkDir.exists()){
            siteFileWorkDir.remove();
        }
        if(!QFile::copy(siteFileInfo.absoluteFilePath(), pathToSiteLocationFile))
        {
            this->errorMessage("Error copying site file to inputput directory");
            return;
        }
    }
    else
    {
        pathToSiteLocationFile = pathToInputDir + QDir::separator() + "SiteFile.csv";
        QVector<QStringList> gridData;

        if(type == SiteConfig::SiteType::Single)
            gridData=getSingleLocationGridData();
        else if(type == SiteConfig::SiteType::Grid)
            gridData=getSiteGridData();

        CSVReaderWriter csvTool;

        if(csvTool.saveCSVFile(gridData, pathToSiteLocationFile, err) != 0)
        {
            this->errorMessage("Error could not create the csv site file");
            this->errorMessage(err);
            return;
        }
    }

    QJsonObject siteObj;
    siteObj.insert("Type", "From_CSV");
    siteObj.insert("input_file", pathToSiteLocationFile);
    siteObj.insert("filter", filter);
    // Get the vs 30
    siteWidget->outputToJson(siteObj);
    // add an output_file field for preparing OpenQuake site model
    siteObj.insert("output_file", "SimCenterSiteModel.csv");


    erfWidget->run_button_pressed(siteObj);

}

