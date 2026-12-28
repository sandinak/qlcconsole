/*
  Q Light Controller Plus
  menuwords_test.cpp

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

#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QFile>
#include <QtTest>

#include "menuwords_test.h"
#include "contextmenus.h"
#include "levelregistry.h"

namespace
{

struct Label
{
    QString file;   ///< relative to ui/src
    int line;
    QString text;
};

/* A C string literal's body as the compiler reads it: \" \\ \n and the
   octal escapes (\342\200\246 is "…") */
QString unescape(const QString &raw)
{
    QByteArray out;
    const QByteArray in = raw.toUtf8();
    for (int i = 0; i < in.size(); ++i)
    {
        const char c = in.at(i);
        if (c != '\\' || i + 1 >= in.size())
        {
            out.append(c);
            continue;
        }
        const char n = in.at(i + 1);
        if (n >= '0' && n <= '7')
        {
            int v = 0, k = 0;
            while (k < 3 && i + 1 + k < in.size() && in.at(i + 1 + k) >= '0' && in.at(i + 1 + k) <= '7')
            {
                v = v * 8 + (in.at(i + 1 + k) - '0');
                ++k;
            }
            out.append(char(v));
            i += k;
            continue;
        }
        out.append(n == 'n' ? '\n' : n == 't' ? '\t' : n);
        ++i;
    }
    return QString::fromUtf8(out);
}

const QRegularExpression &trRe()
{
    static const QRegularExpression re(QStringLiteral("tr\\(\"((?:[^\"\\\\]|\\\\.)*)\""));
    return re;
}

QList<QPair<QString, QStringList>> sources(const QStringList &filters = { QStringLiteral("*.cpp") })
{
    QList<QPair<QString, QStringList>> out;
    const QString root = QStringLiteral(UI_SRC_DIR);
    QDirIterator it(root, filters, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        const QString path = it.next();
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        out << qMakePair(QDir(root).relativeFilePath(path),
                         QString::fromUtf8(f.readAll()).split(QLatin1Char('\n')));
    }
    return out;
}

/* Every label given to a menu in ui/src: the tr() texts in the arguments of
   addAction(), addMenu(), ContextMenu's add() and a new QAction (a ternary's both sides),
   up to a lambda or a tooltip. A disabled line of information (a note in a
   menu, "(no folder)") is not an item to say. */
QList<Label> menuLabels()
{
    static const QRegularExpression call(QStringLiteral("(addAction|addMenu|\\.add|new QAction)\\("));
    static const QStringList stops = { QStringLiteral("["), QStringLiteral("connect"),
                                       QStringLiteral("setToolTip"), QStringLiteral("setStatusTip"),
                                       QStringLiteral("setWhatsThis") };
    QList<Label> out;
    for (const auto &src : sources())
    {
        const QStringList &lines = src.second;
        for (int i = 0; i < lines.size(); ++i)
        {
            const QString &l = lines.at(i);
            const QRegularExpressionMatch m = call.match(l);
            if (!m.hasMatch())
                continue;
            QString rest = l.mid(m.capturedEnd());
            if (m.captured(1) == QLatin1String(".add") && !rest.contains(QLatin1String("ContextMenu::")))
                continue;
            if (rest.trimmed().isEmpty() && i + 1 < lines.size())
                rest = lines.at(i + 1);
            int cut = rest.size();
            for (const QString &s : stops)
            {
                const int k = rest.indexOf(s);
                if (k >= 0)
                    cut = qMin(cut, k);
            }
            const QString next = i + 1 < lines.size() ? lines.at(i + 1) : QString();
            const bool note = l.count(QLatin1String("tr(")) == 1
                              && (l + next).contains(QLatin1String("setEnabled(false)"));
            if (note)
                continue;
            QRegularExpressionMatchIterator t = trRe().globalMatch(rest.left(cut));
            while (t.hasNext())
                out << Label{ src.first, i + 1, unescape(t.next().captured(1)) };
        }
    }
    return out;
}

