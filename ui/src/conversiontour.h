/*
  Q Light Controller Plus
  conversiontour.h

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

#ifndef CONVERSIONTOUR_H
#define CONVERSIONTOUR_H

#include <QFrame>
#include <QIcon>
#include <QList>
#include <QPointer>
#include <QStringList>

#include <functional>

#include "qlcui_export.h"

class QHBoxLayout;
class QPushButton;
class QTabWidget;
class QLabel;
class QTimer;
class QWidget;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * What changed, for someone whose QLC+ show just moved to the qlcconsole
 * view (docs/design/QLC_CONVERSION.md): five short steps in a card above the
 * tabs, each opening the real tab it is about and marking it.
 *
 *  - It reads the show and changes nothing in it.
 *  - Shown once on a computer, after the switch (App::switchFromClassic());
 *    Done and Skip both count as seen. Settings ▸ Appearance ▸ Show Tips Again
 *    and the Help's "Coming from QLC+ 4" page bring it back.
 *  - Done goes back to the tab it started from; Skip, and being put away,
 *    stay on the tab in front.
 *  - Never a dialog, never takes the keyboard, and gone the moment the show
 *    leaves Design or a list runs (the stay check): then it is not counted
 *    as seen.
 */
class QLC_UI_EXPORT ConversionTour final : public QFrame
{
    Q_OBJECT

public:
    struct Step
    {
        QString title;
        QString text;           //!< rich text
        QString more;           //!< rich text under the icons, when it has them
        QIcon moreIcon;         //!< beside @a more
        QString open;           //!< the tab it opens, by identity (tabData)
        QStringList tabs;       //!< the tabs it marks, likewise
        QString clear;          //!< a control on that tab the card stays above (objectName)
        QString group;          //!< the fixture group whose two icons it shows
        QIcon before, after;    //!< its icon in Classic QLC+, and here
    };

    /** @p tabs is the main window's tab widget; the card sits above its bar. */
    explicit ConversionTour(QTabWidget *tabs, QWidget *parent);

    /** The steps for @p doc's show. @p qlccFile: the .qlcc it is saved in, or
     *  empty; @p qxwFile: the .qxw it was saved from, or empty. */
    static QList<Step> stepsFor(Doc *doc, const QString &qlccFile, const QString &qxwFile);

    /** It has been read, or skipped, on this computer. */
    static bool seen();
    static void setSeen(bool on);
    static QString seenKey();

    void start(const QList<Step> &steps);
    bool isRunning() const { return !m_steps.isEmpty(); }
    int step() const { return m_at; }
    /** May it stay on screen? Asked twice a second while it shows. */
    void setStayCheck(const std::function<bool()> &check) { m_mayStay = check; }

    /** How a step brings its tab to the front: given its identity. Without
     *  one the steps only mark. */
    void setOpener(const std::function<void(const QString &)> &opener) { m_opener = opener; }

    /** The tab this step opens. */
    QString openTab() const;
    /** The tabs marked now. */
    QStringList markedTabs() const;
    QString text() const;
    QPushButton *nextButton() const { return m_next; }
    QPushButton *backButton() const { return m_back; }
    QPushButton *skipButton() const { return m_skip; }

public slots:
    void next();
    void back();
    void skip();
    /** Put away unseen. */
    void withdraw();
    /** withdraw(), when it may not stay. */
    void check();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showStep();
    void place();
    void open(const QString &tab);
    void finish();

    QPointer<QTabWidget> m_tabs;
    QWidget *m_marks = nullptr;     ///< the outlines over the tab bar
    QList<Step> m_steps;
    int m_at = 0;
    std::function<bool()> m_mayStay;
    std::function<void(const QString &)> m_opener;
    QString m_from;                 ///< the tab in front when it started

    QLabel *m_count = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_text = nullptr;
    QFrame *m_icons = nullptr;
    QLabel *m_before = nullptr;
    QLabel *m_after = nullptr;
    QLabel *m_group = nullptr;
    QLabel *m_more = nullptr;
    QLabel *m_moreIcon = nullptr;
    QPushButton *m_skip = nullptr;
    QPushButton *m_back = nullptr;
    QPushButton *m_next = nullptr;
    QTimer *m_timer = nullptr;
};

/** @} */

#endif
