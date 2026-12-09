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

// Written by: Jinyan Zhao


#include "LandslideWidget.h"
#include "SimCenterAppSelection.h"
#include "LandslideBrayMacedo2019.h"
#include "NoneWidget.h"
#include "SimCenterUnitsCombo.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QComboBox>
#include <QSet>
#include <QMessageBox>
#include <QGroupBox>
#include <QCheckBox>
#include <QMessageBox>


LandslideWidget::LandslideWidget(QWidget *parent) : SimCenterAppWidget(parent)
{
    auto mainLayout = new QVBoxLayout(this);

    lsdModelSelection = new SimCenterAppSelection(QString("Landslide Ground Displacement Model"), QString("Landslide"), this);

    SimCenterAppWidget* landslideBrayMacedo2019 = new LandslideBrayMacedo2019(this);
    lsdModelSelection->addComponent(QString("Bray & Macedo (2019)"), QString("BrayMacedo2019"), landslideBrayMacedo2019);

    mainLayout->addWidget(lsdModelSelection);
    mainLayout->addStretch(0);
    this->setLayout(mainLayout);

}


void LandslideWidget::reset(void)
{

}


bool LandslideWidget::inputFromJSON(QJsonObject& obj)
{
    // the model writes its application name as "Model", pass it as "Application" so the selection picks that model
    if (!obj["Landslide"].isObject() || !obj["Landslide"].toObject()["Model"].isString()){
        this->errorMessage("Landslide: \"Landslide\" needs to be a JSON object with a \"Model\" name");
        return false;
    }
    QJsonObject modelObj;
    modelObj["Application"] = obj["Landslide"].toObject()["Model"].toString();
    QJsonObject appObj;
    appObj["Landslide"] = modelObj;
    if (!lsdModelSelection->inputAppDataFromJSON(appObj))
        return false;

    return lsdModelSelection->inputFromJSON(obj);
}


bool LandslideWidget::outputToJSON(QJsonObject& obj)
{
    lsdModelSelection->outputToJSON(obj);

    return true;
}

