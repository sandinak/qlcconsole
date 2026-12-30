/*
  Q Light Controller Plus - qlcconsole
  hazardpanel.cpp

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

#include <QMouseEvent>
#include <QMessageBox>
#include <QPointer>
#include <QHelpEvent>
#include <QHBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QToolTip>
#include <QPainter>
#include <QAction>
#include <QLabel>
#include <QTimer>
#include <QMenu>

#include "controlsurfaceswindow.h"
#include "showsettingsdialog.h"
#include "hazardsenttoday.h"
#include "outputrulekeeper.h"
#include "readycheckpanel.h"
#include "spotterstatus.h"
#include "statecolours.h"
#include "hazardpanel.h"
#include "deskrecord.h"
#include "readycheck.h"
#include "fixture.h"
#include "doc.h"

namespace
{
const int kGap = 4;             // between a name and its badge, and between columns
const int kBadgePad = 6;

StateRows::Row lookRow(const QString &name, HazardViz::Look look, const QString &detail)
{
    StateRows::Row r;
    r.name = name;
    r.word = HazardViz::lookWord(look);
    r.fill = HazardViz::lookFill(look);
    r.ink = HazardViz::lookInk(look);
    r.detail = detail;
    return r;
}

QStringList namesOf(const Doc *doc, const QList<quint32> &ids)
{
    QStringList out;
    for (quint32 id : ids)
        if (const Fixture *fx = doc->fixture(id))
            out << fx->name();
    return out;
}
}

/*****************************************************************************
 * StateRows
 *****************************************************************************/

StateRows::StateRows(const QString &caption, QWidget *parent)
    : QWidget(parent)
    , m_caption(caption)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setAccessibleName(caption);
    hide();
}

void StateRows::setRows(const QList<Row> &rows)
{
    if (rows == m_rows)
        return;
    const bool resized = rows.size() != m_rows.size();
    m_rows = rows;
    setAccessibleDescription(text());
    setVisible(!m_rows.isEmpty());
    if (resized)
        updateGeometry();
    update();
}

QString StateRows::text() const
{
    QStringList out;
    for (const Row &r : m_rows)
        out << (QStringList { r.name, r.word } << (r.tag.isEmpty() ? QStringList() : QStringList { r.tag })
                << (r.detail.isEmpty() ? QStringList() : QStringList { r.detail })
                << (r.note.isEmpty() ? QStringList() : QStringList { r.note })).join(QStringLiteral(" · "));
    return out.join(QLatin1Char('\n'));
}

void StateRows::setLevel(Level level)
{
    if (level == m_level)
        return;
    m_level = level;
    updateGeometry();
    update();
}

QFont StateRows::badgeFont() const
{
    QFont f = font();
    f.setBold(true);
    return f;
}

QFont StateRows::detailFont() const
{
    QFont f = font();
    if (f.pointSizeF() > 0)
        f.setPointSizeF(f.pointSizeF() * 0.9);
    else if (f.pixelSize() > 0)
        f.setPixelSize(qRound(f.pixelSize() * 0.9));
    return f;
}

int StateRows::captionHeight(Level level) const
{
    return level == Full && !m_caption.isEmpty() ? QFontMetrics(badgeFont()).height() + 2 : 0;
}

int StateRows::cellHeight(Level level) const
{
    int h = QFontMetrics(badgeFont()).height() + 6;
    if (level == Full && std::any_of(m_rows.cbegin(), m_rows.cend(), [](const Row &r) { return !r.detail.isEmpty(); }))
        h += QFontMetrics(detailFont()).height();
    return h;
}

int StateRows::heightAt(Level level) const
{
    if (m_rows.isEmpty())
        return 0;
    const int lines = level == TwoColumns ? int(m_rows.size() + 1) / 2 : int(m_rows.size());
    return captionHeight(level) + lines * cellHeight(level);
}

QSize StateRows::sizeHint() const
{
    return QSize(200, heightAt(m_level));
}

QSize StateRows::minimumSizeHint() const
{
    return QSize(80, heightAt(m_level));
}

QRect StateRows::cell(int row) const
{
    const int h = cellHeight(m_level), top = captionHeight(m_level);
    if (m_level != TwoColumns)
        return QRect(0, top + row * h, width(), h);
    const int w = (width() - 2 * kGap) / 2;
    return QRect((row % 2) * (w + 2 * kGap), top + (row / 2) * h, w, h);
}

QRect StateRows::markRect(int row) const
{
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).mark == Row::NoMark)
        return QRect();
    const QRect c = cell(row);
    const int side = QFontMetrics(badgeFont()).height();
    return QRect(c.left(), c.top() + 3, side, side);
}

void StateRows::mousePressEvent(QMouseEvent *ev)
{
    for (int i = 0; i < m_rows.size() && ev->button() == Qt::LeftButton; ++i)
        if (markRect(i).adjusted(-4, -3, 4, 3).contains(ev->position().toPoint()))
        {
            emit markClicked(m_rows.at(i).id, m_rows.at(i).mark != Row::InPlace);
            return;
        }
    QWidget::mousePressEvent(ev);
}

