/*
  Q Light Controller Plus - qlcconsole fork
  desk.cpp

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

/* One of the two computers of tools/twodesks: loaded into the app itself
   (LD_PRELOAD, DYLD_INSERT_LIBRARIES), it does what the person at it would.
   Asked by a file: $DESK_DIR/in has one line, the answer is $DESK_DIR/out.

     state                       the title, what is said, the questions open
     tab Show Tree               go to that tab
     type cue + "A1"             a command in the Show Tree's line, and Return
     menu File/Save              choose it (its beginning is enough)
     list File/Earlier Saves     what is in that menu
     press Replace               that button of the question
     slot slotAutosave           call that slot of the App
     size 1440x900, shot F.png   the window, for a picture of it */

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QRegularExpression>
#include <QSettings>
#include <QTabWidget>
#include <QTimer>

#include <dlfcn.h>

static QString dirOf() { return QString::fromLocal8Bit(qgetenv("DESK_DIR")); }

static QString plain(QString s) { return s.remove(QLatin1Char('&')).section(QLatin1Char('\t'), 0, 0).simplified(); }

static QMainWindow *mainWindow()
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (w->inherits("App"))
            return qobject_cast<QMainWindow *>(w);
    return nullptr;
}

static QString describe()
{
    QStringList said;
    if (QMainWindow *app = mainWindow())
        said << QStringLiteral("title %1").arg(app->windowTitle());
    for (QWidget *w : QApplication::topLevelWidgets())
    {
        if (!w->isVisible() || w->inherits("App") || w->inherits("QSlider"))
            continue;
        QStringList buttons;
        for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
            if (b->isVisible() && !b->text().isEmpty())
                buttons << plain(b->text());
        QString text;
        if (QMessageBox *box = qobject_cast<QMessageBox *>(w))
            text = box->text() + QStringLiteral(" // ") + box->informativeText();
        else
            for (QLabel *l : w->findChildren<QLabel *>())
                if (l->isVisible())
                    text += l->text() + QStringLiteral(" / ");
        said << QStringLiteral("window %1 \"%2\" modal=%3 text=\"%4\" buttons=[%5]")
                    .arg(QString::fromLatin1(w->metaObject()->className()), w->windowTitle())
                    .arg(w->isModal()).arg(text.left(900).simplified(), buttons.mid(0, 12).join(QStringLiteral(", ")));
    }
    if (QMainWindow *app = mainWindow())
        for (QLabel *l : app->findChildren<QLabel *>())
            if (l->isVisible() && l->text().contains(QRegularExpression(QStringLiteral("computer|Earlier Saves|Autosave|nsaved|Saved|save"))))
                said << QStringLiteral("label %1: %2").arg(l->objectName(), l->text().simplified());
    return said.join(QLatin1Char('\n'));
}

static QAction *actionNamed(const QString &path)
{
    // "File/Earlier Saves/…": by the menu it is in
    QMainWindow *app = mainWindow();
    if (app == nullptr)
        return nullptr;
    const QStringList parts = path.split(QLatin1Char('/'));
    if (parts.size() == 1)
    {
        for (QAction *a : app->findChildren<QAction *>())
            if (plain(a->text()) == parts.first())
                return a;
        return nullptr;
    }
    for (QMenu *m : app->findChildren<QMenu *>())
        if (plain(m->title()) == parts.at(parts.size() - 2))
        {
            emit m->aboutToShow();
            for (QAction *a : m->actions())
                if (plain(a->text()) == parts.last())
                    return a;
            for (QAction *a : m->actions())
                if (plain(a->text()).startsWith(parts.last()))
                    return a;
        }
    return nullptr;
}

static void key(QWidget *w, int k)
{
    QKeyEvent down(QEvent::KeyPress, k, Qt::NoModifier, k == Qt::Key_Return ? QStringLiteral("\r") : QString());
    QCoreApplication::sendEvent(w, &down);
    QKeyEvent up(QEvent::KeyRelease, k, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &up);
}

