/*
  Q Light Controller Plus
  appsettings.cpp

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

#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSysInfo>
#include <QVBoxLayout>

#include <algorithm>

#include "appsettings.h"
#include "settingspage.h"
#include "settingssidebar.h"
#include "systemtuningpage.h"
#include "showoperate.h"
#include "treefold.h"
#include "outputrulekeeper.h"
#include "teachingsettings.h"
#include "inputoutputmap.h"
#include "showfeatures.h"
#include "apputil.h"
#include "doc.h"
#include "app.h"

namespace
{
const QString KApp = QStringLiteral("app");
const QString KComputer = QStringLiteral("computer");
const QString KShow = QStringLiteral("show");
}

AppSettings::AppSettings(App *app, QWidget *parent)
    : QDialog(parent)
    , m_app(app)
{
    Q_ASSERT(app != nullptr);
    setObjectName(QStringLiteral("settingsWindow"));
    setWindowTitle(tr("Settings"));
    setProperty("helpTopic", QStringLiteral("settings.md"));

    buildFrame();

    addGroup(KApp, tr("qlcconsole"));
    buildApp();
    buildAppearance();
    buildEditing();
    buildAi();
    addGroup(KComputer, tr("This Computer"));
    buildComputer();
    buildPerformance();
    buildNetwork();
    buildSurfaces();
    buildUpdates();
    addGroup(KShow, tr("This Show"));
    buildShow();
    buildOperate();
    buildOutput();
    buildShowNetwork();
    buildHazards();
    buildCrew();
    buildTeaching();
    buildTabs();
    layOutPages();

    bindLevels();
    updateSections();
    refresh();
    showPage(KApp);

    /* A page also changes from outside: a phone, a board, the Run tab. */
    Doc *doc = m_app->doc();
    connect(doc, &Doc::modeChanged, this, &AppSettings::refresh);
    connect(doc, &Doc::loaded, this, &AppSettings::refresh);
    connect(doc->operateSettings(), &ShowOperate::settingsChanged, this, &AppSettings::refresh);
    connect(doc->teachingSettings(), &TeachingSettings::teachingChanged, this, &AppSettings::refresh);
    connect(ShowFeatures::instance(), &ShowFeatures::changed, this, &AppSettings::refresh);
    // Another show takes this one's place: these are not its settings.
    connect(doc, &Doc::clearing, this, [this]() {
        m_showGone = true;
        reject();
    });
    fitToScreen();
}

AppSettings::~AppSettings()
{
}

/*****************************************************************************
 * The window
 *****************************************************************************/