void StateRows::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor text = palette().color(QPalette::WindowText);
    const QFont bold = badgeFont(), small = detailFont();
    const QFontMetrics bm(bold), nm(font()), sm(small);
    if (const int ch = captionHeight(m_level))
    {
        p.setFont(bold);
        p.setPen(StateColours::text(StateColours::Muted, palette()));
        p.drawText(QRect(0, 0, width(), ch), Qt::AlignLeft | Qt::AlignVCenter, m_caption);
    }
    for (int i = 0; i < m_rows.size(); ++i)
    {
        const Row &r = m_rows.at(i);
        const QRect c = cell(i);
        const int line = bm.height() + 6;
        // The state first: the word is never what is cut short.
        const int bw = qMin(bm.horizontalAdvance(r.word) + 2 * kBadgePad, c.width());
        const QRectF badge(c.right() + 1 - bw + 0.5, c.top() + 1.5, bw - 1, line - 3);
        p.setPen(r.fill.isValid() ? r.fill : r.ink);
        p.setBrush(r.fill.isValid() ? QBrush(r.fill) : QBrush(Qt::NoBrush));
        p.drawRoundedRect(badge, 3, 3);
        p.setFont(bold);
        p.setPen(r.ink);
        p.drawText(badge, Qt::AlignCenter, bm.elidedText(r.word, Qt::ElideRight, bw - 4));
        int left = c.left();
        const QRect mark = markRect(i);
        if (mark.isValid())
        {
            const bool in = r.mark == Row::InPlace;
            p.setPen(in ? ReadyCheckPanel::inPlaceFill(palette()) : StateColours::text(StateColours::Muted, palette()));
            p.setBrush(in ? QBrush(ReadyCheckPanel::inPlaceFill(palette())) : QBrush(Qt::NoBrush));
            p.drawRoundedRect(QRectF(mark).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
            if (in)
            {
                p.setPen(ReadyCheckPanel::onInPlace(palette()));
                p.drawText(mark, Qt::AlignCenter, QStringLiteral("✓"));
            }
            left = mark.right() + 1 + kGap;
        }
        p.setFont(font());
        p.setPen(text);
        int nw = c.right() + 1 - bw - kGap - left;
        if (!r.tag.isEmpty())
        {
            const int tw = bm.horizontalAdvance(r.tag);
            p.setFont(bold);
            p.setPen(StateColours::text(StateColours::Warn, palette()));
            p.drawText(QRect(left + nw - tw, c.top(), tw, line), Qt::AlignLeft | Qt::AlignVCenter, r.tag);
            p.setFont(font());
            p.setPen(text);
            nw -= tw + kGap;
        }
        // Never at the name's cost.
        for (const QString &note : { r.note, r.shortNote, r.note.isEmpty() ? QString() : QStringLiteral("✓") })
        {
            const int tw = sm.horizontalAdvance(note);
            if (note.isEmpty() || nm.horizontalAdvance(r.name) + kGap + tw > nw)
                continue;
            p.setFont(small);
            p.setPen(StateColours::text(StateColours::Muted, palette()));
            p.drawText(QRect(left + nw - tw, c.top(), tw, line), Qt::AlignLeft | Qt::AlignVCenter, note);
            p.setFont(font());
            p.setPen(text);
            nw -= tw + kGap;
            break;
        }
        p.drawText(QRect(left, c.top(), nw, line), Qt::AlignLeft | Qt::AlignVCenter,
                   nm.elidedText(r.name, Qt::ElideRight, nw));
        if (m_level == Full && !r.detail.isEmpty())
        {
            p.setFont(small);
            p.setPen(StateColours::text(StateColours::Muted, palette()));
            p.drawText(QRect(c.left() + kBadgePad, c.top() + line - 1, c.width() - kBadgePad, sm.height()),
                       Qt::AlignLeft | Qt::AlignVCenter, sm.elidedText(r.detail, Qt::ElideRight, c.width() - kBadgePad));
        }
    }
}

bool StateRows::event(QEvent *ev)
{
    if (ev->type() == QEvent::ToolTip)
    {
        const QHelpEvent *he = static_cast<QHelpEvent *>(ev);
        for (int i = 0; i < m_rows.size(); ++i)
            if (cell(i).contains(he->pos()))
            {
                const Row &r = m_rows.at(i);
                QStringList tip { QStringLiteral("%1: %2").arg(r.name, r.word) };
                if (!r.detail.isEmpty())
                    tip << r.detail;
                if (!r.tip.isEmpty())
                    tip << r.tip;
                if (r.mark != Row::NoMark)
                    tip << (r.mark == Row::InPlace ? tr("Ready check: in place. Click the tick to take it back.")
                                                   : tr("Ready check: not in place yet. Click the box to tick them by hand."));
                QToolTip::showText(he->globalPos(), tip.join(QLatin1Char('\n')), this);
                return true;
            }
    }
    return QWidget::event(ev);
}

void StateRows::changeEvent(QEvent *ev)
{
    if (ev->type() == QEvent::FontChange || ev->type() == QEvent::StyleChange)
        updateGeometry();
    QWidget::changeEvent(ev);
}

/*****************************************************************************
 * HazardPanel
 *****************************************************************************/

