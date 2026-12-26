/*
  Q Light Controller Plus
  vchazards.h

  Copyright (C) Branson Matheson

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

#ifndef VCHAZARDS_H
#define VCHAZARDS_H

#include "vcwidget.h"

class HazardPanel;

#define KXMLQLCVCHazards QStringLiteral("Hazards")

/** @addtogroup ui_vc_widgets
 * @{
 */

/**
 * The show's hazards and their spotters on the Virtual Console (0.7): the
 * rows of the Run tab's side column (HazardPanel), and Lock Out Hazards. It
 * shows and it locks out; it never arms, fires or unlocks one, so a page
 * handed to somebody can't make anything dangerous happen.
 *
 * Nothing to set: it shows every hazard and every spotter, whatever its size.
 */
class VCHazards final : public VCWidget
{
    Q_OBJECT
    Q_DISABLE_COPY(VCHazards)

public:
    VCHazards(QWidget *parent, Doc *doc);

    void setID(quint32 id) override;
    HazardPanel *panel() const { return m_panel; }

    VCWidget *createCopy(VCWidget *parent) const override;
    void editProperties() override;
    /** Shows only: no input, so nothing to light */
    void updateFeedback() override {}

    bool loadXML(QXmlStreamReader &root) override;
    bool saveXML(QXmlStreamWriter *doc) override;

protected:
    void enableWidgetUI(bool enable) override;
    void resizeEvent(QResizeEvent *ev) override;

protected slots:
    void slotModeChanged(Doc::Mode mode) override;

private:
    /** Every row in view: details go first, then the rows pair up */
    void fit();

    HazardPanel *m_panel;
    class QLabel *m_none;       //!< a show without hazards says so
};

/** @} */

#endif
