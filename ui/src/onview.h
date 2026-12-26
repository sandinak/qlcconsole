/*
  Q Light Controller Plus
  onview.h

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

#ifndef ONVIEW_H
#define ONVIEW_H

#include <QString>
#include <QWidget>

#include "qlcui_export.h"
#include "statecolours.h"

class Doc;
class QTimer;

/** @addtogroup ui UI
 * @{
 */

/**
 * What the rig pictures (the Rig Overview, the plot, the Student stage) show
 * now, in words: a cue in edit, one soloed layer, a cue list's cue, the
 * Timeline, a Blind view... (docs/design/LIVE_BLIND.md, "The camera tag").
 * One place says it, read from what runs, so the tag, the Student stage's
 * chip and the footer's greyed Next agree. UI thread.
 */
namespace OnView
{
    enum Kind
    {
        Nothing,        //!< nothing plays: a dark rig
        Preview,        //!< an edit: the Show Tree's cue, a Solo, Build's look
        Running,        //!< what runs for real: a cue list, the Timeline, a button
        BlindCue        //!< Operate's Blind view: the cue in edit, not the stage
    };

    struct State
    {
        Kind kind = Nothing;
        QString lead;                       //!< "PREVIEW", "LIVE", "BLIND", "HELD"; empty for nothing
        QString what;                       //!< "1.1.2 Solo Start"
        quint32 cue = 0xFFFFFFFF;           //!< the Show Tree cue it is, when it is one
        StateColours::Role role = StateColours::Muted;
        /** "PREVIEW \u00b7 1.1.2 Solo Start" */
        QLC_UI_EXPORT QString text() const;
    };

    QLC_UI_EXPORT State now(const Doc *doc);

    /** Operate's Blind view is on (App::setBlindView()): the pictures draw
     *  the cue in edit, not what the stage plays. */
    QLC_UI_EXPORT void setBlindView(bool on);

    /** Blind is on, as the Blind button shows it: Design's muted rig or
     *  Operate's Blind view. The one question behind every BLIND word and
     *  every blue chip: being in Operate is not Blind. */
    QLC_UI_EXPORT bool blindOn(const Doc *doc);

    /** Why the footer's "Next" is not what the pictures show (Design, and
     *  something else is on view), a sentence for its tooltip; empty when it
     *  is, when nothing is on view, and always in Operate and Rehearsal. */
    QLC_UI_EXPORT QString whyNextIsNot(const Doc *doc);
}

/**
 * The camera tag in the bottom left corner of a rig picture: OnView::now()
 * after a small camera. Clicks go through it. It asks a few times a second
 * while it is on screen, and costs the picture no repaint of its own.
 */
class QLC_UI_EXPORT OnViewTag final : public QWidget
{
    Q_OBJECT

public:
    /** On @a picture, whose resizes it follows. */
    OnViewTag(Doc *doc, QWidget *picture);

    /** The corner it sits in: @a area of the picture, kept clear by @a left
     *  and @a bottom (rulers). */
    void setMargins(int left, int bottom);
    /** The picture does not follow the output (the Rig Overview's Live is
     *  off): said instead of a cue that isn't drawn. */
    void setFollowsOutput(bool on);

    QString text() const { return m_text; }

public slots:
    void refresh();

protected:
    void paintEvent(QPaintEvent *ev) override;
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;
    bool eventFilter(QObject *watched, QEvent *ev) override;

private:
    void place();
    QFont leadFont() const;

    Doc *m_doc;
    QWidget *m_picture;
    QTimer *m_timer;
    QString m_text;
    QString m_lead;
    QString m_what;
    QColor m_ink;
    int m_left = 10;
    int m_bottom = 10;
    bool m_follows = true;
};

/** @} */

#endif