HazardPanel::HazardPanel(Doc *doc, Place place, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_place(place)
{
    setObjectName(QStringLiteral("crHazardBox"));
    setProperty("helpTopic", QStringLiteral("fixture-manager.md#hazards-and-arming"));
    QVBoxLayout *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);

    /* The master lockout: this computer's, over every cue, phone and board.
       Its word says which way it stands, not the colour alone. */
    QHBoxLayout *top = new QHBoxLayout();
    top->setSpacing(4);
    m_lockout = new QPushButton(this);
    m_lockout->setObjectName(QStringLiteral("crHazardLockout"));
    m_lockout->setCheckable(true);
    m_lockout->setFocusPolicy(Qt::NoFocus);     // Space stays GO
    m_lockout->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(m_lockout, &QPushButton::clicked, this, [this]() {
        OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        if (k != nullptr && (m_place == OnRun || !k->hazardsLockedOut()))
            k->setHazardLockout(!k->hazardsLockedOut());
        refresh();
    });
    top->addWidget(m_lockout, 1);
    if (m_place == OnRun)
    {
        m_firing = new QPushButton(tr("Dry or Live"), this);
        m_firing->setObjectName(QStringLiteral("crHazardFiring"));
        m_firing->setFocusPolicy(Qt::NoFocus);
        QMenu *firing = new QMenu(m_firing);
        firing->setObjectName(QStringLiteral("crHazardFiringMenu"));
        connect(firing, &QMenu::aboutToShow, this, [this, firing]() { fillFiringMenu(firing); });
        m_firing->setMenu(firing);
        top->addWidget(m_firing);
        /* Who spots what is the show's (Settings ▸ Hazards); the keys
           are this computer's (Control Surfaces ▸ All Surfaces). */
        m_setUp = new QToolButton(this);
        m_setUp->setObjectName(QStringLiteral("crHazardSetUp"));
        m_setUp->setText(tr("Set Up"));
        m_setUp->setPopupMode(QToolButton::InstantPopup);
        m_setUp->setFocusPolicy(Qt::NoFocus);
        QMenu *menu = new QMenu(m_setUp);
        QAction *people = menu->addAction(tr("Spotters…"), this, [this]() {
            ShowSettingsDialog::openPage(m_doc, this, ShowSettingsDialog::Hazards);
        });
        people->setObjectName(QStringLiteral("crHazardSpotters"));
        people->setToolTip(tr("Who must hold each hazard: the show's spotters, in Settings ▸ Hazards."));
        m_keys = menu->addAction(tr("Hazard Buttons…"), this, [this]() {
            ControlSurfacesWindow::open(m_doc, this, ControlSurfacesWindow::HazardsTab);
        });
        m_keys->setObjectName(QStringLiteral("crHazardKeys"));
        m_keys->setToolTip(tr("This computer's Hazard hold, arm and kill buttons: set them in "
                              "Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards."));
        menu->setToolTipsVisible(true);
        m_setUp->setMenu(menu);
        top->addWidget(m_setUp);
    }
    v->addLayout(top);

    /* What a GO really does with one, when it isn't what the mode starts
       with: steady, not flashing, and gone only when it is no longer so. */
    m_alert = new QLabel(this);
    m_alert->setObjectName(QStringLiteral("crHazardAlert"));
    m_alert->setWordWrap(true);
    m_alert->setToolTip(tr("FIRES FOR REAL: in this rehearsal its cue sets it off once its spotters clear it. "
                           "DRY RUN: in the show its cue plays and nothing comes out."));
    m_alert->setMinimumWidth(1);
    m_alert->hide();
    v->addWidget(m_alert);

    /* A key this computer has for the hazards that can't be pressed: said
       before the list, or it looks set up (the owner, 2026-12-22). */
    m_dead = new QLabel(this);
    m_dead->setObjectName(QStringLiteral("crHazardDead"));
    m_dead->setWordWrap(true);
    m_dead->setMinimumWidth(1);
    m_dead->hide();
    v->addWidget(m_dead);

    /* Board Q402: the call to make, when the next cue fires a Burst hazard
       -- standby, ready, or refused (held before the call). There, with its
       room kept, only in a show that has one: a call never moves a row. */
    m_callBox = new QWidget(this);
    QHBoxLayout *cl = new QHBoxLayout(m_callBox);
    cl->setContentsMargins(0, 0, 0, 0);
    cl->setSpacing(6);
    m_badge = new QLabel(m_callBox);
    m_badge->setObjectName(QStringLiteral("crHazardCallState"));
    cl->addWidget(m_badge, 0, Qt::AlignTop);
    m_call = new QLabel(m_callBox);
    m_call->setObjectName(QStringLiteral("crHazardCall"));
    m_call->setWordWrap(true);
    m_call->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    QFont cf = m_call->font();
    cf.setBold(true);
    m_call->setFont(cf);
    m_call->setMinimumWidth(1);
    m_callBox->setFixedHeight(3 * QFontMetrics(cf).lineSpacing());
    m_call->setToolTip(tr("Call the spotter on standby when this shows. Their Hazard hold counts only "
                          "when pressed after the call: one held down before it (taped down) never "
                          "fires anything until it is let go and pressed again."));
    cl->addWidget(m_call, 1);
    m_callBox->hide();
    v->addWidget(m_callBox);

    m_hazards = new StateRows(tr("Hazards"), this);
    m_hazards->setObjectName(QStringLiteral("crHazards"));
    v->addWidget(m_hazards);
    m_spotters = new StateRows(tr("Spotters"), this);
    m_spotters->setObjectName(QStringLiteral("crSpotters"));
    v->addWidget(m_spotters);

    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k->sentToday(), &HazardSentToday::changed, this, &HazardPanel::refresh);
    if (ReadyCheck *rc = m_doc->readyCheck())
    {
        connect(rc, &ReadyCheck::changed, this, &HazardPanel::refresh);
        connect(m_spotters, &StateRows::markClicked, this, [rc](quint32 id, bool in) {
            rc->setByHand(ReadyCheck::Spotter, id, in);
        });
    }

    m_poll = new QTimer(this);
    m_poll->setInterval(250);
    connect(m_poll, &QTimer::timeout, this, [this]() {
        const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
        if (k != nullptr && k->hazardsLive() != m_liveSaid)
            refresh();
    });
    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
        connect(k, &OutputRuleKeeper::hazardsChanged, this, &HazardPanel::refresh);
    if (DeskRecord *desk = m_doc->deskRecord())
        connect(desk, &DeskRecord::changed, this, &HazardPanel::refresh);
    connect(StateColours::instance(), &StateColours::changed, this, &HazardPanel::refresh);
    connect(m_doc, &Doc::fixtureChanged, this, &HazardPanel::refresh);
    connect(m_doc, &Doc::cleared, this, &HazardPanel::forget);
    refresh();
}

