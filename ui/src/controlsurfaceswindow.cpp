/*
  Q Light Controller Plus - qlcconsole
  controlsurfaceswindow.cpp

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
#include <QPointer>
#include <QScrollArea>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "desksetuppanel.h"
#include "doc.h"

namespace
{
QScrollArea *scrolled(QWidget *page, const QString &name, QWidget *parent)
{
    // Each tab scrolls, so the window fits a 1024x640 screen whatever a show holds.
    QScrollArea *s = new QScrollArea(parent);
    s->setObjectName(name);
    s->setFrameShape(QFrame::NoFrame);
    s->setWidgetResizable(true);
    s->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    s->setWidget(page);
    return s;
}
}

ControlSurfacesWindow::ControlSurfacesWindow(Doc *doc, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("controlSurfacesWindow"));
    setWindowTitle(tr("Control Surfaces"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#the-control-surfaces-window"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);
    m_tabs = new QTabWidget(this);
    m_tabs->setObjectName(QStringLiteral("controlSurfacesTabs"));
    m_tabs->setDocumentMode(true);
    m_boards = new ControlSurfaceBoards(doc);
    m_roles = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::RolesOnly);
    m_hazards = new DeskSetupPanel(doc, nullptr, DeskSetupPanel::HazardsOnly);
    m_tabs->addTab(scrolled(m_boards, QStringLiteral("controlSurfacesBoardsScroll"), m_tabs), tr("Boards"));
    m_tabs->addTab(scrolled(m_roles, QStringLiteral("controlSurfacesRolesScroll"), m_tabs), tr("Desk Roles"));
    m_tabs->addTab(scrolled(m_hazards, QStringLiteral("controlSurfacesHazardsScroll"), m_tabs), tr("Hazards"));
    m_tabs->setCurrentIndex(qBound(0, QSettings().value(QStringLiteral("controlSurfacesWindow/tab"), 0).toInt(), 2));
    connect(m_tabs, &QTabWidget::currentChanged, this, [](int index) {
        QSettings().setValue(QStringLiteral("controlSurfacesWindow/tab"), index);
    });
    lay->addWidget(m_tabs, 1);
    QDialogButtonBox *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::close);
    lay->addWidget(close);
    resize(sizeHint().expandedTo(QSize(640, 420)).boundedTo(QSize(900, 560)));
}

void ControlSurfacesWindow::showTab(Tab tab)
{
    m_tabs->setCurrentIndex(int(tab));
}

ControlSurfacesWindow *ControlSurfacesWindow::open(Doc *doc, QWidget *parent, int tab)
{
    static QPointer<ControlSurfacesWindow> s_open;
    QWidget *top = parent != nullptr ? parent->window() : nullptr;
    // A window just closed is waiting to be deleted: never raised again, only replaced.
    if (s_open != nullptr && !s_open->isVisible())
    {
        s_open->hide();
        delete s_open;
    }
    if (s_open != nullptr && s_open->parentWidget() == top)
    {
        if (tab >= 0)
            s_open->showTab(Tab(tab));
        s_open->show();
        s_open->raise();
        s_open->activateWindow();
        return s_open;
    }
    delete s_open;
    ControlSurfacesWindow *w = new ControlSurfacesWindow(doc, top);
    w->setAttribute(Qt::WA_DeleteOnClose);
    if (tab >= 0)
        w->showTab(Tab(tab));
    s_open = w;
    w->show();
    w->raise();
    w->activateWindow();
    return w;
}