/* Every text given to a push or tool button in code in ui/src: a new
   QPushButton(tr("…")) or QToolButton, the button factories' (dropDown(),
   tool(), button(), makeButton()) and setText(tr("…"))
   on a variable named ...Btn / ...Button / ...btn, or declared anywhere in
   ui/src as a QPushButton / QToolButton / QAbstractButton, whatever its
   name. (addButton() texts of dialog boxes are not read: they are answers,
   "Not now", "Apply anyway", in sentence case on purpose.) The stock .ui files are not read: they are
   QLC+'s untouched dialogs (docs/dev/UPSTREAM.md takes upstream's .ui as
   they are), so their words stay upstream's until a dialog is reworked here. */
QList<Label> buttonLabels()
{
    /* The variables declared as a push, tool or abstract button anywhere in
       ui/src (headers too), whatever they are called: setText(tr("…")) on
       one of them is a button text. */
    QHash<QString, QSet<QString>> namesByStem;   // file stem -> variables declared in its .cpp / .h
    static const QRegularExpression decl(QStringLiteral(
        "\\bQ(?:PushButton|ToolButton|AbstractButton|Action)\\s*\\*\\s*(\\w+)|"
        "\\bauto\\s*\\*?\\s*(\\w+)\\s*=\\s*(?:new Q(?:PushButton|ToolButton|Action)\\b|[\\w.>()-]*addAction\\()"));
    for (const auto &src : sources({ QStringLiteral("*.cpp"), QStringLiteral("*.h") }))
        for (const QString &l : src.second)
        {
            QRegularExpressionMatchIterator d = decl.globalMatch(l);
            while (d.hasNext())
            {
                const QRegularExpressionMatch m = d.next();
                namesByStem[QFileInfo(src.first).completeBaseName()].insert(
                    m.captured(1).isEmpty() ? m.captured(2) : m.captured(1));
            }
        }
    static const QRegularExpression call(QStringLiteral(
        "(new (QPushButton|QToolButton)\\(\\s*|\\b(dropDown|tool|button|makeButton)\\(\\s*|"
        "\\b\\w*([bB]tn|[bB]utton)\\w*(->|\\.)setText\\(\\s*|"
        "\\bQ(?:PushButton|ToolButton)\\s+\\w+\\(\\s*)"
        "tr\\(\"((?:[^\"\\\\]|\\\\.)*)\""));
    // By name only (...Btn / ...Button).
    const QRegularExpression ternary(QStringLiteral("\\b\\w*[bB](?:tn|utton)\\w*(?:->|\\.)setText\\((?=[^;]*\\?)"));
    QList<Label> out;
    for (const auto &src : sources())
    {
        const QStringList &lines = src.second;
        // Only the variables this file (or its header) declares: m_next in one
        // class must not make every m_next in the code a button.
        const QSet<QString> &names = namesByStem[QFileInfo(src.first).completeBaseName()];
        QRegularExpression byName, byNameTernary;
        if (!names.isEmpty())
        {
            const QString alt = QStringList(names.begin(), names.end()).join(QLatin1Char('|'));
            byName.setPattern(QStringLiteral("\\b(?:%1)(?:->|\\.)setText\\(\\s*tr\\(\"((?:[^\"\\\\]|\\\\.)*)\"").arg(alt));
            byNameTernary.setPattern(QStringLiteral("\\b(?:%1)(?:->|\\.)setText\\((?=[^;]*\\?)").arg(alt));
        }
        for (int i = 0; i < lines.size(); ++i)
        {
            QRegularExpressionMatchIterator t = call.globalMatch(lines.at(i));
            while (t.hasNext())
                out << Label{ src.first, i + 1, unescape(t.next().captured(6)) };
            // setText(cond ? tr("A") : tr("B")): both sides are the button's text.
            const QRegularExpressionMatch tern = ternary.match(lines.at(i));
            if (tern.hasMatch())
            {
                QString rest = lines.at(i).mid(tern.capturedEnd());
                const int tip = rest.indexOf(QLatin1String("setToolTip"));
                if (tip >= 0)
                    rest = rest.left(tip);
                QRegularExpressionMatchIterator t2 = trRe().globalMatch(rest);
                while (t2.hasNext())
                {
                    const QString text = unescape(t2.next().captured(1));
                    bool dup = false;
                    for (const Label &o : out)
                        dup = dup || (o.file == src.first && o.line == i + 1 && o.text == text);
                    if (!dup)
                        out << Label{ src.first, i + 1, text };
                }
            }
            if (!names.isEmpty())
            {
                // setText(cond ? tr("A") : tr("B")) on a declared button / action.
                const QRegularExpressionMatch nt = byNameTernary.match(lines.at(i));
                if (nt.hasMatch())
                {
                    QString rest = lines.at(i).mid(nt.capturedEnd());
                    const int tip = rest.indexOf(QLatin1String("setToolTip"));
                    if (tip >= 0)
                        rest = rest.left(tip);
                    QRegularExpressionMatchIterator t3 = trRe().globalMatch(rest);
                    while (t3.hasNext())
                    {
                        const QString text = unescape(t3.next().captured(1));
                        bool dup = false;
                        for (const Label &o : out)
                            dup = dup || (o.file == src.first && o.line == i + 1 && o.text == text);
                        if (!dup)
                            out << Label{ src.first, i + 1, text };
                    }
                }
                QRegularExpressionMatchIterator n = byName.globalMatch(lines.at(i));
                while (n.hasNext())
                {
                    const QString text = unescape(n.next().captured(1));
                    // Already read by the pattern above (a ...Btn / ...Button variable)?
                    bool dup = false;
                    QRegularExpressionMatchIterator c = call.globalMatch(lines.at(i));
                    while (c.hasNext() && !dup)
                        dup = unescape(c.next().captured(6)) == text;
                    if (!dup)
                        out << Label{ src.first, i + 1, text };
                }
            }
        }
    }
    return out;
}

