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

#include "SiteConfig.h"

SiteConfig::SiteConfig(QObject *parent) : QObject(parent)
{
    theType = SiteType::Grid;
    theSite.location().set(0.0, 0.0);
}


Site &SiteConfig::site()
{
    return theSite;
}


SiteGrid &SiteConfig::siteGrid()
{
    return theSiteGrid;
}


SiteScatter &SiteConfig::siteScatter()
{
    return theSiteScatter;
}


SiteConfig::SiteType SiteConfig::getType() const
{
    return theType;
}


void SiteConfig::setType(const SiteType &type)
{
    if(theType != type)
    {
        theType = type;
        emit typeChanged(theType);
    }
}


bool SiteConfig::outputToJSON(QJsonObject &jsonObject)
{
    if(theType == SiteType::Single)
        theSite.outputToJSON(jsonObject);
    else if(theType == SiteType::Grid)
        theSiteGrid.outputToJSON(jsonObject);
    else
        theSiteScatter.outputToJSON(jsonObject);

    return true;
}


bool SiteConfig::inputFromJSON(QJsonObject &jsonObject)
{
    // the location is read first, so invalid input does not change the type
    QString type = jsonObject["Type"].toString();
    if (type == "SingleLocation"){
        if (!theSite.inputFromJSON(jsonObject))
            return false;
        this->setType(SiteType::Single);
    } else if (type == "Grid"){
        if (!theSiteGrid.inputFromJSON(jsonObject))
            return false;
        this->setType(SiteType::Grid);
    } else {
        return false;
    }

    return true;
}


void SiteConfig::reset(void)
{
    theType = SiteType::Grid;
    theSite.location().set(0.0, 0.0);
}

