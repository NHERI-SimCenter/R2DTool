/* *****************************************************************************
Copyright (c) 2016-2017, The Regents of the University of California (Regents).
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

// Written: Stevan Gavrilovic

#include "Site.h"

Site::Site(QObject *parent) : QObject(parent)
{
    this->setLocation(0.0, 0.0);
}


Site::Site(double latitude, double longitude, QObject *parent) : QObject(parent)
{
    this->setLocation(latitude, longitude);
}


void Site::setLocation(double latitude, double longitude)
{
    this->m_location.set(latitude, longitude);
}


Location &Site::location()
{
    return this->m_location;
}


bool Site::outputToJSON(QJsonObject &jsonObject)
{
    jsonObject.insert("Type","SingleLocation");
    QJsonObject locationJson;

    locationJson.insert("Latitude", this->location().latitude());
    locationJson.insert("Longitude", this->location().longitude());
    jsonObject.insert("Location", locationJson);

    return true;
}


bool Site::inputFromJSON(QJsonObject &jsonObject)
{
    QJsonObject locationJson = jsonObject["Location"].toObject();
    if (!locationJson["Latitude"].isDouble() || !locationJson["Longitude"].isDouble())
        return false;

    double latitude = locationJson["Latitude"].toDouble();
    double longitude = locationJson["Longitude"].toDouble();
    if (latitude < -90.0 || latitude > 90.0 || longitude < -180.0 || longitude > 180.0)
        return false;

    this->setLocation(latitude, longitude);
    return true;
}


void Site::reset(void)
{

}

