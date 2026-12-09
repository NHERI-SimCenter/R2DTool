#include "ToolDialog.h"
#include "Utils/ProgramOutputDialog.h"
#include "WorkflowAppWidget.h"
#include "HousingUnitAllocationWidget.h"
#include "QGISVisualizationWidget.h"
#include "QGISHurricaneSelectionWidget.h"
#include "OpenQuakeSelectionWidget.h"
#include "BrailsInventoryGenerator.h"
#include "BrailsTranspInventoryGenerator.h"
#include "PyReCodesWidget.h"
#include "GMWidget.h"
#include "ResidualDemandToolWidget.h"
#include "SectionTitle.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QPushButton>
#include <QGuiApplication>
#include <QScreen>

ToolDialog::ToolDialog(WorkflowAppWidget* parent, QGISVisualizationWidget* visWidget) : QDialog(parent), visualizationWidget(visWidget)
{
  
#ifndef OpenSRA
  QRect rec = QGuiApplication::primaryScreen()->geometry();
  int height = this->height()<int(rec.height())?int(rec.height()):this->height();
  int width  = this->width()<int(rec.width())?int(rec.width()):this->width();
  height = abs(0.75*height);
  width = abs(0.75*width);
  this->resize(width, height);
#endif
  
    mainLayout = new QVBoxLayout(this);
    titleLabel = new SectionTitle();
    titleLabel->setMinimumWidth(250);
    mainLayout->addWidget(titleLabel);

    mainWidget = new QStackedWidget();
    mainLayout->addWidget(mainWidget);

    buttonLayout = new QHBoxLayout();
    closeButton = new QPushButton("Close");
    closeButton->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
    connect(closeButton,&QPushButton::clicked,this,&QDialog::close);
    buttonLayout->addWidget(closeButton);
    mainLayout->addLayout(buttonLayout);

    connect(mainWidget, &QStackedWidget::currentChanged, this, &ToolDialog::updateCurrentTool);
}


void ToolDialog::addTool(QWidget* tool, const QString& title, const QList<QPushButton*>& buttons)
{
    toolTitles[tool] = title;

    for (auto button : buttons) {
        button->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);
        buttonLayout->insertWidget(buttonLayout->indexOf(closeButton), button);
    }
    toolButtons[tool] = buttons;

    mainWidget->addWidget(tool);

    this->updateCurrentTool();
}


void ToolDialog::updateCurrentTool(void)
{
    QWidget* current = mainWidget->currentWidget();

    titleLabel->setText(toolTitles.value(current));

    for (auto it = toolButtons.cbegin(); it != toolButtons.cend(); ++it)
        for (auto button : it.value())
            button->setVisible(it.key() == current);
}


ToolDialog::~ToolDialog()
{

}


void ToolDialog::clear()
{
    if(housingUnitAllocation)
        housingUnitAllocation->clear();

    if(theHurricaneSimWidget)
        theHurricaneSimWidget->clear();

    if(theEQSSWidget != nullptr)
    {
        theEQSSWidget->clear();
    }

    if(theResidualDemandToolWidget != nullptr){
        theResidualDemandToolWidget->clear();
    }

}


void ToolDialog::handleShowCensusAppTool(void)
{
    if(housingUnitAllocation == nullptr)
    {
        housingUnitAllocation = new HousingUnitAllocationWidget(this, visualizationWidget);
        this->addTool(housingUnitAllocation, "Census Data Allocation");
    }

    mainWidget->setCurrentWidget(housingUnitAllocation);

    this->showMaximized();
}


void ToolDialog::handleShowEQGMSimTool(void)
{
    if(theEQSSWidget == nullptr)
    {
        theEQSSWidget = new GMWidget(visualizationWidget,this);
        this->addTool(theEQSSWidget, "Earthquake Event Generation", theEQSSWidget->getToolButtons());
    }

    mainWidget->setCurrentWidget(theEQSSWidget);

    this->showMaximized();
}

void ToolDialog::handleResidualDemandTool(void){
    if(theResidualDemandToolWidget == nullptr){
        theResidualDemandToolWidget = new ResidualDemandToolWidget(visualizationWidget,this);
        this->addTool(theResidualDemandToolWidget, "Residual Demand");
    }
    mainWidget->setCurrentWidget(theResidualDemandToolWidget);
    this->showMaximized();
}

void ToolDialog::handleShowOpenquakeSelectionTool(void)
{
    if(theOpenQuakeSelectionWidget == nullptr)
    {
        theOpenQuakeSelectionWidget = new OpenQuakeSelectionWidget(visualizationWidget,this);
        this->addTool(theOpenQuakeSelectionWidget, "OpenQuake Source Selection");
    }

    mainWidget->setCurrentWidget(theOpenQuakeSelectionWidget);

    this->showMaximized();
}


void ToolDialog::handleBrailsInventoryTool(void)
{
    if(theBrailsInventoryGeneratorWidget == nullptr)
    {
        theBrailsInventoryGeneratorWidget = new BrailsInventoryGenerator(visualizationWidget,this);
        this->addTool(theBrailsInventoryGeneratorWidget, "BRAILS-Buildings");
    }

    mainWidget->setCurrentWidget(theBrailsInventoryGeneratorWidget);

    this->showMaximized();
}

void ToolDialog::handlePyrecodesTool(void){
    if(thePyReCodesWidget == nullptr)
    {
        thePyReCodesWidget = new PyReCoDesWidget(visualizationWidget,this);
        this->addTool(thePyReCodesWidget, "PyReCodes");
    }

    mainWidget->setCurrentWidget(thePyReCodesWidget);

    this->showMaximized();
}

void ToolDialog::handleBrailsTranspInventoryTool(void)
{
    if(theBrailsTranspInventoryGeneratorWidget == nullptr)
    {
        theBrailsTranspInventoryGeneratorWidget = new BrailsTranspInventoryGenerator(visualizationWidget,this);
        this->addTool(theBrailsTranspInventoryGeneratorWidget, "BRAILS-Transportation");
    }

    mainWidget->setCurrentWidget(theBrailsTranspInventoryGeneratorWidget);

    this->showMaximized();
}


void ToolDialog::handleShowHurricaneSimTool(void)
{
    if(theHurricaneSimWidget == nullptr)
    {
        theHurricaneSimWidget = new QGISHurricaneSelectionWidget(visualizationWidget,this);
        this->addTool(theHurricaneSimWidget, "Hurricane Scenario Simulation");
    }

    mainWidget->setCurrentWidget(theHurricaneSimWidget);

    this->showMaximized();
}

