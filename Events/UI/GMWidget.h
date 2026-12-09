#ifndef GMWIDGET_H
#define GMWIDGET_H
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

#include "SimCenterAppWidget.h"
#include "GroundMotionStation.h"
#include "PeerNgaWest2Client.h"
#include "EventGMDirWidget.h"

#include <QProcess>
#include <QJsonObject>

class GMSiteWidget;
class GMERFWidget;
class EventGMDirWidget;
class GMPE;
class GMPEWidget;
class GmAppConfig;
class RectangleGrid;
class IntensityMeasure;
class IntensityMeasureWidget;
class MapViewWindow;
class MapViewSubWidget;
class RecordSelectionConfig;
class RecordSelectionWidget;
class SpatialCorrelationWidget;
class QGISVisualizationWidget;
class ScenarioSelectionWidget;
class GroundMotionModelsWidget;
class GroundFailureWidget;

class QPushButton;
class QStatusBar;
class QTabWidget;
class QLineEdit;

class GMWidget : public SimCenterAppWidget
{
    Q_OBJECT

public:
    explicit GMWidget(QGISVisualizationWidget* visWidget, QWidget *parent = nullptr);
    ~GMWidget();

    bool outputAppDataToJSON(QJsonObject &jsonObject);
    bool inputAppDataFromJSON(QJsonObject &jsonObj);
    bool outputToJSON(QJsonObject &jsonObject);
    bool inputFromJSON(QJsonObject &jsonObject);
    void saveAppSettings(void);
    void resetAppSettings(void);
    bool copyFiles(QString &destDir);
    bool getSimulationStatus(void);
    void clear();


    GmAppConfig *appConfig() const;

    // Load & Save buttons, connected here, placed by ToolDialog beside Close
    QList<QPushButton*> getToolButtons(void);

signals:
    void locationsChanged(void);
    void sceneViewChanged(void);
    void mapViewChanged(void);
    void outputDirectoryPathChanged(QString folderPath, QString gridFile);
    void useEventFileMotionDir(QString evtFile, QString gmDir);
    void configUpdated(void);
    void eventTypeChangedSignal(QString eventType);

public slots:
    void setAppConfig(void);
    void showGISWindow(void);
    void runHazardSimulation(void);

    void runScenarioForecast(void);

    // Save / load the tool's tab settings to / from a JSON file
    void saveToolFile(void);
    void loadToolFile(void);

    // Handles the results when the user is finished
    void handleProcessFinished();

    // Brings up the dialog and tells the user that the process has started
    void handleProcessStarted(void);


    // Download records once selected
    int downloadRecords(void);

    // Download records once selected
    void downloadRecordBatch(void);

    // Process the outfile files once the hazard simulation is complete
    int parseDownloadedRecords(QString);

    // Send event file and motion dir
    void sendEventFileMotionDir(const QString &eventFile, const QString &motionDir);

    // Updating the simulaiton tag
    void updateSimulationTag(void);

private slots:

private:

    QJsonObject loadJsonFile(const QString& filePath);

    // put the saved forecast results back in the work dir and fill the scenario tables, true if done
    bool restoreForecastResults(QJsonObject& ruptureObj, QJsonObject& scenarioObj);

    // the Sites part of a saved tool file, mirror of saveToolFile
    bool inputSiteFromJSON(QJsonObject& siteObj);

    // work directory of the runs, its Input & Output folders are set from it; false if it can not be used
    bool setWorkDirectory(const QString& dir);

    QVector<QStringList> getSiteGridData(void);
    QVector<QStringList> getSingleLocationGridData(void);

    PeerNgaWest2Client peerClient;

    QProcess* process = nullptr;

    RecordSelectionConfig* m_selectionconfig = nullptr;
    RecordSelectionWidget* m_selectionWidget = nullptr;
    ScenarioSelectionWidget* scenarioSelectWidget = nullptr;
    GroundMotionModelsWidget* groundMotionModelsWidget = nullptr;
    GroundFailureWidget* groundFailureWidget = nullptr;

    GMSiteWidget *siteWidget = nullptr;
    GMERFWidget *erfWidget = nullptr;

    QPushButton* m_runButton = nullptr;
    QPushButton* m_loadButton = nullptr;
    QLineEdit* m_workDirLineEdit = nullptr;
    QPushButton* m_saveButton = nullptr;
    //QPushButton* m_settingButton;
    GmAppConfig* m_appConfig = nullptr;

    EventGMDirWidget *m_eventGMDir = nullptr;
    QString eventPath;
    QString motionFolder;

    QGISVisualizationWidget* theVisualizationWidget = nullptr;

    MapViewWindow* mapViewSubWidget = nullptr;
    RectangleGrid* userGrid = nullptr;

    void setupConnections();
    void initAppConfig();

    // forecast results (site model, ruptures) in work dir are from this session;
    // Scenario Selection and following tabs only enabled when they are
    void setForecastComplete(bool complete);

    // dialog at the end of Run Hazard Simulation: success & event file, or failure & message
    void showRunCompleteDialog(bool success, const QString& message = QString());

    // Run Hazard Simulation only enabled when it can be run: forecast results,
    // a runnable scenario selection & no hazard simulation (incl. record download) running
    void updateRunButton(void);
    bool hazardRunning = false;

    QTabWidget* theTabWidget = nullptr;
    int firstForecastTab = 0; // index of Scenario Selection tab

    bool simulationComplete;
    bool forecastComplete = false;
    QVector<GroundMotionStation> stationList;

    int processDownloadedRecords(QString& errorMessage);

    int numDownloaded;
    bool downloadComplete;
    QStringList recordsListToDownload;
    QStringList lastRecordsBatch;   // re-requested if the PEER session expires
    QJsonObject NGA2Results;
};

#endif // GMWIDGET_H
