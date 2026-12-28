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

#include <TapisV3.h>
#include "GoogleAnalytics.h"
#include "MainWindowWorkflowApp.h"
#include "WorkflowAppR2D.h"
#include "WorkflowCLI.h"
#include "QGISVisualizationWidget.h"

#ifdef INCLUDE_USER_PASS
#include "R2DUserPass.h"
#else
#include "SampleUserPass.h"
#endif

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QOpenGLWidget>
#include <QPointer>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTextStream>
#include <QThread>
#include <QTime>
#include <QWebEngineView>

#include "qgsapplication.h"
#include <Utils/FileOperations.h>

#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include <Utils/SimCenterConfigFile.h>

static QString logFilePath;
static bool logToFile = false;

// customMessgaeOutput code taken from web:
// https://stackoverflow.com/questions/4954140/how-to-redirect-qdebug-qwarning-qcritical-etc-output

void customMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    QHash<QtMsgType, QString> msgLevelHash({{QtDebugMsg, "Debug"}, {QtInfoMsg, "Info"}, {QtWarningMsg, "Warning"}, {QtCriticalMsg, "Critical"}, {QtFatalMsg, "Fatal"}});
    QByteArray localMsg = msg.toLocal8Bit();
    QTime time = QTime::currentTime();
    QString formattedTime = time.toString("hh:mm:ss.zzz");
    QByteArray formattedTimeMsg = formattedTime.toLocal8Bit();
    QString logLevelName = msgLevelHash[type];
    QByteArray logLevelMsg = logLevelName.toLocal8Bit();

    if (logToFile) {
        QString txt = QString("%1 %2: %3 (%4)").arg(formattedTime, logLevelName, msg,  context.file);
        QFile outFile(logFilePath);
        outFile.open(QIODevice::WriteOnly | QIODevice::Append);
        QTextStream ts(&outFile);
        ts << txt << "\n";
        outFile.close();
    } else {
        fprintf(stderr, "%s %s: %s (%s:%u, %s)\n", formattedTimeMsg.constData(), logLevelMsg.constData(), localMsg.constData(), context.file, context.line, context.function);
        fflush(stderr);
    }

    if (type == QtFatalMsg)
    {
        qDebug()<<msg;
        abort();
    }
}


