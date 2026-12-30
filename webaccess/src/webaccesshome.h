/*
  Q Light Controller Plus - qlcconsole
  webaccesshome.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#ifndef WEBACCESSHOME_H
#define WEBACCESSHOME_H

#include <QString>

/** @addtogroup webaccess Web access
 * @{
 */

/**
 * The page at the plain web address: a button for each phone page. It was
 * the Virtual Console's page, which isn't made for a phone and had no way to
 * the pages that are. That one is a link down, at oldPagePath().
 */
class WebAccessHome final
{
public:
    enum Visitor
    {
        Anyone,         //!< every page
        CrewNetwork,    //!< Crew, Spotter and Stage manager: all a phone there gets
        FirstAdmin      //!< -wa before anybody has an account: only Configuration opens
    };

    static QString html(Visitor who);

    /** Where the Virtual Console's page went: with Load project, Simple Desk
     *  and Configuration on it */
    static QString oldPagePath() { return QStringLiteral("/virtualConsole"); }
};

/** @} */

#endif