void HazardPanel::showEvent(QShowEvent *ev)
{
    QWidget::showEvent(ev);
    m_poll->start();
    refresh();
}

void HazardPanel::hideEvent(QHideEvent *ev)
{
    m_poll->stop();
    QWidget::hideEvent(ev);
}

void HazardPanel::setLevel(StateRows::Level level)
{
    m_hazards->setLevel(level);
    m_spotters->setLevel(level);
}

int HazardPanel::heightAt(StateRows::Level level) const
{
    int h = m_lockout->sizeHint().height();
    for (const QLabel *said : { m_alert, m_dead })
        if (!said->isHidden())
            h += said->heightForWidth(qMax(80, width())) + layout()->spacing();
    if (!m_callBox->isHidden())
        h += m_callBox->height() + layout()->spacing();
    for (const StateRows *rows : { m_hazards, m_spotters })
        if (!rows->rows().isEmpty())
            h += rows->heightAt(level) + layout()->spacing();
    return h;
}

void HazardPanel::forget()
{
    m_seen.clear();
    refresh();
}

namespace
{
/* The Board operator is on @p id's list, their hold counts for it, and no
   button on this computer is the Hazard hold: nobody can press what the call
   asks for. One set but away is DeskRecord::deadHazardRoles()'s to say. */
bool noDeskHold(const Doc *doc, const OutputRuleKeeper *k, quint32 id)
{
    const DeskRecord *desk = doc->deskRecord();
    return desk != nullptr && !desk->isSet(DeskRecord::HazardHold)
           && (k->isBurstHazard(id) || k->mustHold(id))
           && k->spottersNow(id).contains(OutputRuleKeeper::kBoardOperator)
           && !k->isSpotterHeld(OutputRuleKeeper::kBoardOperator);
}

/* "press and hold Hazard hold" with the key it is on this computer:
   "Hazard hold (TOUCH, X-Touch One)". */
QString withDeskKey(const Doc *doc, const QString &text)
{
    const DeskRecord *desk = doc->deskRecord();
    if (desk == nullptr || !desk->isSet(DeskRecord::HazardHold))
        return text;
    const DeskRecord::Binding b = desk->binding(DeskRecord::HazardHold);
    const QString name = DeskRecord::roleName(DeskRecord::HazardHold);
    return QString(text).replace(name, QStringLiteral("%1 (%2, %3)").arg(name, b.control, b.device));
}
} // namespace