static QString answer(const QString &line)
{
    const QString verb = line.section(QLatin1Char(' '), 0, 0);
    const QString rest = line.section(QLatin1Char(' '), 1);
    QMainWindow *app = mainWindow();
    if (verb == QLatin1String("state"))
        return app == nullptr ? QStringLiteral("no window yet") : describe();
    if (app == nullptr)
        return QStringLiteral("ERROR no window yet");
    if (verb == QLatin1String("type"))
    {
        QWidget *bar = app->findChild<QWidget *>(QStringLiteral("stCommandBar"));
        QLineEdit *edit = bar == nullptr ? nullptr : bar->findChild<QLineEdit *>();
        if (edit == nullptr)
            return QStringLiteral("ERROR no command line");
        edit->setText(rest);
        key(edit, Qt::Key_Return);
        return QStringLiteral("typed; line now \"%1\"").arg(edit->text());
    }
    if (verb == QLatin1String("menu") || verb == QLatin1String("list"))
    {
        QAction *a = actionNamed(rest);
        if (verb == QLatin1String("list"))
        {
            QStringList items;
            if (a != nullptr && a->menu() != nullptr)
            {
                emit a->menu()->aboutToShow();
                for (QAction *i : a->menu()->actions())
                    items << (i->isSeparator() ? QStringLiteral("----") : plain(i->text()))
                                 + (i->isEnabled() ? QString() : QStringLiteral(" (grey)"));
            }
            return items.isEmpty() ? QStringLiteral("ERROR no list") : items.join(QLatin1Char('\n'));
        }
        if (a == nullptr)
            return QStringLiteral("ERROR no action ") + rest;
        if (!a->isEnabled())
            return QStringLiteral("ERROR greyed ") + rest;
        QTimer::singleShot(0, a, &QAction::trigger);
        return QStringLiteral("ok ") + a->text();
    }
    if (verb == QLatin1String("tab"))
    {
        QStringList names;
        for (QTabWidget *t : app->findChildren<QTabWidget *>())
            for (int i = 0; i < t->count(); ++i)
            {
                names << plain(t->tabText(i));
                if (plain(t->tabText(i)) == rest)
                {
                    t->setCurrentIndex(i);
                    return QStringLiteral("ok tab ") + rest;
                }
            }
        return QStringLiteral("ERROR no tab: ") + names.join(QStringLiteral(", "));
    }
    if (verb == QLatin1String("press"))
    {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && !w->inherits("App"))
                for (QAbstractButton *b : w->findChildren<QAbstractButton *>())
                    if (b->isVisible() && plain(b->text()).startsWith(rest))
                    {
                        QTimer::singleShot(0, b, &QAbstractButton::click);
                        return QStringLiteral("ok pressed ") + plain(b->text());
                    }
        return QStringLiteral("ERROR no button ") + rest;
    }
    if (verb == QLatin1String("slot"))
    {
        const bool ok = QMetaObject::invokeMethod(app, rest.toLatin1().constData(), Qt::QueuedConnection);
        return ok ? QStringLiteral("ok ") + rest : QStringLiteral("ERROR no slot ") + rest;
    }
    if (verb == QLatin1String("shot"))
    {
        QWidget *w = QApplication::activeModalWidget();
        for (QWidget *top : QApplication::topLevelWidgets())
            if (w == nullptr && top->isVisible() && top->inherits("StartupWindow"))
                w = top;
        const bool ok = (w != nullptr ? w : app)->grab().save(rest);
        return ok ? QStringLiteral("ok ") + rest : QStringLiteral("ERROR shot");
    }
    if (verb == QLatin1String("size"))
    {
        app->resize(rest.section(QLatin1Char('x'), 0, 0).toInt(), rest.section(QLatin1Char('x'), 1, 1).toInt());
        return QStringLiteral("ok");
    }
    return QStringLiteral("ERROR what: ") + line;
}

static void tick()
{
    const QString in = dirOf() + QStringLiteral("/in");
    if (!QFile::exists(in))
        return;
    QFile f(in);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QString line = QString::fromUtf8(f.readAll()).trimmed();
    f.close();
    f.remove();
    QFile out(dirOf() + QStringLiteral("/out.part"));
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        out.write(answer(line).toUtf8() + '\n');
        out.close();
        QFile::remove(dirOf() + QStringLiteral("/out"));
        out.rename(dirOf() + QStringLiteral("/out"));
    }
}

static void begin()
{
    // The question a recovery copy asks is held back offscreen; there is somebody to answer it here.
    if (bool *asks = static_cast<bool *>(dlsym(RTLD_DEFAULT, "_ZN3App22s_askRecoveryOffscreenE")))
        *asks = true;
    else
        qWarning() << "DESK: can't ask about recovery";
    if (dirOf().isEmpty() || qobject_cast<QApplication *>(QCoreApplication::instance()) == nullptr)
        return;
    // Its own settings, never this user's.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dirOf() + QStringLiteral("/settings"));
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QTimer *t = new QTimer(QCoreApplication::instance());
    QObject::connect(t, &QTimer::timeout, []() { tick(); });
    t->start(100);
}
Q_COREAPP_STARTUP_FUNCTION(begin)