void AppSettings::buildFrame()
{
    QVBoxLayout *outer = new QVBoxLayout(this);
    QHBoxLayout *columns = new QHBoxLayout();
    columns->setSpacing(14);
    outer->addLayout(columns, 1);

    QVBoxLayout *left = new QVBoxLayout();
    columns->addLayout(left);
    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("settingsSearch"));
    m_search->setPlaceholderText(tr("Search all settings"));
    m_search->setAccessibleName(tr("Search all settings"));
    m_search->setClearButtonEnabled(true);
    left->addWidget(m_search);
    m_changedOnly = new QPushButton(this);
    m_changedOnly->setObjectName(QStringLiteral("settingsChangedOnly"));
    m_changedOnly->setCheckable(true);
    m_changedOnly->setAutoDefault(false);
    m_changedOnly->setToolTip(tr("Every setting that is off its default, from every page. For this show's "
                                 "settings the default is how a new show starts."));
    m_sidebar = new SettingsSidebar(this);
    QHBoxLayout *over = new QHBoxLayout();
    over->addWidget(m_changedOnly);
    over->addStretch(1);
    over->addWidget(new TreeFoldButtons(m_sidebar, this, [this]() { m_sidebar->unfoldAll(); },
                                        [this]() { m_sidebar->foldAll(); }));
    left->addLayout(over);
    left->addWidget(m_sidebar, 1);

    QWidget *host = new QWidget(this);
    host->setObjectName(QStringLiteral("settingsHost"));
    m_pageLayout = new QVBoxLayout(host);
    m_pageLayout->setContentsMargins(4, 0, 10, 0);
    m_pageLayout->setSpacing(18);
    m_scroll = AppUtil::verticalScroller(host, this);
    m_scroll->setObjectName(QStringLiteral("settingsScroll"));
    columns->addWidget(m_scroll, 1);
    m_nothing = new QLabel(host);
    m_nothing->setObjectName(QStringLiteral("settingsNothingFound"));
    m_nothing->setWordWrap(true);
    m_nothing->hide();

    QHBoxLayout *foot = new QHBoxLayout();
    QLabel *how = new QLabel(tr("Changes apply as you make them. Point at a setting for what it does."), this);
    how->setObjectName(QStringLiteral("settingsHow"));
    how->setWordWrap(true);
    AppUtil::setThemedText(how);
    foot->addWidget(how, 1);
    QDialogButtonBox *box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    // Return in a field takes what is typed there; it doesn't close the window.
    box->button(QDialogButtonBox::Close)->setAutoDefault(false);
    box->button(QDialogButtonBox::Close)->setDefault(false);
    connect(box, &QDialogButtonBox::rejected, this, &AppSettings::accept);
    foot->addWidget(box);
    outer->addLayout(foot);

    connect(m_sidebar, &SettingsSidebar::pageChosen, this, &AppSettings::showPage);
    connect(m_search, &QLineEdit::textChanged, this, &AppSettings::updateView);
    connect(m_changedOnly, &QPushButton::toggled, this, &AppSettings::updateView);
    QShortcut *find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, m_search, [this]() {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
}

void AppSettings::addGroup(const QString &id, const QString &title)
{
    m_group = id;
    m_groups << qMakePair(id, title);
    addPage(id, title);
}

void AppSettings::layOutPages()
{
    /* Alphabetical under each top, in the language it is read in (the
       owner, 2026-12-27). */
    QList<PageEntry> sorted;
    for (const auto &g : std::as_const(m_groups))
    {
        QList<PageEntry> here;
        PageEntry top;
        for (const PageEntry &e : std::as_const(m_pages))
        {
            if (e.id == g.first)
                top = e;
            else if (e.group == g.first)
                here << e;
        }
        std::stable_sort(here.begin(), here.end(), [](const PageEntry &a, const PageEntry &b) {
            return QString::localeAwareCompare(a.title, b.title) < 0;
        });
        m_sidebar->addHeading(g.first, g.second);
        m_pageLayout->addWidget(top.frame);
        sorted << top;
        for (const PageEntry &e : std::as_const(here))
        {
            m_sidebar->addPage(e.id, e.title);
            m_pageLayout->addWidget(e.frame);
        }
        sorted << here;
    }
    m_pages = sorted;
    m_pageLayout->addWidget(m_nothing);
    m_pageLayout->addStretch(1);
}

SettingsPage *AppSettings::addPage(const QString &id, const QString &title, SettingsPage *page)
{
    PageEntry e;
    e.id = id;
    e.title = title;
    e.group = m_group;
    e.frame = new QWidget(m_pageLayout->parentWidget());
    QVBoxLayout *col = new QVBoxLayout(e.frame);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(2);
    QLabel *head = new QLabel(title, e.frame);
    head->setObjectName(QStringLiteral("settingsPageTitle"));
    QFont f = head->font();
    f.setBold(true);
    f.setPointSizeF(f.pointSizeF() * 1.45);
    head->setFont(f);
    col->addWidget(head);
    e.line = new QLabel(e.frame);
    e.line->setObjectName(QStringLiteral("settingsPageLine"));
    e.line->setWordWrap(true);
    AppUtil::setThemedText(e.line);
    col->addWidget(e.line);
    col->addSpacing(8);
    e.page = page != nullptr ? page : new SettingsPage(e.frame);
    if (e.page->objectName().isEmpty())
        e.page->setObjectName(QStringLiteral("settingsPage_%1").arg(id));
    col->addWidget(e.page);
    m_pages << e;
    connect(e.page, &SettingsPage::changedCountChanged, this, &AppSettings::updateChanged);
    connect(e.page, &SettingsPage::sectionsChanged, this, &AppSettings::updateSections);
    return e.page;
}