StateRows::Row HazardPanel::hazardRow(const OutputRuleKeeper *k, quint32 id) const
{
    const bool burst = k->isBurstHazard(id);
    const QList<quint32> list = k->spottersNow(id);
    // Its own hold (board Q403 A): this desk's Hazard hold, or its spotter's phone.
    const QString hold = withDeskKey(m_doc, k->holdNameFor(id));
    // What the last GO left out, and why: until the next one, unless the next cue's call is up.
    const QString missed = k->hazardSkippedWhy(id);
    // Who, while nothing more pressing is to say: never a guess at who that is.
    const QString needs = tr("Needs %1").arg(k->spotterNames(list));
    HazardViz::Look look = HazardViz::LookSafe;
    QString detail = needs;
    if (k->hazardLive(id))
        look = HazardViz::LookActive;
    else if (list.isEmpty())
    {
        look = HazardViz::LookNoSpotter;
        detail = tr("Never fires. Set Up ▸ Spotters…");
    }
    else if (k->hazardsLockedOut())
        look = HazardViz::LookLockedOut;
    else if (m_doc->mode() == Doc::Design)
        detail = tr("Nothing fires in Design");     // whatever is armed or held
    else if (!burst)
    {
        const QString waits = k->armingText(id);
        if (k->armedFor(id))
        {
            look = HazardViz::LookArmed;
            // Armed after its cue went: it missed that one, and says so.
            detail = k->hazardsSkipped().contains(id) ? tr("Too late for this cue: on the next time one fires it")
                                                      : tr("On with the GO of its cue");
            // Set to Must Hold: armed is half of it.
            if (k->mustHold(id) && k->heldFor(id))
            {
                look = HazardViz::LookReady;
                detail = tr("On with the GO while held");
            }
            else if (k->mustHold(id))
                detail = noDeskHold(m_doc, k, id) ? tr("Armed, but no Hazard hold button on this computer")
                                                  : tr("Must hold too as the GO goes");
        }
        // One of two: neither safe nor armed, and whom it waits for.
        else if (std::any_of(list.cbegin(), list.cend(), [k](quint32 s) { return k->isSpotterArmed(s); }))
        {
            look = HazardViz::LookWaiting;
            detail = waits;
        }
        else if (!missed.isEmpty())
        {
            look = HazardViz::LookSkipped;
            detail = missed;
        }
    }
    else if (k->hazardResumable(id))
    {
        look = HazardViz::LookCut;
        detail = tr("Let go: press %1 to fire again").arg(hold);
    }
    else if (k->hazardCutAtLimit(id) > 0)
    {
        look = HazardViz::LookCut;
        detail = tr("At its %1 limit: off until the next call").arg(OutputRuleKeeper::limitText(k->hazardCutAtLimit(id)));
    }
    else if (k->hazardCutBySpotter(id))
    {
        look = HazardViz::LookCut;
        detail = tr("By its spotter: off until the next call");
    }
    else
        switch (k->hazardHoldCall(id))
        {
            case OutputRuleKeeper::CallRefused:
                look = HazardViz::LookRefused;
                detail = tr("%1 was down: let go, press again").arg(hold);
                break;
            case OutputRuleKeeper::CallReady:
                look = HazardViz::LookReady;
                detail = tr("Fires with the GO while held");
                break;
            case OutputRuleKeeper::CallStandby:
                look = HazardViz::LookStandby;
                detail = !noDeskHold(m_doc, k, id) ? tr("Press and hold %1").arg(hold)
                         : m_place == OnRun ? tr("No Hazard hold button: choose one in Set Up")
                                            : tr("No Hazard hold button: set one on Run");
                break;
            case OutputRuleKeeper::NoCall:
                if (!missed.isEmpty())
                {
                    look = HazardViz::LookSkipped;
                    detail = k->holdHeldFor(id) ? tr("%1. Held too late: let go").arg(missed) : missed;
                }
                else if (k->holdHeldFor(id))
                {
                    look = HazardViz::LookHoldDown;
                    detail = tr("Counts only when pressed after its call");
                }
                break;
        }
    /* Whatever its spotters have done: what a GO really does with it. The
       tag stays when the details go. */
    QString tag;
    if (m_doc->mode() != Doc::Design && !list.isEmpty())
    {
        if (k->hazardDryRunning(id))
        {
            look = HazardViz::LookDryRun;
            detail = tr("Would be on now: nothing comes out");
        }
        else if (k->hazardDryNow(id))
        {
            tag = tr("DRY");
            detail = tr("Dry run: nothing comes out. %1").arg(detail);
        }
        else if (k->firingAlert(id) == OutputRuleKeeper::FiringAlert::FiresForReal)
            detail = tr("Fires for real. %1").arg(detail);
    }
    const Fixture *fx = m_doc->fixture(id);
    StateRows::Row r = lookRow(fx != nullptr ? fx->name() : QString(), look, detail);
    r.tag = tag;
    /* The setup test's question, there at every size (the owner, 2026-12-23:
       five minutes, one go): has it been on today? */
    const HazardSentToday *sent = k->sentToday();
    const QDateTime at = sent->entry(id).at;
    if (at.isValid())
    {
        r.shortNote = QLocale().toString(at.time(), QLocale::ShortFormat);
        r.note = tr("Sent %1").arg(r.shortNote);
    }
    else if (look == HazardViz::LookSafe)
        r.detail = tr("%1 · Not sent today").arg(r.detail);
    r.tip = sent->text(id) + QLatin1Char('\n')
            + (burst ? tr("Burst: fires only while every spotter holds, pressed after the standby call.")
                   : k->mustHold(id) ? tr("Running, Must Hold: on from its cue once every spotter has armed it, and while "
                                              "they all hold.")
                         : tr("Running: on from its cue once every spotter has armed it before the GO."))
            + (list.isEmpty() ? QString() : QLatin1Char('\n') + needs);
    return r;
}