int main(int argc, char *argv[])
{

#ifdef Q_OS_WIN
    QApplication::setAttribute(Qt::AA_UseOpenGLES);
#endif

    QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute( Qt::AA_UseHighDpiPixmaps );

    // Setting Core Application Name, Organization, Version
    QCoreApplication::setApplicationName("R2D");
    QCoreApplication::setOrganizationName("SimCenter");
    QCoreApplication::setApplicationVersion("5.7.2");

    //
    // set up logging of output messages for user debugging
    //
    
    // Full path to debug.log file
    logFilePath = SCUtils::getAppWorkDir();
    logFilePath = logFilePath + QDir::separator() + QString("debug.log");

    // Remove old log file
    QFile debugFile(logFilePath);
    debugFile.remove();

    QByteArray envVar = qgetenv("QTDIR");  //  check if the app is run in Qt Creator
    if (envVar.isEmpty())
        logToFile = true;

    qInstallMessageHandler(customMessageOutput);

    /******************code to reset openGL version .. keep around in case need again
    QSurfaceFormat glFormat;
    glFormat.setVersion(3, 3);
    glFormat.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(glFormat);
    *********************************************************************************/


    // Only the US grids for converting between coordinate systems come with R2D, let PROJ
    // download others when needed. Users can turn this off by setting PROJ_NETWORK=OFF
    if (!qEnvironmentVariableIsSet("PROJ_NETWORK"))
        qputenv("PROJ_NETWORK", "ON");

#ifdef Q_OS_WIN
    // The Windows download has the PROJ and GDAL data in share next to R2D.exe, and on Windows
    // QGIS does not tell PROJ and GDAL where it is. Set it before QgsApplication starts PROJ,
    // also over any PROJ_DATA set for another program. A build run with runR2D.bat has no share
    // folder, it uses the OSGeo4W settings.
    {
        wchar_t exePath[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            QString shareDir = QFileInfo(QString::fromWCharArray(exePath, length)).absolutePath() + "/share";
            if (QDir(shareDir + "/proj").exists())
                qputenv("PROJ_DATA", QDir::toNativeSeparators(shareDir + "/proj").toUtf8());
            if (QDir(shareDir + "/gdal").exists())
                qputenv("GDAL_DATA", QDir::toNativeSeparators(shareDir + "/gdal").toUtf8());
        }
    }
#endif

    // Start the Application
    QgsApplication a( argc, argv, true );

    // create a remote interface
    QString tenant("designsafe");
    // QString storage("agave://designsafe.storage.default/");
    QString storage("designsafe.storage.default/");        
    QString dirName("R2D");

    //AgaveCurl *theRemoteService = new AgaveCurl(tenant, storage, &dirName);
    TapisV3 *theRemoteService = new TapisV3(tenant, storage, &dirName);        


    // The visualization widget contains QGIS and is not deleted with the main window.
    // Delete it after the main window (declared below) and before the application
    struct VisualizationCleanup {
        QPointer<QWidget> widget;
        ~VisualizationCleanup() { delete widget; }
    } visualizationCleanup;

    // Create the main window
    WorkflowAppR2D *theInputApp = new WorkflowAppR2D(theRemoteService);
    MainWindowWorkflowApp w(QString("R2D: Regional Resilience Determination Tool"), theInputApp, theRemoteService, 0, true);

    // Create the  menu bar and actions to run the examples
    theInputApp->initialize();
    visualizationCleanup.widget = theInputApp->getVisualizationWidget();

    QString aboutTitle = "About the SimCenter R2D Application"; // this is the title displayed in the on About dialog
    QString aboutSource = ":/resources/docs/textAboutR2D.html";  // this is an HTML file stored under resources

    w.setAbout(aboutTitle, aboutSource);

    QString version = QString("Version ") + QCoreApplication::applicationVersion();

    w.setVersion(version);

    QString citeText("\n1)Frank McKenna, Stevan Gavrilovic, Jinyan Zhao, Kuanshi Zhong, Adam Zsarnoczay, Barbaros Cetiner, Sina Naeimi, Sang-ri Yi, Aakash Bangalore Satish, Amin Pakzad, Nikola Blagojevic, Pedro Arduino, & Wael Elhaddad. (2026). NHERI-SimCenter/R2DTool: Version 5.7.0 (v5.7.0). Zenodo. https://doi.org/10.5281/zenodo.23850811 \n\n2) Gregory G. Deierlein, Frank McKenna, Adam Zsarnóczay, Tracy Kijewski-Correa, Ahsan Kareem, Wael Elhaddad, Laura Lowes, Matthew J. Schoettler, and Sanjay Govindjee (2020) A Cloud-Enabled Application Framework for Simulating Regional-Scale Impacts of Natural Hazards on the Built Environment. Frontiers in the Built Environment. 6:558706. doi: 10.3389/fbuil.2020.558706");
    w.setCite(citeText);

    QString manualURL("https://nheri-simcenter.github.io/R2D-Documentation/");
    w.setDocumentationURL(manualURL);

  //    QString messageBoardURL("http://simcenter-messageboard.designsafe-ci.org/smf/index.php?board=8.0");
  QString messageBoardURL("https://github.com/orgs/NHERI-SimCenter/discussions/categories/r2d");  
    w.setFeedbackURL(messageBoardURL);


    // run an example from the command line: R2D [options] <input.json>, see WorkflowCLI.cpp
    if (argc > 1) {
        logToFile = true;
        w.show();
        WorkflowCLI cli(&w, theInputApp);
        return cli.parseAndRun(argc, argv);
    }

    // Move remote interface to a thread
    QThread *thread = new QThread();
    theRemoteService->moveToThread(thread);

    QWidget::connect(thread, SIGNAL(finished()), theRemoteService, SLOT(deleteLater()));
    QWidget::connect(thread, SIGNAL(finished()), thread, SLOT(deleteLater()));

    thread->start();

    // Show the main window, set styles & start the event loop
    w.show();
    w.statusBar()->showMessage("Ready", 5000);

#ifdef Q_OS_WIN
    QFile commonStyleSheetFile(":/styleCommon/stylesheetWIN.qss");
#endif

#ifdef Q_OS_MACOS
    QFile commonStyleSheetFile(":/styleCommon/stylesheetMAC.qss");
#endif

#ifdef Q_OS_LINUX
    QFile commonStyleSheetFile(":/styleCommon/stylesheetMAC.qss");
#endif

    QFile R2DstyleSheetFile(":/styles/stylesheetR2D.qss");

    if(commonStyleSheetFile.open(QFile::ReadOnly) && R2DstyleSheetFile.open(QFile::ReadOnly))
    {
        auto commonStyleSheet = commonStyleSheetFile.readAll();
        auto R2DStyleSheet = R2DstyleSheetFile.readAll();

        // Append the stylesheet to the common stylesheet
        commonStyleSheet.append(R2DStyleSheet);

        a.setStyleSheet(commonStyleSheet);
        commonStyleSheetFile.close();
        R2DstyleSheetFile.close();
    }
    else
    {
        qDebug() << "could not open stylesheet";
    }

    //
    //Setting Google Analytics Tracking Information
    //

    QString analyticsOption = getConfigOptionString("GoogleAnalytics");
    
#ifdef _SC_RELEASE

    qDebug() << "Running a Release Version of R2D";
    
    if (analyticsOption != "No") {

      GoogleAnalytics::SetMeasurementId("G-ZXJJP9JW1R");
      GoogleAnalytics::SetAPISecret("UPiFP4sETYedbPqIhVdCDA");
      GoogleAnalytics::CreateSessionId();
      GoogleAnalytics::StartSession();

      qDebug() << "Google Analytics: Started";

      // Opening a QWebEngineView and using github to get app geographic usage
      QWebEngineView view;
      view.setUrl(QUrl("https://nheri-simcenter.github.io/R2DTool/GA4.html"));
	view.resize(1024, 750);
	view.show();
	view.hide();
	
    } else {
      
      qDebug() << "Google Analytics: None";

    }

#else

    qDebug() << "Running a Developer Version of R2D";
    
#endif      

    int res = a.exec();
    
    // On done with event loop, logout & stop the thread
    theRemoteService->logout();
    thread->quit();

    GoogleAnalytics::EndSession();

    return res;
}
