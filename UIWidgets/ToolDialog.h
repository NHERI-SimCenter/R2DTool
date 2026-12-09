#ifndef ToolDialog_H
#define ToolDialog_H

#include <QDialog>
#include <QList>
#include <QMap>

class WorkflowAppWidget;
class QVBoxLayout;
class QGISVisualizationWidget;
class OpenQuakeSelectionWidget;
class BrailsInventoryGenerator;
class BrailsTranspInventoryGenerator;
class HousingUnitAllocationWidget;
class QGISHurricaneSelectionWidget;
class GMWidget;
class QStackedWidget;
class QHBoxLayout;
class QPushButton;
class QWidget;
class SectionTitle;
class PyReCoDesWidget;
class ResidualDemandToolWidget;

class ToolDialog : public QDialog
{
    Q_OBJECT

public:
    ToolDialog(WorkflowAppWidget* parent, QGISVisualizationWidget* visWidget);
    ~ToolDialog();

    void clear(void);

    // Register a tool: title is shown as a heading above the tool, buttons
    // (already connected by the tool) are placed before Close; title and
    // buttons are only shown while that tool is current
    void addTool(QWidget* tool, const QString& title, const QList<QPushButton*>& buttons = {});

public slots:

     void handleShowCensusAppTool(void);
     void handleShowEQGMSimTool(void);
     void handleShowHurricaneSimTool(void);
     void handleShowOpenquakeSelectionTool(void);
     void handleBrailsInventoryTool(void);
     void handleBrailsTranspInventoryTool(void);
     void handlePyrecodesTool(void);
     void handleResidualDemandTool(void);

private slots:

    void updateCurrentTool(void);

private:

    QStackedWidget* mainWidget = nullptr;
    QHBoxLayout* buttonLayout = nullptr;
    QPushButton* closeButton = nullptr;
    SectionTitle* titleLabel = nullptr;
    QMap<QWidget*, QString> toolTitles;
    QMap<QWidget*, QList<QPushButton*>> toolButtons;

    QGISVisualizationWidget* visualizationWidget = nullptr;
    QVBoxLayout* mainLayout = nullptr;

    HousingUnitAllocationWidget* housingUnitAllocation = nullptr;
    QGISHurricaneSelectionWidget* theHurricaneSimWidget = nullptr;
    GMWidget* theEQSSWidget = nullptr;
    OpenQuakeSelectionWidget* theOpenQuakeSelectionWidget = nullptr;
    BrailsInventoryGenerator* theBrailsInventoryGeneratorWidget = nullptr;
    BrailsTranspInventoryGenerator* theBrailsTranspInventoryGeneratorWidget = nullptr;
    PyReCoDesWidget* thePyReCodesWidget = nullptr;
    ResidualDemandToolWidget* theResidualDemandToolWidget = nullptr;

};

#endif // ToolDialog_H