QList<StateRows::Row> HazardPanel::spotterRowsNow(const OutputRuleKeeper *k)
{
    QList<StateRows::Row> out;
    // Whom the next cue waits for: one with no phone is then trouble.
    QSet<quint32> needed;
    for (quint32 id : HazardViz::nextCueHazards(m_doc))
        if (!k->isBurstHazard(id) && !k->isParkedHazard(id) && !k->hazardLive(id))
            for (quint32 s : k->spottersNow(id))
                if (!k->isSpotterArmed(s))
                    needed.insert(s);
    auto hazardsOf = [this, k](quint32 s) { return namesOf(m_doc, k->hazardsOf(s)).join(QStringLiteral(", ")); };
    // The Board operator, once a hazard names them beside or instead of a phone.
    bool named = !k->spotterPeople().isEmpty();
    if (named && !k->hazardsOf(OutputRuleKeeper::kBoardOperator).isEmpty())
    {
        bool running = false;
        for (quint32 id : k->hazardsOf(OutputRuleKeeper::kBoardOperator))
            running = running || !k->isBurstHazard(id);
        HazardViz::Look look = HazardViz::LookSafe;
        if (k->isSpotterHeld(OutputRuleKeeper::kBoardOperator))
            look = HazardViz::LookHoldDown;
        if (running && k->isSpotterArmed(OutputRuleKeeper::kBoardOperator))
            look = HazardViz::LookArmed;
        out << lookRow(OutputRuleKeeper::boardOperatorName(), look, hazardsOf(OutputRuleKeeper::kBoardOperator));
    }
    for (const OutputRuleKeeper::Spotter &p : k->spotterPeople())
    {
        bool called = false;
        const SpotterStatus::State s = SpotterStatus::of(k, p.id, &called);
        if (k->spotterPhoneHere(p.id))
            m_seen.insert(p.id);
        HazardViz::Look look = HazardViz::LookSafe;
        switch (s)
        {
            case SpotterStatus::Armed: look = HazardViz::LookArmed; break;
            case SpotterStatus::Ready: look = HazardViz::LookReady; break;
            case SpotterStatus::Firing: look = HazardViz::LookActive; break;
            case SpotterStatus::Refused: look = HazardViz::LookRefused; break;
            case SpotterStatus::Standby: look = HazardViz::LookStandby; break;
            case SpotterStatus::Cut: look = HazardViz::LookCut; break;
            case SpotterStatus::NoPhone:
            case SpotterStatus::Safe:
            case SpotterStatus::StateCount: break;
        }
        StateRows::Row r = lookRow(p.name, look, hazardsOf(p.id));
        r.id = p.id;
        if (m_place == OnRun && m_doc->readyCheck() != nullptr && m_doc->readyCheck()->isOn())
        {
            const ReadyCheck::State in = m_doc->readyCheck()->state(ReadyCheck::Spotter, p.id);
            r.mark = in == ReadyCheck::InPlace || in == ReadyCheck::ByHand ? StateRows::Row::InPlace
                                                                           : StateRows::Row::NotInPlace;
        }
        if (s == SpotterStatus::NoPhone)
        {
            /* One that was there and went is always red; one not joined yet
               only when the next cue waits for them. */
            const bool dropped = m_seen.contains(p.id);
            r.word = dropped ? tr("DROPPED") : SpotterStatus::word(s);
            r.tip = dropped ? tr("Their phone was here and has gone: what they armed is off.")
                            : tr("Their phone has not joined yet.");
            if (dropped || called || needed.contains(p.id))
            {
                r.fill = StateColours::fill(StateColours::Risk);
                r.ink = StateColours::onFill(StateColours::Risk);
            }
            else
            {
                r.fill = QColor();
                r.ink = StateColours::text(StateColours::Muted, palette());
            }
        }
        out << r;
    }
    return out;
}

void HazardPanel::refreshCall(const OutputRuleKeeper *k)
{
    QStringList lines;
    // One nobody here can hold says that, not to press a button there isn't.
    QStringList noKey;
    bool canHold = false;
    for (quint32 id : k->hazardsCalled())
        if (const Fixture *fx = m_doc->fixture(id))
        {
            if (noDeskHold(m_doc, k, id))
                noKey << fx->name();
            else
                canHold = true;
        }
    if (!noKey.isEmpty())
        lines << tr("%1 can't fire: this computer has no Hazard hold button").arg(noKey.join(QStringLiteral(", ")));
    const QString call = k->hazardCallText();
    if (!call.isEmpty() && (canHold || noKey.isEmpty()))
        lines << withDeskKey(m_doc, call);
    QStringList cut;
    bool burst = false;
    for (quint32 id : k->hazards())
    {
        burst = burst || k->isBurstHazard(id);
        const Fixture *fx = m_doc->fixture(id);
        if (fx == nullptr || !k->hazardCutBySpotter(id))
            continue;
        if (const uint limit = k->hazardCutAtLimit(id))
            lines << tr("%1 CUT at its %2 limit — off until the next standby call")
                         .arg(fx->name(), OutputRuleKeeper::limitText(limit));
        else
            cut << fx->name();
    }
    if (!cut.isEmpty())
        lines << tr("%1 CUT by its spotter — off until the next standby call").arg(cut.join(QStringLiteral(", ")));
    HazardViz::Look badge = HazardViz::LookCount;
    switch (k->hazardCallLook())
    {
        case OutputRuleKeeper::LookStandby: badge = HazardViz::LookStandby; break;
        case OutputRuleKeeper::LookReady: badge = HazardViz::LookReady; break;
        case OutputRuleKeeper::LookRefused: badge = HazardViz::LookRefused; break;
        case OutputRuleKeeper::LookCut: badge = HazardViz::LookCut; break;
        case OutputRuleKeeper::LookNone: break;
    }
    // Nobody to call is said, or its room reads as a hole (as "No messages").
    m_call->setText(lines.isEmpty() ? tr("No standby call") : lines.join(QLatin1Char('\n')));
    m_call->setStyleSheet(lines.isEmpty() ? QStringLiteral("QLabel { %1 font-weight: normal; }")
                                                .arg(StateColours::textStyle(StateColours::Muted))
                                          : QString());
    const bool said = badge != HazardViz::LookCount && !lines.isEmpty();
    m_badge->setText(HazardViz::lookWord(badge));
    m_badge->setStyleSheet(said ? QStringLiteral("QLabel { %1 }").arg(HazardViz::lookStyle(badge)) : QString());
    m_badge->setVisible(said);
    m_callBox->setVisible(burst);
}

