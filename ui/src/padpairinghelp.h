/*
  Q Light Controller Plus - qlcconsole
  padpairinghelp.h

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

#ifndef PADPAIRINGHELP_H
#define PADPAIRINGHELP_H

#include <QDialog>
#include <QPointer>
#include <QString>
#include <QStringList>

#include "qlcui_export.h"

class QLCIOPlugin;
class Doc;
class QLabel;
class QPushButton;

/** @addtogroup ui UI
 * @{
 */

/**
 * "How to Connect…" on the line that says a game controller is not
 * connected (InputDeviceNotices): how that pad is woken, how it is paired
 * over Bluetooth with this computer, and what else to try. It stays beside
 * the main window (never modal: the show runs on) and says, live, when the
 * pad is here.
 */
class QLC_UI_EXPORT PadPairingHelp final : public QDialog
{
    Q_OBJECT

public:
    /** The computer the steps are for. */
    enum Platform { Mac, Windows, Linux };
    static Platform thisPlatform();

    /** Opens it for the pad universe @p universe waits for (UINT_MAX: any
     *  pad of @p kind, wanted by no universe); the one already open is
     *  brought to the front for it. */
    static PadPairingHelp *open(Doc *doc, QWidget *parent, quint32 universe,
                                const QString &device, const QString &kind);

    PadPairingHelp(Doc *doc, quint32 universe, const QString &device, const QString &kind,
                   Platform platform, QWidget *parent = nullptr);

    /** "dualsense", "dualshock4" or "xbox" (PadNames::kindKey()) for a pad
     *  that is away, from its line's name and its input profile's; empty
     *  when neither says (a MIDI board, a joystick). */
    static QString kindOf(const QString &device, const QString &profile);
    /** The kind of the game controller on @p plugin's input @p line: as the
     *  plugin says it, else by its name; empty when neither says, or it is
     *  no game controller. */
    static QString kindOfLine(QLCIOPlugin *plugin, quint32 line);
    /** A game controller of @p kind is connected here now. */
    static bool isKindHere(const Doc *doc, const QString &kind);
    /** "DualSense", "DualShock 4", "Xbox controller"; "controller" for no
     *  kind. */
    static QString shortName(const QString &kind);

    /** The numbered steps that pair a pad of @p kind; empty for no kind. */
    static QStringList steps(const QString &kind, Platform platform);
    /** What opens the Bluetooth settings there; empty where nothing does. */
    static QString settingsUrl(Platform platform);

    quint32 universe() const { return m_universe; }

private slots:
    void updateStatus();
    void useIt();

private:
    QPointer<Doc> m_doc;
    quint32 m_universe;
    QString m_device;
    QString m_kind;
    QLabel *m_status;
    QPushButton *m_use;
    /** The pad here that could stand in ("Use It"). */
    QString m_offerPlugin;
    QString m_offerDevice;
};

/** @} */

#endif