void AppSettings::fitToScreen()
{
    const QWidget *anchor = parentWidget() != nullptr ? parentWidget()->window() : nullptr;
    const QScreen *on = anchor != nullptr ? anchor->screen() : screen();
    if (on == nullptr)
        return;
    // Room for the title bar, and for the main window to be seen behind it.
    const QSize room = on->availableGeometry().size() - QSize(40, 60);
    const int column = fontMetrics().averageCharWidth();
    resize(qMin(room.width(), m_sidebar->sizeHint().width() + column * 105),
           qMin(room.height(), fontMetrics().height() * 44));
}

QStringList AppSettings::pageIds() const
{
    QStringList ids;
    for (const PageEntry &e : m_pages)
        ids << e.id;
    return ids;
}

SettingsPage *AppSettings::page(const QString &id) const
{
    for (const PageEntry &e : m_pages)
        if (e.id == id)
            return e.page;
    return nullptr;
}

QString AppSettings::pageTitle(const QString &id) const
{
    for (const PageEntry &e : m_pages)
        if (e.id == id)
            return e.title;
    return QString();
}

void AppSettings::showPage(const QString &id, const QString &section)
{
    if (page(id) == nullptr)
        return;
    const bool another = id != currentPage();
    m_lastPage = id;
    m_section = section;
    {
        const QSignalBlocker search(m_search), changed(m_changedOnly), pages(m_sidebar);
        m_search->clear();
        m_changedOnly->setChecked(false);
        m_sidebar->setCurrentPage(id, section);
    }
    // A section of the page in front is scrolled to from where it is.
    if (another || section.isEmpty())
        updateView();
    showPickedSection();
}

void AppSettings::showPickedSection()
{
    SettingsSection *picked = nullptr;
    for (const PageEntry &e : std::as_const(m_pages))
        for (SettingsSection *s : e.page->findChildren<SettingsSection *>())
        {
            const bool on = !m_section.isEmpty() && s->objectName() == m_section && e.id == currentPage();
            s->setPicked(on);
            if (on)
                picked = s;
        }
    if (picked == nullptr)
        return;
    // The page's rows have their places before it is scrolled to one.
    QWidget *host = m_scroll->widget();
    for (QWidget *w = picked; w != nullptr && w != host; w = w->parentWidget())
        if (w->parentWidget() != nullptr && w->parentWidget()->layout() != nullptr)
            w->parentWidget()->layout()->activate();
    host->layout()->activate();
    host->adjustSize();
    m_scroll->verticalScrollBar()->setValue(picked->mapTo(host, QPoint(0, 0)).y() - 6);
}

void AppSettings::updateSections()
{
    for (const PageEntry &e : std::as_const(m_pages))
    {
        QList<SettingsSidebar::Section> list;
        for (const SettingsSection *s : e.page->sections())
            list << SettingsSidebar::Section{ s->objectName(), s->title(), s->isAdvanced() };
        m_sidebar->setSections(e.id, list);
    }
}

QString AppSettings::currentPage() const
{
    return m_search->text().trimmed().isEmpty() && !m_changedOnly->isChecked() ? m_lastPage : QString();
}

void AppSettings::search(const QString &words)
{
    m_search->setText(words);
}

void AppSettings::showChangedOnly(bool on)
{
    m_changedOnly->setChecked(on);
}

int AppSettings::changedCount() const
{
    int n = 0;
    for (const PageEntry &e : m_pages)
        n += e.page->changedCount();
    return n;
}