void HazardPanel::refresh()
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    // A spotter named before any hazard is patched has a row too: the ready check asks them.
    m_any = k != nullptr && (!k->hazards().isEmpty() || !k->spotterPeople().isEmpty());
    if (k == nullptr)
        return;
    m_liveSaid = k->hazardsLive();

    QList<StateRows::Row> rows;
    for (quint32 id : k->hazards())
        if (m_doc->fixture(id) != nullptr)
            rows << hazardRow(k, id);
    m_hazards->setRows(rows);
    m_spotters->setRows(m_any ? spotterRowsNow(k) : QList<StateRows::Row>());
    refreshCall(k);

    const DeskRecord *desk = m_doc->deskRecord();
    QStringList dead;
    if (desk != nullptr)
        for (DeskRecord::Role r : desk->deadHazardRoles())
            dead << tr("⚠ %1 can't be pressed: %2").arg(DeskRecord::roleName(r), desk->stateText(r));
    m_dead->setText(dead.join(QLatin1Char('\n')));
    if (!dead.isEmpty())    // the theme's own, asked again each time
        m_dead->setStyleSheet(QStringLiteral("QLabel { %1 border-radius: 3px; padding: 2px 8px; }")
                                  .arg(StateColours::chipStyle(StateColours::Risk)));
    m_dead->setVisible(!dead.isEmpty());
    if (m_keys != nullptr)
    {
        const bool any = desk != nullptr && (desk->isSet(DeskRecord::HazardHold) || desk->isSet(DeskRecord::HazardArm)
                                             || desk->isSet(DeskRecord::HazardKill));
        m_keys->setText(any ? tr("Hazard Buttons…") : tr("Set Up Hazard Buttons…"));
    }

    const QString alert = k->firingAlertText();
    m_alert->setText(alert);
    m_alert->setStyleSheet(QStringLiteral("QLabel { %1 }").arg(HazardViz::lookStyle(
        k->hazardsWithAlert(OutputRuleKeeper::FiringAlert::FiresForReal).isEmpty() ? HazardViz::LookDryRun
                                                                                   : HazardViz::LookFiresForReal)));
    m_alert->setVisible(!alert.isEmpty());
    if (m_firing != nullptr)
    {
        m_firing->setEnabled(m_doc->mode() != Doc::Design);
        m_firing->setToolTip(m_doc->mode() == Doc::Design
            ? tr("In Design every hazard is a dry run. Switch one in Rehearsal or Operate.")
            : tr("Switch a hazard between a dry run and firing for real, until the mode changes. Its spotters still "
                 "have to clear it."));
    }

    const bool locked = k->hazardsLockedOut();
    m_lockout->setChecked(locked);
    m_lockout->setText(!locked ? tr("Lock Out Hazards")
                       : m_place == OnRun ? tr("LOCKED OUT: Unlock") : tr("LOCKED OUT: unlock on Run"));
    /* As wide locked as not: the Run tab's column, and STOP ALL over it,
       are as wide as this row needs (CueRunner::fitSide()). */
    if (m_place == OnRun && !locked)
    {
        QFont bold = m_lockout->font();
        bold.setBold(true);
        const int own = m_lockout->fontMetrics().horizontalAdvance(m_lockout->text());
        const int other = QFontMetrics(bold).horizontalAdvance(tr("LOCKED OUT: Unlock"));
        m_lockout->setMinimumWidth(m_lockout->sizeHint().width() + qMax(0, other - own));
    }
    m_lockout->setStyleSheet(locked ? QStringLiteral("QPushButton { %1 }").arg(StateColours::chipStyle(StateColours::Safe))
                                    : QString());
    m_lockout->setToolTip(!locked
        ? tr("Turn every hazard off and keep all of them off: no cue, phone, board or slider fires one until "
             "you unlock it on the Run tab. It stays on when the app is closed and opened.")
        : m_place == OnRun
              ? tr("No cue, phone, board or slider fires a hazard. Press to unlock: every hazard is then disarmed, "
                   "and armed again only on purpose.")
              : tr("No cue, phone, board or slider fires a hazard. Unlock it on the Run tab."));
    emit changed();
}

void HazardPanel::fillFiringMenu(QMenu *menu)
{
    menu->clear();
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    if (k == nullptr || m_doc->mode() == Doc::Design)
        return;
    for (quint32 id : k->hazards())
    {
        const Fixture *fx = m_doc->fixture(id);
        if (fx == nullptr)
            continue;
        const bool dry = k->hazardDryNow(id);
        // A menu takes one & as a mnemonic's.
        const QString name = QString(fx->name()).replace(QLatin1Char('&'), QStringLiteral("&&"));
        /* What it does now, ticked, then the change by its whole name: "SL:
           Dry Run" was the switch and read as the state (UI review
           2026-12-30). */
        if (!menu->isEmpty())
            menu->addSeparator();
        QAction *now = menu->addAction(dry ? tr("%1: Dry Run, Nothing Comes Out").arg(name)
                                           : tr("%1: Live, Fires for Real").arg(name));
        now->setObjectName(QStringLiteral("firingNow%1").arg(id));
        now->setCheckable(true);
        now->setChecked(true);
        now->setEnabled(false);
        QAction *a = menu->addAction(dry ? tr("Switch %1 to Fire for Real…").arg(name)
                                         : tr("Switch %1 to Dry Run").arg(name));
        a->setObjectName(QStringLiteral("firing%1").arg(id));
        connect(a, &QAction::triggered, this, [this, id, dry]() { switchFiring(id, dry); });
    }
}

