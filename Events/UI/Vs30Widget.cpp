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

// Written by: Kuanshi Zhong

#include "Vs30Widget.h"

#include <QHBoxLayout>
#include <QGroupBox>
#include <QStringListModel>
#include <QComboBox>
#include <QVBoxLayout>
#include <QLabel>
#include <QSizePolicy>

Vs30Widget::Vs30Widget(Vs30& vs30, SiteConfig& siteConfig, QWidget *parent): QWidget(parent), m_vs30(vs30)
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    QGroupBox* vs30GroupBox = new QGroupBox(this);
    vs30GroupBox->setTitle("Vs30 Model");

    QHBoxLayout* formLayout = new QHBoxLayout(vs30GroupBox);
    m_typeBox = new QComboBox(this);

    m_typeBox->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);

    QLabel* typeLabel = new QLabel(tr("Type:"),this);

    formLayout->addWidget(typeLabel);
    formLayout->addWidget(m_typeBox);
//    formLayout->addStretch(1);

    vs30GroupBox->setLayout(formLayout);

    layout->addWidget(vs30GroupBox);
    this->setLayout(layout);

    QStringList validType;
    validType = this->m_vs30.validTypes();

    QStringListModel* typeModel = new QStringListModel(validType);
    m_typeBox->setModel(typeModel);
    m_typeBox->setCurrentIndex(validType.indexOf(m_vs30.type()));

    vsInferredCheckbox = new QCheckBox("Specified Vs30 values are inferred");
    layout->addWidget(vsInferredCheckbox);
    vsInferredCheckbox->setChecked(true);
    vsInferredCheckbox->setEnabled(false);
    this->setupConnections();

}


bool Vs30Widget::inputFromJSON(QJsonObject &jsonObject, QString& errMsg)
{
    QString vs30Type = jsonObject["Type"].toString();
    if (m_typeBox->findText(vs30Type) == -1){
        errMsg = "unknown Vs30 model " + jsonObject["Type"].toVariant().toString();
        return false;
    }
    QJsonValue inferred = jsonObject["Parameters"].toObject()["vsInferred"];
    if (!inferred.isUndefined() && !inferred.isBool()){
        errMsg = "Vs30 \"vsInferred\" is not true or false";
        return false;
    }

    // the type change resets the inferred checkbox, so set it after
    m_typeBox->setCurrentText(vs30Type);
    if (inferred.isBool())
        vsInferredCheckbox->setChecked(inferred.toBool());
    return true;
}
void Vs30Widget::changeVs30InferredEnable(int index){
    if(vsInferredCheckbox == nullptr){
        return;
    }
    // The "Specified Vs30 values are inferred" checkbox is only meaningful
    // when the user supplies their own Vs30 values. That option is the
    // last entry in Vs30::validTypes(); the index is computed dynamically
    // so adding/reordering entries in Vs30.cpp does not silently break this.
    const int userSpecifiedIndex = m_vs30.validTypes().indexOf("User-specified");
    if (index == userSpecifiedIndex){
        vsInferredCheckbox->setEnabled(true);
        vsInferredCheckbox->setChecked(false);
    } else {
        vsInferredCheckbox->setEnabled(false);
        vsInferredCheckbox->setChecked(true);
    }
}

void Vs30Widget::setInferred(){
    if(vsInferredCheckbox == nullptr){
        return;
    }
    if (vsInferredCheckbox->isChecked()){
        m_vs30.setInferred(true);
    } else {
        m_vs30.setInferred(false);
    }
}

void Vs30Widget::setupConnections()
{
    connect(this->m_typeBox, &QComboBox::currentTextChanged,
            &this->m_vs30, &Vs30::setType);

    connect(vsInferredCheckbox, &QCheckBox::stateChanged,
            this, &Vs30Widget::setInferred);

    connect(&this->m_vs30, &Vs30::typeChanged,
            this->m_typeBox, &QComboBox::setCurrentText);

    connect(m_typeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &Vs30Widget::changeVs30InferredEnable);


}

bool Vs30Widget::outputCitation(QJsonObject &jsonObject){
    QJsonObject outputToJsonObj;
    m_vs30.outputToJSON(outputToJsonObj);
    QString vs30Type = outputToJsonObj["Type"].toString();
    if (vs30Type.startsWith("Thompson VS30 Map (2022)")){
        jsonObject.insert("citation", QString("Thompson, E.M., 2022, An Updated Vs30 Map for California with Geologic and Topographic Constraints (ver. 2.0, October 2022): U.S. Geological Survey data release, https://doi.org/10.5066/F7JQ108S."));
    }
    if (vs30Type.startsWith("Thompson VS30 Map (2018)")){
        jsonObject.insert("citation", QString("Thompson, E.M., 2018, An Updated Vs30 Map for California with Geologic and Topographic Constraints: U.S. Geological Survey data release."));
    }
    if (vs30Type.startsWith("CGS/Wills VS30 Map (2015)")){
        jsonObject.insert("citation", QString("Wills, C. J., Gutierrez, C. I., Perez, F. G., & Branum, D. M. (2015). A next generation VS 30 map for California based on geology and topography. Bulletin of the Seismological Society of America, 105(6), 3083-3091."));
    }
    if (vs30Type.startsWith("CGS/Wills Site Classification Map (2006)")){
        jsonObject.insert("citation", QString("Wills, C. J., & Clahan, K. B. (2006). Developing a map of geologically defined site-condition categories for California. Bulletin of the Seismological Society of America, 96(4A), 1483-1501."));
    }
    if (vs30Type.startsWith("Global Vs30 from Topographic Slope (Wald & Allen 2008)")){
        jsonObject.insert("citation", QString("Wald, D. J., & Allen, T. I. (2007). Topographic slope as a proxy for seismic site conditions and amplification. Bulletin of the Seismological Society of America, 97(5), 1379-1395."));
    }

	return true;
}
