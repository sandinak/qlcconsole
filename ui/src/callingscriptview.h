/*
  Q Light Controller Plus
  callingscriptview.h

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

#ifndef CALLINGSCRIPTVIEW_H
#define CALLINGSCRIPTVIEW_H

#include <QWidget>
#include <QString>
#include <QSet>
#include <functional>

#include "qlcui_export.h"

#include "callingscript.h"

class QPlainTextEdit;
class QPushButton;
class QCheckBox;
class QComboBox;
class QTimer;
class QLabel;
class Doc;

/** @addtogroup ui_showtree
 * @{
 */

/**
 * The calling script view (0.5): the stage manager's script or lyrics with
 * the production's cues in the margin -- standby and GO, number, name, note
 * -- placed by dragging a cue from the Show Tree onto a word, or selecting
 * text and choosing "Cue here". Each cue list has a script of its own (a
 * main list and a band list each call from theirs): with two cue lists or
 * more, a picker chooses the one shown; the main list's first. It is a view
 * of the production's cue lists (the scripts and their anchors are saved
 * with the Show Tree), a window of its own opened from the Show Tree's
 * menu, not a tab. While the text is edited the margin stays on the lines
 * its cues are called on, edit by edit. In Operate it follows the shown
 * list's running cue: the line being called is shown, the next standby
 * marked. GO goes through the one run path (CueRunner::runCommand ->
 * ShowControl::run). Print / PDF is the cue sheet's writer.
 */
class QLC_UI_EXPORT CallingScriptView : public QWidget
{
    Q_OBJECT

public:
    CallingScriptView(Doc *doc, quint32 productionId, QWidget *parent = nullptr);

    quint32 productionId() const { return m_production; }

    /** The cue the Show Tree has selected, offered to "Cue here". */
    void setCueSource(const std::function<quint32()> &source) { m_cueSource = source; }
    /** The cue list the Show Tree has selected: shown is its script, when
     *  the view is shown (else the one shown before, else the main list's). */
    void setListSource(const std::function<quint32()> &source) { m_listSource = source; }
    /** The cue list whose script is shown: the one picked, else the main
     *  list (invalid: the production has no cue list). */
    quint32 listId() const;
    /** Show cue list @a listId's script (a cue list of the production; the
     *  text being typed is the shown list's first). */
    bool showList(quint32 listId);
    /** The list Make Cues makes its cues in: the one whose script is shown
     *  (invalid: the production has none). */
    quint32 targetList() const;
    /** Make Cues…: the script's SCENE and LIGHTING lines as proposed cues,
     *  previewed (ScriptCuesDialog), made in one undo step on Make. The
     *  cues made (empty: none, or cancelled). */
    QList<quint32> makeCuesFromScript();
    /** The SCENE and LIGHTING lines that have no cue's GO yet. */
    int uncuedDirections() const;

    /** The script as laid out now. */
    const CallingScriptSheet &sheet() const { return m_sheet; }
    QPlainTextEdit *textEdit() const;

    /** Rebuild from the Show Tree and re-mark the running cue and standby. */
    void refresh();

    /** Import a .txt or .md file as the script. */
    bool importFile(const QString &path, QString *error = nullptr);
    /** Place cue @a cueId at the text selection (or the cursor); GO or standby. */
    bool cueHere(quint32 cueId, bool go = true);
    /** Place cue @a cueId at character @a offset (what a drop does). */
    bool dropCue(quint32 cueId, int offset, bool go = true);
    /** Take cue @a cueId's markers off. */
    bool removeCue(quint32 cueId);
    /** The script text being edited is the list's now. */
    void commitEdit();
    bool isEditing() const;
    void setEditing(bool editing);
    /** GO by the one run path (the shown list's chaser). */
    bool go();
    /** The script as a PDF. */
    bool savePdf(const QString &path, QString *error = nullptr) const;

    /** The cue "Cue here" would place (the combo's). */
    quint32 chosenCue() const;
    void chooseCue(quint32 cueId);

    bool follows() const;
    void setFollows(bool follow);
    /** The lines marked as now (the running cue's GO) and as next (standby);
     *  -1: none. */
    int nowLine() const { return m_nowLine; }
    int standbyLine() const { return m_standbyLine; }
    quint32 nowCue() const { return m_nowCue; }
    quint32 standbyCue() const { return m_standbyCue; }
    /** The first line in view, and whether line @a line is in view. */
    int firstVisibleLine() const;
    bool isLineVisible(int line) const;
    /** The width of the margin the markers are drawn in. */
    int marginWidth() const;
    /** The markers of line @a line as drawn ("GO 1.0.2 Walk-in"); while
     *  the text is edited, on the lines their words are on now. */
    QStringList marginText(int line) const;
    /** The markers of line @a line in full (the margin cuts a long name
     *  short), a line each, with their notes: the margin's tooltip. */
    QString marginToolTip(int line) const;
    /** Whether a line reading @a text is drawn as a heading. */
    bool isHeadingText(const QString &text) const;
    /** The line cue @a cueId's GO (standby with @a go false) is called on,
     *  as drawn (while editing: where its words are now); -1: none. */
    int lineOfCue(quint32 cueId, bool go = true) const;

signals:
    /** The user placed or removed a cue, or changed the text. */
    void scriptChanged();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void slotImport();
    void slotMakeCues();
    void slotPdf();
    void slotCueHere();
    void slotStandbyHere();
    void slotEditToggled(bool on);
    void slotTick();

private:
    void rebuild();
    void updateMarks(bool scroll);
    void fillLists();
    void fillCues();
    void updateButtons();
    int placeOffset() const;
    class Chaser *listChaser() const;
    friend class CallingScriptEdit;
    /** The text being typed moved the cues: re-mark now and standby. */
    void liveMarksMoved();

    Doc *m_doc;
    quint32 m_production;
    /** The list picked (invalid: the main list, whichever it is). */
    quint32 m_list = 0xFFFFFFFF;
    /** The list the text being typed is for. */
    quint32 m_editingList = 0xFFFFFFFF;
    std::function<quint32()> m_cueSource;
    std::function<quint32()> m_listSource;
    CallingScriptSheet m_sheet;
    class CallingScriptEdit *m_text;
    QPushButton *m_import;
    QPushButton *m_edit;
    QPushButton *m_makeCues;
    QPushButton *m_here;
    QPushButton *m_standby;
    QPushButton *m_pdf;
    QPushButton *m_go;
    QCheckBox *m_follow;
    QComboBox *m_cue;
    QLabel *m_listLabel;
    QComboBox *m_lists;
    QLabel *m_summary;
    /** The text of the sheet's heading lines (song names, "#" lines). */
    QSet<QString> m_headings;
    QTimer *m_timer;
    int m_nowLine = -1;
    int m_standbyLine = -1;
    quint32 m_nowCue = 0xFFFFFFFF;
    quint32 m_standbyCue = 0xFFFFFFFF;
    bool m_rebuilding = false;
    bool m_forceScroll = false;
};

/** @} */

#endif
