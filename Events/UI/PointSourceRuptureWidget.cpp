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

// Written by: Stevan Gavrilovic

#include "PointSourceRuptureWidget.h"
#include "HBoxFormLayout.h"
#include "PointSourceRupture.h"

PointSourceRuptureWidget::PointSourceRuptureWidget(QWidget *parent, Qt::Orientation orientation) : SimCenterAppWidget(parent)
{

    this->m_magnitudeBox = new QDoubleSpinBox(this);
    this->m_magnitudeBox->setRange(4.5, 9.0);
    this->m_magnitudeBox->setDecimals(3);
    this->m_magnitudeBox->setSingleStep(0.001);
    //FMK this->m_magnitudeBox->setMinimumWidth(200);

    QVBoxLayout* siteBoxLayout = new QVBoxLayout(this);
    siteBoxLayout->setContentsMargins(0,0,0,0);
    // siteBoxLayout->setMargin(0);

    QHBoxLayout* magnitudeLayout = new QHBoxLayout();

    QLabel* magLabel = new QLabel(tr("Magnitude:"),this);
    auto hspacer = new QSpacerItem(0,0,QSizePolicy::Expanding, QSizePolicy::Minimum);

    magnitudeLayout->addWidget(magLabel);
    magnitudeLayout->addWidget(m_magnitudeBox);
    magnitudeLayout->addItem(hspacer);

    this->m_locationGroupBox = new QGroupBox(tr("Location"));
    this->m_locationGroupBox->setContentsMargins(0,0,0,0);
    this->m_locationGroupBox->setFlat(true);

    this->m_latitudeBox = new QDoubleSpinBox(this->m_locationGroupBox);
    this->m_latitudeBox->setRange(-90.0, 90.0);
    this->m_latitudeBox->setDecimals(3);
    this->m_latitudeBox->setSingleStep(0.1);

    this->m_longitudeBox = new QDoubleSpinBox(this->m_locationGroupBox);
    this->m_longitudeBox->setRange(-180.0, 180.0);
    this->m_longitudeBox->setDecimals(3);
    this->m_longitudeBox->setSingleStep(0.1);

    this->m_depthBox = new QDoubleSpinBox(this->m_locationGroupBox);
    this->m_depthBox->setRange(0.0, 100.0);
    this->m_depthBox->setDecimals(3);
    this->m_depthBox->setSingleStep(0.01);


    HBoxFormLayout* locationFormLayout = new HBoxFormLayout(this->m_locationGroupBox);
    locationFormLayout->setContentsMargins(0,10,0,10);
    locationFormLayout->addField(tr("Latitude:"), this->m_latitudeBox);
    locationFormLayout->addField(tr("Longitude:"), this->m_longitudeBox);
    locationFormLayout->addField(tr("Depth:"), this->m_depthBox);


    this->m_geometryGroupBox = new QGroupBox(tr("Geometry"));
    this->m_geometryGroupBox->setContentsMargins(0,0,0,0);
    this->m_geometryGroupBox->setFlat(true);

    this->m_dipBox = new QDoubleSpinBox(this->m_geometryGroupBox);
    this->m_dipBox->setRange(0.0, 90.0);
    this->m_dipBox->setDecimals(2);
    this->m_dipBox->setSingleStep(0.01);

    this->m_rakeBox = new QDoubleSpinBox(this->m_geometryGroupBox);
    this->m_rakeBox->setRange(-180.0, 180.0);
    this->m_rakeBox->setDecimals(2);
    this->m_rakeBox->setSingleStep(0.01);

    HBoxFormLayout* geometryFormLayout = new HBoxFormLayout(this->m_geometryGroupBox);
    geometryFormLayout->setContentsMargins(0,10,0,10);
    geometryFormLayout->addField(tr("Average Dip:"), this->m_dipBox);
    geometryFormLayout->addField(tr("Average Rake:"), this->m_rakeBox);

    auto smallVSpacer = new QSpacerItem(0,10);
    auto VSpacer = new QSpacerItem(0,0,QSizePolicy::Minimum,QSizePolicy::Expanding);

    siteBoxLayout->addItem(smallVSpacer);
    siteBoxLayout->addLayout(magnitudeLayout);
    siteBoxLayout->addWidget(this->m_locationGroupBox);
    siteBoxLayout->addWidget(this->m_geometryGroupBox);
    siteBoxLayout->addItem(VSpacer);

    this->setLayout(siteBoxLayout);

    //We need to set initial values
    RuptureLocation location(37.9, -122.3);
    m_eqRupture = new PointSourceRupture(6.0, location, 0.0, 90.0, this);

    this->m_magnitudeBox->setValue(m_eqRupture->magnitude());
    this->m_latitudeBox->setValue(this->m_eqRupture->location().latitude());
    this->m_longitudeBox->setValue(this->m_eqRupture->location().longitude());
    this->m_depthBox->setValue(this->m_eqRupture->location().depth());

    this->m_dipBox->setValue(this->m_eqRupture->averageDip());
    this->m_rakeBox->setValue(this->m_eqRupture->averageRake());

    //Now, we will connect the ui to the data
    this->setupConnections();
}


