/*
  Q Light Controller Plus
  liveinputspanel.h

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

#ifndef LIVEINPUTSPANEL_H
#define LIVEINPUTSPANEL_H

#include <QPointer>
#include <QStringList>
#include <QWidget>
#include <functional>

#include "qlcui_export.h"

class LiveInputListener;
class QTreeWidgetItem;
class QTreeWidget;
class QPushButton;
class QCheckBox;
class QComboBox;
class QSpinBox;
class QTimer;
class QLabel;
class QMenu;
class Doc;

/** @addtogroup ui_io
 * @{
 */

/**
 * Connections' Live inputs (docs/design/LIVE_INPUTS.md): whether this
 * computer listens and to whom, the show's list with each row's meter and
 * whose mic it is, and what is arriving that no row wants. A part of the Show
 * control & sync page.
 *
 * Its meters move only while it is on screen.
 */
class QLC_UI_EXPORT LiveInputsPanel final : public QWidget
{
    Q_OBJECT

public:
    explicit LiveInputsPanel(Doc *doc, QWidget *parent = nullptr);

    /** The listener (the App's); without one nothing can be switched on. */
    void setListener(LiveInputListener *listener);

    /** One line for Connections ▸ Devices: "Off", "Port 53200 · 12 of 14 heard". */
    QString summary() const;

    /** Pick row @p name in the list. */
    void select(const QString &name);

    /** Fill @p menu with the show's targets, ticked where @p mic is theirs. A
     *  click is done at once. */
    static void fillTargetsMenu(QMenu *menu, Doc *doc, const QString &mic);
    /** Fill @p menu with the list's names, ticked where in @p mics; @p to is
     *  told the new ones. */
    static void fillMicsMenu(QMenu *menu, Doc *doc, const QStringList &mics,
                             const std::function<void(const QStringList &)> &to);
    /** @p mics as a button says them: "Elphaba, Hand-held 2", "None". */
    static QString micsText(const QStringList &mics);

signals:
    void summaryChanged();

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private slots:
    void slotListenerChanged();
    void slotListChanged();
    void slotSelectionChanged();
    void slotTick();
    void slotAdd();
    void slotAddAll();
    void slotNew();
    void slotEdit();
    void slotRemove();
    void slotListMenu(const QPoint &pos);

private:
    QWidget *buildListen();
    QWidget *buildList();
    QWidget *buildStrays();
    void fillNetworks();
    /** The rows and their words again; the picked one stays picked. */
    void rebuildList();
    void updateMeters();
    void updateStrays();
    /** Add the strays at @p addresses; a target of the same name gets the mic. */
    void addStrays(const QStringList &addresses);
    /** The picked row, or -1. */
    int current() const;
    void letGoOfTry();
    void checkSummary();

    Doc *m_doc;
    QPointer<LiveInputListener> m_listener;
    bool m_updating = false;

    QCheckBox *m_on = nullptr;
    QSpinBox *m_port = nullptr;
    QComboBox *m_from = nullptr;
    QLabel *m_where = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_refused = nullptr;

    QTreeWidget *m_list = nullptr;
    QPushButton *m_new = nullptr;
    QPushButton *m_edit = nullptr;
    QPushButton *m_whose = nullptr;
    QPushButton *m_remove = nullptr;
    QPushButton *m_try = nullptr;
    QString m_trying;

    QTreeWidget *m_strays = nullptr;
    QPushButton *m_add = nullptr;
    QPushButton *m_addAll = nullptr;

    QTimer *m_timer;
    int m_ticks = 0;
    QString m_lastSummary;
};

/** @} */

#endif
