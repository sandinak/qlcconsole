/*
  Q Light Controller Plus - qlcconsole
  newboarddialog.h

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

#ifndef DESKSETUPWINDOW_H

#ifndef NEWBOARDDIALOG_H
#define NEWBOARDDIALOG_H

#include <QDialog>
#include <QString>
#include <QStringList>

#include "qlcui_export.h"

class Doc;
class QButtonGroup;
class QLabel;
class QPushButton;
class QRadioButton;

/** @addtogroup ui_io
 * @{
 */

/**
 * "Set up APC40 on this computer?" (board Q398 A): a control surface this
 * computer has not seen before is plugged in. The layouts that fit it are
 * listed, the default one preselected. Set Up sets it up with the layout
 * picked; Not Now leaves it (it asks again the next time it is plugged in);
 * Never for This Board remembers, on this computer, that it is not to be
 * set up by itself (Connections ▸ Control surfaces, its row, still sets it
 * up). Not modal: the show stays usable. One window per device.
 */
class QLC_UI_EXPORT NewBoardDialog final : public QDialog
{
    Q_OBJECT

public:
    enum Answer { Pending, SetUp, NotNow, Never };

    NewBoardDialog(Doc *doc, const QString &plugin, const QString &device, const QString &defaultLayout,
                   const QStringList &layouts, QWidget *parent = nullptr);

    /** Open the window (a second ask for the same device raises the first). */
    static NewBoardDialog *ask(Doc *doc, QWidget *parent, const QString &plugin, const QString &device,
                               const QString &defaultLayout, const QStringList &layouts);

    QString device() const { return m_device; }
    /** The layouts offered, in order; the checked one. */
    QStringList layouts() const { return m_layouts; }
    QString pickedLayout() const;
    Answer answer() const { return m_answer; }

public slots:
    void setUp();
    void notNow();
    void never();

private:
    Doc *m_doc;
    QString m_plugin, m_device;
    QStringList m_layouts;
    QButtonGroup *m_group;
    Answer m_answer = Pending;
};

/** @} */

#endif