/* What is wrong with @p text as a menu label, by the canon's words */
QStringList problemsOf(const QString &text)
{
    QStringList p;
    // A line of information, a question or a prompt: not an item's name.
    if (text.isEmpty() || text.at(0).isSpace() || text.startsWith(QLatin1Char('('))
        || text.startsWith(QStringLiteral("⚠")) || text.startsWith(QStringLiteral("…"))
        || text.endsWith(QLatin1Char('?')) || text.endsWith(QLatin1Char(':')))
        return p;
    if (text.contains(QLatin1String("...")))
        p << QStringLiteral("\"...\" instead of \"…\"");
    if (text.contains(QRegularExpression(QStringLiteral("\\((Ctrl|Shift|Alt|⌘)"))))
        p << QStringLiteral("a shortcut typed into the label (set it on the action)");
    // The app's own name is written as it is.
    QString words = text;
    words.remove(QStringLiteral("qlcconsole"));
    words.remove(QStringLiteral("macOS"));
    words.remove(QRegularExpression(QStringLiteral("\\d+ ms\\b")));    // a unit stays lower case
    const QString tc = ContextMenu::checkTitleCase(words);
    if (!tc.isEmpty())
        p << tc;
    return p;
}

} // namespace

void MenuWords_Test::theReaderFindsLabels()
{
    QCOMPARE(unescape(QStringLiteral("Focus This Cue\\342\\200\\246")), QStringLiteral("Focus This Cue…"));
    QCOMPARE(unescape(QStringLiteral("Say \\\"Hi\\\"")), QStringLiteral("Say \"Hi\""));

    const QList<Label> labels = menuLabels();
    // A few hundred labels: if the reader broke, it would find none and
    // pass everything.
    QVERIFY2(labels.size() > 400, qPrintable(QString::number(labels.size())));
    bool add = false, edit = false;
    for (const Label &l : labels)
    {
        add = add || l.text == QStringLiteral("Add Universe");
        edit = edit || l.text == QStringLiteral("Print Labels for the List Shown…");
    }
    QVERIFY(add);
    QVERIFY(edit);

    // And the buttons' reader.
    bool addSource = false;
    for (const Label &l : buttonLabels())
        addSource = addSource || l.text == QStringLiteral("Add Source");
    QVERIFY(addSource);
    // A QAction given its text through a name that says nothing of buttons
    // (m_lockAction->setText(tr("Lock Clip")) was read by nothing).
    bool lock = false;
    for (const Label &l : buttonLabels())
        lock = lock || l.text == QStringLiteral("Lock Clip");
    QVERIFY(lock);
    // A ternary's both sides ("Pick an effect…" was one, and went unread).
    bool pick = false;
    for (const Label &l : buttonLabels())
        pick = pick || l.text == QStringLiteral("Change Effect…");
    QVERIFY(pick);
    QVERIFY(!problemsOf(QStringLiteral("Pick an effect…")).isEmpty());
    QVERIFY(!problemsOf(QStringLiteral("Remove selected")).isEmpty());
    QVERIFY(problemsOf(QStringLiteral("Focus This Cue…")).isEmpty());

    // And the words it holds them to.
    QVERIFY(!problemsOf(QStringLiteral("Delete universe entirely…")).isEmpty());
    QVERIFY(!problemsOf(QStringLiteral("Fixture Editor...")).isEmpty());
    QVERIFY(!problemsOf(QStringLiteral("Select All (Ctrl+A)")).isEmpty());
    QVERIFY(problemsOf(QStringLiteral("Duplicate Setup to…")).isEmpty());
    QVERIFY(problemsOf(QStringLiteral("Move Up (preferred)")).isEmpty());
    QVERIFY(problemsOf(QStringLiteral("(no folder)")).isEmpty());
}

