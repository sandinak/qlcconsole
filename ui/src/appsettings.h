/*
  Q Light Controller Plus
  appsettings.h

  Copyright (c) Massimo Callegari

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

#ifndef APPSETTINGS_H
#define APPSETTINGS_H

#include <QDialog>
#include <QList>
#include <QStringList>

class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class SettingsPage;
class SettingsSidebar;
class SystemTuningPage;
class App;

/** @addtogroup ui UI
 * @{
 */

/**
 * Settings: one window (the owner, 2026-12-27). Its pages are a tree of
 * three tops, by where a setting is kept, never by who asked for it, and
 * what belongs to the whole of one is on its own page:
 *
 * - qlcconsole: how this person likes the app, in every show;
 * - This Computer: what this machine is, is allowed and does, whatever the
 *   show (headed by the computer's name);
 * - This Show: saved in the show and going where it goes (headed by the
 *   show's file). Read-only while the show runs in Operate, but for its
 *   networks and its web pages: that is where held output is let go, and
 *   where a phone that can't reach its page is put right.
 *
 * Each setting is in one place. A change applies as it is made; one off its
 * default is marked (SettingsPage), counted beside its page and gathered by
 * Changed Only. The search looks through every page.
 */
class AppSettings : public QDialog
{
    Q_OBJECT

public:
    AppSettings(App *app, QWidget *parent = nullptr);
    ~AppSettings();

    /** The pages, in the sidebar's order (alphabetical under each top):
     *  "app", then "ai", "appearance", "editing"; "computer", then
     *  "surfaces", "network", "performance", "updates"; "show", then "crew",
     *  "hazards", "operate", "output", "shownetwork", "tabs", "teaching",
     *  "webpages" */
    QStringList pageIds() const;
    /** Page @a id's rows, or null */
    SettingsPage *page(const QString &id) const;
    QString pageTitle(const QString &id) const;
    /** Open it on @a id, at the top or at its box named @a section (its
     *  objectName); an unknown page leaves it as it is */
    void showPage(const QString &id, const QString &section = QString());
    /** The page in front; empty while a search or Changed Only is on */
    QString currentPage() const;
    /** The page a search was started from, or the one in front */
    QString lastPage() const { return m_lastPage; }

    /** Search every page (the box at the top); empty ends it */
    void search(const QString &words);
    /** Only what is off its default, from every page */
    void showChangedOnly(bool on);
    /** How many settings are off their defaults */
    int changedCount() const;

    SettingsSidebar *sidebar() const { return m_sidebar; }

public slots:
    /** What is typed and not yet taken is taken, whichever way it closes */
    void done(int result) override;

protected:
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    /** Every page from the settings again, and what the show or the mode
     *  changes: the headings, what is read-only */
    void refresh();
    void updateChanged();
    void updateView();
    /** What is under each page in the sidebar, from the pages */
    void updateSections();

private:
    /** Bring the box picked in the sidebar to the top, and outline it */
    void showPickedSection();

    struct PageEntry
    {
        QString id;
        QString title;
        QString group;
        SettingsPage *page = nullptr;
        /** The page under its title */
        QWidget *frame = nullptr;
        QLabel *line = nullptr;
    };

    /** The window: the sidebar, the search, the pages, Close */
    void buildFrame();
    /** A top, and its own page @a id; the pages added next are under it */
    void addGroup(const QString &id, const QString &title);
    SettingsPage *addPage(const QString &id, const QString &title, SettingsPage *page = nullptr);
    /** The groups and their pages into the sidebar and the window */
    void layOutPages();
    /** Opens as large as its pages like, never larger than the screen */
    void fitToScreen();

    /** The three tops' own pages: how it starts and saves; the sounds this
     *  computer makes; how this show takes a GO */
    void buildApp();
    void buildComputer();
    void buildShow();
    void buildAppearance();
    void buildEditing();
    void buildAi();
    void buildPerformance();
    void buildNetwork();
    /** The name and password of the Wi-Fi phones join: this computer's,
     *  never the show's */
    void buildPhonesWifi(SettingsPage *page);
    void buildSurfaces();
    void buildUpdates();
    void buildOperate();
    void buildOutput();
    void buildShowNetwork();
    void buildHazards();
    void buildCrew();
    void buildTeaching();
    void buildTabs();
    /** On or off, who gets every page, the network phones join: the show's
     *  (the owner, 2026-12-29: on This Computer they changed as another show
     *  was opened) */
    void buildWebPages();
    void bindLevels();

    /** The networks as typed: what is wrong is said under them */
    bool validateRigNetworks();
    /** ...and, while they parse, the show's */
    void applyRigNetworks();
    /** Send wherever this computer is, asked first and never saved -- or,
     *  while that is in force, check the network again */
    void transmitAnyway();
    void updateTransmitAnywayButton();
    /** Output held on a network the show hasn't got: add it, asked first */
    void allowDmxHere();
    void updateAllowHereButton();
    /** The network the show's QR codes send phones to (empty: Automatic) */
    void setPhonesNetwork(const QString &network);
    /** The ticks of Send DMX on: this computer's connections as they are
     *  now, one that is off and not here too */
    void updateSendOn();
    /** One of them ticked or not; off is asked first while the show runs */
    void sendOn(const QString &iface, bool on);
    static QString sendOnName(const QString &iface) { return QStringLiteral("settingsSendOn_%1").arg(iface); }
    /** Bring QLC+ 4's settings over (asks) */
    void bringOverQlcPlus();
    void applyUpdateHold();
    /** Take what is typed and not yet taken, on every page */
    void commitPages();

private:
    App *m_app;
    QString m_group;                ///< the group addPage() adds to
    QList<QPair<QString, QString> > m_groups;       ///< id, heading
    QList<PageEntry> m_pages;
    SettingsSidebar *m_sidebar = nullptr;
    QLineEdit *m_search = nullptr;
    QPushButton *m_changedOnly = nullptr;
    QScrollArea *m_scroll = nullptr;
    QVBoxLayout *m_pageLayout = nullptr;
    QLabel *m_nothing = nullptr;    ///< a search that finds nothing says so
    /** The page to go back to when a search ends */
    QString m_lastPage;
    /** The box of that page picked in the sidebar; empty: the page itself */
    QString m_section;
    /** PINs set since this window opened: not asked for again here */
    QStringList m_pinsSetHere;
    /** Another show is taking this one's place: what is typed is dropped */
    bool m_showGone = false;

    SystemTuningPage *m_performance = nullptr;
    QLineEdit *m_rigNetworksEdit = nullptr;
    /** The networks' text as last read or taken: anything else is being typed */
    QString m_rigNetworksTaken;
    QLabel *m_rigNetworksError = nullptr;
    QWidget *m_sendOn = nullptr;
    QPushButton *m_transmitAnywayButton = nullptr;
    QPushButton *m_allowHereButton = nullptr;
    QLabel *m_printAgain = nullptr;
    QLabel *m_wifiWarning = nullptr;
    QDateEdit *m_updateHoldFrom = nullptr;
    QDateEdit *m_updateHoldUntil = nullptr;
};

/** @} */

#endif