void AppSettings::updateView()
{
    const QString words = m_search->text().trimmed();
    const bool only = m_changedOnly->isChecked();
    const bool one = words.isEmpty() && !only;
    int found = 0;
    for (const PageEntry &e : std::as_const(m_pages))
    {
        const int here = e.page->filter(e.title, words, only);
        const bool show = one ? e.id == m_lastPage : here > 0;
        e.frame->setVisible(show);
        found += show ? here : 0;
    }
    {
        // A search is of every page: none is the one in front.
        const QSignalBlocker blocker(m_sidebar);
        m_sidebar->setCurrentPage(one ? m_lastPage : QString(), m_section);
    }
    if (!one)
        showPickedSection();            // no box is picked in a search
    m_nothing->setVisible(!one && found == 0);
    m_nothing->setText(words.isEmpty() ? tr("Every setting is at its default.")
                                       : tr("No setting matches “%1”.").arg(words));
    m_scroll->verticalScrollBar()->setValue(0);
    const PageEntry *front = nullptr;
    for (const PageEntry &e : std::as_const(m_pages))
        if (one && e.id == m_lastPage)
            front = &e;
    const QString topic = front != nullptr ? front->page->property("helpTopic").toString() : QString();
    setProperty("helpTopic", topic.isEmpty() ? QStringLiteral("settings.md") : topic);
}

void AppSettings::updateChanged()
{
    int all = 0;
    for (const PageEntry &e : std::as_const(m_pages))
    {
        const int n = e.page->changedCount();
        m_sidebar->setChanged(e.id, n);
        all += n;
    }
    m_changedOnly->setText(all > 0 ? tr("Changed Only (%1)").arg(all) : tr("Changed Only"));
    // On with nothing left (the last one put back): it stays, and says so.
    m_changedOnly->setEnabled(all > 0 || m_changedOnly->isChecked());
}

void AppSettings::refresh()
{
    const Doc *doc = m_app->doc();
    const QString computer = QSysInfo::machineHostName().section(QLatin1Char('.'), 0, 0);
    const QString here = computer.isEmpty() ? tr("this computer") : computer;
    const QString path = m_app->fileName();
    const QString file = path.isEmpty() ? tr("New show, not saved yet") : QFileInfo(path).fileName();
    m_sidebar->setHeadingLine(KApp, tr("How you like it, in every show"),
                              tr("Kept on this computer, for every show."));
    m_sidebar->setHeadingLine(KComputer, here, tr("What this computer is and may do, whatever show is open. "
                                                  "It never travels with a show."));
    m_sidebar->setHeadingLine(KShow, file, path.isEmpty()
        ? tr("Saved in the show when you save it.") : QDir::toNativeSeparators(path));

    const bool runs = doc->mode() == Doc::Operate;
    for (const PageEntry &e : std::as_const(m_pages))
    {
        if (e.group == KApp)
            e.line->setText(tr("Kept on this computer, for every show."));
        else if (e.group == KComputer)
            e.line->setText(e.id == QLatin1String("network")
                ? tr("Kept on this computer, %1, for every show. Only the web pages are the show's own.").arg(here)
                : tr("Kept on this computer, %1, for every show. It never travels with a show.").arg(here));
        else
        {
            e.line->setText(path.isEmpty() ? tr("Saved in this show, and goes where the show goes.")
                                           : tr("Saved in %1, and goes where the show goes.").arg(file));
            /* Its networks stay: adding the one it is on is how held output
               is let go in the middle of a show. */
            if (e.id != QLatin1String("shownetwork"))
                e.page->setReadOnly(runs ? tr("To read only while the show runs in Operate: switch to Design to "
                                              "change these.") : QString());
        }
        e.page->refresh();
    }
    updateTransmitAnywayButton();
    updateChanged();
}

void AppSettings::keyPressEvent(QKeyEvent *e)
{
    // Esc ends a search first, then closes.
    if (e->key() == Qt::Key_Escape && (!m_search->text().isEmpty() || m_changedOnly->isChecked()))
    {
        showPage(m_lastPage);
        e->accept();
        return;
    }
    QDialog::keyPressEvent(e);
}

void AppSettings::done(int result)
{
    // A field still being typed in says it is finished as it loses the focus.
    if (QWidget *w = focusWidget())
        w->clearFocus();
    commitPages();
    QDialog::done(result);
}

void AppSettings::commitPages()
{
    if (m_showGone)
        return;                         // the show they were typed for is no longer open
    for (const PageEntry &e : std::as_const(m_pages))
        e.page->commit();
    applyRigNetworks();
}
