/*
  Q Light Controller Plus - qlcconsole
  startupwindow.cpp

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

#include <QApplication>
#include <QGuiApplication>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QEventLoop>
#include <QScrollBar>
#include <QScreen>
#include <QLabel>
#include <QIcon>
#include <QFont>
#include <QFrame>

#include "startupwindow.h"
#include "qlcconfig.h"

StartupWindow::StartupWindow(int totalSteps, QWidget *parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_layout(NULL)
    , m_log(NULL)
    , m_bar(NULL)
    , m_step(0)
{
    setFixedSize(480, 360);
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_layout = new QVBoxLayout(this);

    QHBoxLayout *header = new QHBoxLayout;
    // Stretches on both sides centre the whole icon+title+version block in
    // the window, instead of pinning it to the left edge.
    header->addStretch();
    QLabel *icon = new QLabel(this);
    // Drawn for the screen's pixel ratio, so it is sharp on a HiDPI display.
    icon->setPixmap(QIcon(":/qlcconsole.png").pixmap(QSize(48, 48), devicePixelRatioF()));
    header->addWidget(icon);

    QVBoxLayout *titleBox = new QVBoxLayout;
    // The release, as --version and the About box give it: "qlcconsole
    // 0.3.0" -- what a user quotes when asking for help.
    QLabel *name = new QLabel(QStringLiteral(APPNAME " " QLCCONSOLE_VERSION), this);
    name->setObjectName(QStringLiteral("startupVersion"));
    name->setAlignment(Qt::AlignHCenter);
    QFont nameFont = name->font();
    nameFont.setBold(true);
    nameFont.setPointSize(nameFont.pointSize() + 4);
    name->setFont(nameFont);
    // The build it is, as the About box gives it: the build id and the
    // commit, smaller.
    QLabel *version = new QLabel(QStringLiteral("build " APPVERSION " (" QLCCONSOLE_GITREV ")"), this);
    version->setObjectName(QStringLiteral("startupBuild"));
    version->setAlignment(Qt::AlignHCenter);
    version->setTextInteractionFlags(Qt::TextSelectableByMouse);
    // Every theme in App::applyTheme() sets WindowText explicitly for
    // exactly this reason -- it's guaranteed readable against Window.
    // palette(mid) (shadow/groove tone, never meant for text) was tried
    // here first and came out too faint on more than one theme; a plain,
    // slightly smaller font gives the same "secondary" feel without
    // gambling on contrast.
    QFont versionFont = version->font();
    versionFont.setPointSize(qMax(versionFont.pointSize() - 1, 6));
    version->setFont(versionFont);
    titleBox->addWidget(name);
    titleBox->addWidget(version);
    header->addLayout(titleBox);
    header->addStretch();

    m_layout->addLayout(header);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setFrameStyle(QFrame::NoFrame);
    m_layout->addWidget(m_log, 1);

    m_bar = new QProgressBar(this);
    m_bar->setRange(0, totalSteps);
    m_bar->setValue(0);
    m_bar->setTextVisible(false);
    m_layout->addWidget(m_bar);

    QScreen *scr = QGuiApplication::primaryScreen();
    if (scr != NULL)
    {
        const QRect avail = scr->availableGeometry();
        move(avail.center().x() - width() / 2, avail.center().y() - height() / 2);
    }
}

void StartupWindow::beginStep(const QString &text)
{
    m_step++;
    m_bar->setValue(m_step);
    m_log->appendHtml(QStringLiteral("<b>%1</b>").arg(text.toHtmlEscaped()));
    m_log->verticalScrollBar()->setValue(m_log->verticalScrollBar()->maximum());
    QApplication::processEvents();
}

void StartupWindow::logDetail(const QString &text)
{
    m_log->appendPlainText(QStringLiteral("    %1").arg(text));
    m_log->verticalScrollBar()->setValue(m_log->verticalScrollBar()->maximum());
    QApplication::processEvents();
}

bool StartupWindow::askYesNo(const QString &question)
{
    return ask(question, QStringList() << tr("Yes") << tr("No")) == 0;
}

int StartupWindow::ask(const QString &question, const QStringList &answers,
                       const QString &detail, int preferred)
{
    logDetail(detail.isEmpty() ? question : question + QLatin1Char(' ') + detail);

    /* In the log's place while it waits: the question, what it means in
       full, and the answers under them. It was one line under the log, with
       its explanation cut off at the log's last line. */
    m_log->hide();
    m_bar->hide();
    QWidget *bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("StartupQuestion"));
    QVBoxLayout *column = new QVBoxLayout(bar);
    column->setContentsMargins(12, 12, 12, 0);
    column->setSpacing(10);
    QLabel *label = new QLabel(question, bar);
    label->setWordWrap(true);
    QFont bold = label->font();
    bold.setBold(true);
    bold.setPointSizeF(bold.pointSizeF() + 2);
    label->setFont(bold);
    column->addWidget(label);
    if (!detail.isEmpty())
    {
        QLabel *more = new QLabel(detail, bar);
        more->setObjectName(QStringLiteral("StartupQuestionDetail"));
        more->setWordWrap(true);
        column->addWidget(more);
    }
    column->addStretch(1);
    QHBoxLayout *row = new QHBoxLayout;
    row->addStretch(1);
    column->addLayout(row);

    int result = -1;
    QEventLoop loop;
    for (int i = 0; i < answers.count(); ++i)
    {
        QPushButton *button = new QPushButton(answers.at(i), bar);
        row->addWidget(button);
        if (i == preferred)
            button->setDefault(true);
        connect(button, &QPushButton::clicked, &loop, [&result, &loop, i]() { result = i; loop.quit(); });
    }
    // Where the log was (indices: header layout, log, [this], bar).
    m_layout->insertWidget(m_layout->count() - 1, bar, 1);

    loop.exec();

    m_layout->removeWidget(bar);
    delete bar;
    m_log->show();
    m_bar->show();

    if (result >= 0 && result < answers.count())
        logDetail(QStringLiteral("-> %1").arg(answers.at(result)));

    return result;
}