void MenuWords_Test::everyMenuLabelIsTitleCase()
{
    QStringList bad;
    for (const Label &l : menuLabels())
    {
        const QStringList p = problemsOf(l.text);
        if (!p.isEmpty())
            bad << QStringLiteral("%1:%2  \"%3\"  %4").arg(l.file).arg(l.line).arg(l.text, p.join(QStringLiteral("; ")));
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\n%1 menu label(s) off the canon "
                                                      "(docs/design/CONTEXT_MENUS.md §3.2):\n  ")
                                           .arg(bad.size()) + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::everyButtonLabelIsTitleCase()
{
    const QList<Label> labels = buttonLabels();
    // A few hundred in code: if the reader broke it would find none.
    QVERIFY2(labels.size() > 150, qPrintable(QString::number(labels.size())));
    QStringList bad;
    for (const Label &l : labels)
    {
        const QStringList p = problemsOf(l.text);
        if (!p.isEmpty())
            bad << QStringLiteral("%1:%2  \"%3\"  %4").arg(l.file).arg(l.line).arg(l.text, p.join(QStringLiteral("; ")));
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\n%1 button text(s) off the canon "
                                                      "(Title Case like menus, \"…\" for a dialog):\n  ")
                                           .arg(bad.size()) + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::noLengthIsMetresOnly()
{
    /* "%1 m" or "(metres)" in a text the person reads, with no feet text
       beside it (a feet branch within a few lines): a show in feet would
       read metres there. Format with MonitorProperties::formatStageDistance()
       or MeasurementUnits::formatLength(), or use a LengthSpinBox. */
    static const QRegularExpression metres(QStringLiteral("%\\d+ ?m\\b(?!/)|\\((metres|meters)\\)"));
    static const QRegularExpression feet(QStringLiteral("tr\\(\"[^\"]*(\\bft\\b|feet|%\\d+ ?in\\b|\\(feet\\))"));
    QStringList bad;
    for (const auto &src : sources())
    {
        const QStringList &lines = src.second;
        for (int i = 0; i < lines.size(); ++i)
        {
            QRegularExpressionMatchIterator t = trRe().globalMatch(lines.at(i));
            while (t.hasNext())
            {
                const QString text = unescape(t.next().captured(1));
                if (!metres.match(text).hasMatch())
                    continue;
                bool paired = false;
                for (int k = qMax(0, i - 4); k < qMin(lines.size(), i + 5) && !paired; ++k)
                    paired = feet.match(lines.at(k)).hasMatch();
                if (!paired)
                    bad << QStringLiteral("%1:%2  \"%3\"").arg(src.first).arg(i + 1).arg(text);
            }
        }
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\nmetres only (Settings > Units):\n  ")
                                           + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::theTabsHaveTheirNames()
{
    /* The Build tab was "Programming" (CLAUDE.md); a text that sends the
       person to "Programming" sends them to a tab that is not there. */
    static const QRegularExpression old(QStringLiteral("\\bProgramming\\b"));
    QStringList bad;
    for (const auto &src : sources())
    {
        const QStringList &lines = src.second;
        for (int i = 0; i < lines.size(); ++i)
        {
            QRegularExpressionMatchIterator t = trRe().globalMatch(lines.at(i));
            while (t.hasNext())
            {
                const QString text = unescape(t.next().captured(1));
                if (old.match(text).hasMatch())
                    bad << QStringLiteral("%1:%2  \"%3\"").arg(src.first).arg(i + 1).arg(text);
            }
        }
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\nthe old tab name:\n  ") + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::noTextNamesATabThatWasRenamed()
{
    /* The tabs read Fixtures, Timeline and Connections; the class names and
       QLC+'s words got into messages ("Patch it in the Fixture Manager").
       Whole tr() texts, their lines joined: half of these broke there.
       Nor a page Settings no longer has: one window took Show Settings' tabs
       and the General and Advanced ones (File ▸ Show Settings… still opens
       it; macOS has a System Settings ▸ General of its own), and View ▸
       Workspace ▸ Custom… took Tabs & Features…'s place. */
    static const QRegularExpression call(QStringLiteral("\\btrn?\\(\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)"));
    static const QRegularExpression piece(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    static const QRegularExpression old(QStringLiteral(
        "Fixture Manager|\\bShows tab|\\bin Inputs/Outputs|Show Settings \\x{25B8}"
        "|(?<!System )Settings \\x{25B8} (General|Advanced)\\b|\\bWorkspace \\x{25B8} Tabs & Features"));
    QStringList bad;
    int read = 0;
    for (const QString &root : { QStringLiteral(UI_SRC_DIR), QStringLiteral(UI_SRC_DIR "/../../engine/src") })
    {
        QDirIterator it(root, { QStringLiteral("*.cpp") }, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            QFile f(it.next());
            // The tour of what changed from QLC+ says the old names on purpose.
            if (QFileInfo(f).fileName() == QLatin1String("conversiontour.cpp") || !f.open(QIODevice::ReadOnly))
                continue;
            const QString src = QString::fromUtf8(f.readAll());
            QRegularExpressionMatchIterator t = call.globalMatch(src);
            while (t.hasNext())
            {
                const QRegularExpressionMatch m = t.next();
                QString text;
                QRegularExpressionMatchIterator p = piece.globalMatch(m.captured(1));
                while (p.hasNext())
                    text += unescape(p.next().captured(1));
                ++read;
                if (old.match(text).hasMatch())
                    bad << QStringLiteral("%1:%2  \"%3\"").arg(QFileInfo(f).fileName())
                               .arg(src.left(m.capturedStart()).count(QLatin1Char('\n')) + 1).arg(text);
            }
        }
    }
    QVERIFY2(read > 10000, qPrintable(QString::number(read)));
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\na tab's old name:\n  ") + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::noTextSendsYouToAHiddenBuild()
{
    /* Board Q228: Build is not a tab of the qlcconsole view (it is in
       Everything). A text that sends the person to "the Build tab", to
       Build ▸ Palettes or to Build's Move in black sends them where the view
       they work in has nothing: palettes are the Library's, the programmer
       strip is the Show Tree's too, the selection is the Workbench's. */
    static const QRegularExpression hidden(QStringLiteral(
        "Build tab|Build \\x{25B8} Palettes|Build \\x{2192} Move in black|Build's selection|a scene in Build"));
    QStringList bad;
    for (const auto &src : sources())
    {
        const QStringList &lines = src.second;
        for (int i = 0; i < lines.size(); ++i)
        {
            QRegularExpressionMatchIterator t = trRe().globalMatch(lines.at(i));
            while (t.hasNext())
            {
                const QString text = unescape(t.next().captured(1));
                if (hidden.match(text).hasMatch())
                    bad << QStringLiteral("%1:%2  \"%3\"").arg(src.first).arg(i + 1).arg(text);
            }
        }
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\nsends you to Build, hidden in the qlcconsole view:\n  ")
                                           + bad.join(QStringLiteral("\n  "))));
}

void MenuWords_Test::noStudentTextSendsYouToAHiddenPlace()
{
    /* A place a Student-level text may not send you to, and the registry row
       that hides it (a tab row names its tab). The row must exist and sit
       above Student: a place with no row is a place nobody has decided. */
    struct Place { QString phrase; QString key; };
    QList<Place> places = {
        { QStringLiteral("Workbench"), QStringLiteral("showtree.workbench") },
        { QStringLiteral("Overlapping layers"), QStringLiteral("showtree.cue.mix") },
        { QStringLiteral("At timecode"), QStringLiteral("showtree.timecode") },
        { QStringLiteral("Follow timecode"), QStringLiteral("showtree.timecode") },
        { QStringLiteral("Focus This Cue"), QStringLiteral("showtree.focuscue") },
        { QStringLiteral("Convert to Tracking"), QStringLiteral("showtree.reuse") },
        { QStringLiteral("Detach to Plain"), QStringLiteral("showtree.reuse") },
        { QStringLiteral("Patch Inventory"), QStringLiteral("fixtures.inventory") },
        { QStringLiteral("Add to Inventory"), QStringLiteral("fixtures.inventory") },
        { QStringLiteral("Print Labels"), QStringLiteral("fixtures.tools") },
        { QStringLiteral("Plot Symbol"), QStringLiteral("fixtures.rules") },
        { QStringLiteral("Edit Focus Calls"), QStringLiteral("studio.venues") },
        { QStringLiteral("Add Truss"), QStringLiteral("studio.structures") },
    };
    for (const LevelRegistry::Row &r : LevelRegistry::rows())
        if (r.treatment == ShowLevel::Tab)
            places << Place{ r.tab + QStringLiteral(" tab"), r.key };
    for (const Place &p : places)
    {
        const LevelRegistry::Row *row = LevelRegistry::row(p.key);
        QVERIFY2(row != nullptr, qPrintable(p.key + " has no registry row"));
        QVERIFY2(row->level > ShowLevel::Student, qPrintable(p.key));
    }

    // Student-level text: the glossary, the Teaching tips, the Run tab. Any
    // string literal (tr() or a translate-noop) counts.
    static const QRegularExpression literal(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    const QStringList files = { QStringLiteral(UI_SRC_DIR "/teachingtips.cpp"),
                                QStringLiteral(UI_SRC_DIR "/cuerunner.cpp"),
                                QStringLiteral(UI_SRC_DIR "/../../engine/src/teachingglossary.cpp") };
    QStringList bad;
    int scanned = 0;
    for (const QString &path : files)
    {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QStringList lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i)
        {
            QRegularExpressionMatchIterator it = literal.globalMatch(lines.at(i));
            while (it.hasNext())
            {
                const QString text = unescape(it.next().captured(1));
                ++scanned;
                for (const Place &p : places)
                    if (text.contains(p.phrase))
                        bad << QStringLiteral("%1:%2  \"%3\" names %4 (hidden at Student: %5)")
                                   .arg(QFileInfo(path).fileName()).arg(i + 1).arg(text, p.phrase, p.key);
            }
        }
    }
    QVERIFY2(scanned > 200, qPrintable(QString::number(scanned)));
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("\nsends a Student to a hidden place:\n  ")
                                           + bad.join(QStringLiteral("\n  "))));
}

QTEST_MAIN(MenuWords_Test)