void HazardPanel::switchFiring(quint32 fixtureId, bool live)
{
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const Fixture *fx = m_doc->fixture(fixtureId);
    if (k == nullptr || fx == nullptr)
        return;
    if (live)
    {
        QMessageBox box(QMessageBox::Warning, tr("Fire for Real"),
                        tr("Let %1 fire for real?").arg(fx->name()), QMessageBox::Cancel, this);
        QString text = tr("From the next cue that sets it, it goes off for real once every spotter on its list "
                          "has cleared it. The cue that is up now doesn't fire it. It goes back to how it "
                          "starts when the mode changes.");
        // An arm made for the dry run still counts: say whose, before it is real.
        if (k->armedFor(fixtureId) && !k->isBurstHazard(fixtureId))
            text.prepend(tr("Already armed by %1: tell them first. The next cue that sets it fires it.")
                             .arg(k->spotterNames(k->spottersNow(fixtureId))) + QStringLiteral("\n\n"));
        else if (const QString arming = k->armingText(fixtureId); !arming.isEmpty())
            text.prepend(tr("Now: %1.").arg(arming) + QStringLiteral("\n\n"));
        box.setInformativeText(text);
        QPushButton *yes = box.addButton(tr("Fire for Real"), QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        const QPointer<HazardPanel> self(this);
        box.exec();
        // Asked while the show runs: whatever it was about may be gone.
        if (self.isNull() || box.clickedButton() != yes || m_doc->fixture(fixtureId) == nullptr)
            return;
    }
    k->setFiringNow(fixtureId, live ? OutputRuleKeeper::Firing::Live : OutputRuleKeeper::Firing::Dry);
}

HazardPanel::Next HazardPanel::next(const Doc *doc)
{
    Next out;
    const OutputRuleKeeper *k = doc->outputRuleKeeper();
    if (k == nullptr || k->hazards().isEmpty())
        return out;
    const QSet<quint32> cued = HazardViz::nextCueHazards(const_cast<Doc *>(doc));
    QStringList fires, calls, order;
    QHash<QString, QStringList> off;        // why it stays off: which
    HazardViz::Look call = HazardViz::LookCount;
    // A dry one's cue and spotters go as they do Live: said, and what doesn't come out.
    const bool design = doc->mode() == Doc::Design;
    auto named = [&](quint32 id, const QString &name) {
        return !design && k->hazardDryNow(id) ? tr("%1 (dry run)").arg(name) : name;
    };
    auto staysOff = [&](const QString &why, const QString &name) {
        if (!off.contains(why))
            order << why;
        off[why] << name;
    };
    for (quint32 id : k->hazards())
    {
        const Fixture *fx = doc->fixture(id);
        if (fx == nullptr || !cued.contains(id) || k->isParkedHazard(id) || k->hazardLive(id))
            continue;
        if (k->hazardsLockedOut())
            staysOff(tr("locked out"), fx->name());
        else if (k->spottersNow(id).isEmpty())
            staysOff(HazardViz::lookWord(HazardViz::LookNoSpotter), fx->name());
        else if (!k->isBurstHazard(id))
        {
            QList<quint32> missing;
            for (quint32 s : k->spottersNow(id))
                if (!k->isSpotterArmed(s))
                    missing << s;
            if (missing.isEmpty() && k->mustHold(id) && !k->heldFor(id) && noDeskHold(doc, k, id))
                staysOff(tr("no Hazard hold button on this computer"), fx->name());
            else if (missing.isEmpty() && k->mustHold(id) && !k->heldFor(id))
            {
                call = HazardViz::LookStandby;
                calls << tr("%1: press and hold").arg(named(id, fx->name()));
            }
            else if (missing.isEmpty())
                fires << named(id, fx->name());
            else
                staysOff(tr("needs %1").arg(k->spotterNames(missing)), fx->name());
        }
        else
            switch (k->hazardHoldCall(id))
            {
                case OutputRuleKeeper::CallReady:
                    fires << named(id, fx->name());
                    break;
                case OutputRuleKeeper::CallRefused:
                    call = HazardViz::LookRefused;
                    calls << tr("%1 REFUSED: let go, press again").arg(fx->name());
                    break;
                default:
                    if (noDeskHold(doc, k, id))
                    {
                        staysOff(tr("no Hazard hold button on this computer"), fx->name());
                        break;
                    }
                    if (call == HazardViz::LookCount)
                        call = HazardViz::LookStandby;
                    calls << tr("%1: press and hold").arg(named(id, fx->name()));
                    break;
            }
    }
    QStringList parts;
    if (!fires.isEmpty())
        parts << tr("Fires %1").arg(fires.join(QStringLiteral(", ")));
    parts << calls;
    for (const QString &why : std::as_const(order))
        parts << (off.value(why).size() == 1 ? tr("%1 stays off: %2") : tr("%1 stay off: %2"))
                     .arg(off.value(why).join(QStringLiteral(", ")), why);
    out.text = parts.isEmpty() ? tr("No hazards in the next cue") : parts.join(QStringLiteral(" · "));
    // What needs a hand wins over what is ready.
    out.look = call != HazardViz::LookCount ? call
               : !order.isEmpty() ? HazardViz::LookWaiting
               : !fires.isEmpty() ? HazardViz::LookArmed : HazardViz::LookCount;
    return out;
}