void PointSourceRuptureWidget::setLocation(const double latitude, const double longitude)
{
    m_eqRupture->location().set(latitude,longitude);
}


PointSourceRupture* PointSourceRuptureWidget::getRuptureSource() const
{
    return m_eqRupture;
}


void PointSourceRuptureWidget::setupConnections()
{
    //Connecting magnitude
    connect(this->m_magnitudeBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this->m_eqRupture, &PointSourceRupture::setMagnitude);

    connect(this->m_eqRupture, &PointSourceRupture::magnitudeChanged,
            this->m_magnitudeBox, &QDoubleSpinBox::setValue);

    //Connecting latitude
    connect(this->m_latitudeBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &this->m_eqRupture->location(), &Location::setLatitude);

    connect(&this->m_eqRupture->location(), &Location::latitudeChanged,
            this->m_latitudeBox, &QDoubleSpinBox::setValue);

    //Connecting longitude
    connect(this->m_longitudeBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &this->m_eqRupture->location(), &Location::setLongitude);

    connect(&this->m_eqRupture->location(), &Location::longitudeChanged,
            this->m_longitudeBox, &QDoubleSpinBox::setValue);

    //Connecting depth
    connect(this->m_depthBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &this->m_eqRupture->location(), &RuptureLocation::setDepth);

    connect(&this->m_eqRupture->location(), &RuptureLocation::depthChanged,
            this->m_depthBox, &QDoubleSpinBox::setValue);

    //Connecting dip
    connect(this->m_dipBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this->m_eqRupture, &PointSourceRupture::setAverageDip);

    connect(this->m_eqRupture, &PointSourceRupture::dipChanged,
            this->m_dipBox, &QDoubleSpinBox::setValue);

    //Connecting rake
    connect(this->m_rakeBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this->m_eqRupture, &PointSourceRupture::setAverageRake);

    connect(this->m_eqRupture, &PointSourceRupture::rakeChanged,
            this->m_rakeBox, &QDoubleSpinBox::setValue);
}

bool PointSourceRuptureWidget::outputToJSON(QJsonObject &jsonObject)
{
    QJsonObject EqRupture;
    EqRupture["Type"] = "PointSource";
    EqRupture["Magnitude"] = m_magnitudeBox->value();
    EqRupture["AverageDip"] = m_dipBox->value();
    EqRupture["AverageRake"] = m_rakeBox->value();
    QJsonObject location;
    location["Depth"] = m_depthBox->value();
    location["Latitude"] = m_latitudeBox->value();
    location["Longitude"] = m_longitudeBox->value();
    EqRupture.insert("Location",location);

    jsonObject.insert("EqRupture", EqRupture);
    return true;
}


bool PointSourceRuptureWidget::inputFromJSON(QJsonObject &jsonObject)
{
    QJsonObject EqRupture = jsonObject["EqRupture"].toObject();
    if (EqRupture.contains("Location") && !EqRupture["Location"].isObject()){
        this->errorMessage("Earthquake Rupture: point source \"Location\" is not a JSON object");
        return false;
    }
    QJsonObject location = EqRupture["Location"].toObject();

    // a number within the spin box range, a missing key leaves its input unchanged
    auto isValid = [](QJsonObject& obj, const QString& key, QDoubleSpinBox* box) -> bool {
        if (!obj.contains(key))
            return true;
        return obj[key].isDouble() && obj[key].toDouble() >= box->minimum() && obj[key].toDouble() <= box->maximum();
    };
    auto setValue = [](QJsonObject& obj, const QString& key, QDoubleSpinBox* box) {
        if (obj.contains(key))
            box->setValue(obj[key].toDouble());
    };
    if (!isValid(EqRupture, "Magnitude", m_magnitudeBox) || !isValid(EqRupture, "AverageDip", m_dipBox)
        || !isValid(EqRupture, "AverageRake", m_rakeBox) || !isValid(location, "Depth", m_depthBox)
        || !isValid(location, "Latitude", m_latitudeBox) || !isValid(location, "Longitude", m_longitudeBox)){
        this->errorMessage("Earthquake Rupture: point source Magnitude, AverageDip, AverageRake and Location Depth, Latitude & Longitude need to be numbers within the ranges of their inputs");
        return false;
    }

    setValue(EqRupture, "Magnitude", m_magnitudeBox);
    setValue(EqRupture, "AverageDip", m_dipBox);
    setValue(EqRupture, "AverageRake", m_rakeBox);
    setValue(location, "Depth", m_depthBox);
    setValue(location, "Latitude", m_latitudeBox);
    setValue(location, "Longitude", m_longitudeBox);

    return true;
}