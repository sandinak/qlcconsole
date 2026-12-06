/*
  Q Light Controller Plus - qlcconsole
  newboarddialog.cpp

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

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

#include "newboarddialog.h"
#include "controlsurfaceswindow.h"
#include "doc.h"
#include "ioplugincache.h"
#include "qlcioplugin.h"
#include "surfaceautopatch.h"
#include "surfacelayout.h"
#include "surfacesetup.h"

NewBoardDialog::NewBoardDialog(Doc *doc, const QString &plugin, const QString &device, const QString &defaultLayout,
                               const QStringList &layouts, QWidget *parent)
    : QDialog(parent)
    , m_doc(doc)
    , m_plugin(plugin)
    , m_device(device)
    , m_layouts(layouts)
    , m_group(new QButtonGroup(this))
{
    setObjectName(QStringLiteral("newBoardDialog"));
    const SurfaceLayout def = SurfaceLayout::forProfile(defaultLayout);
    const QString board = def.isValid() ? def.shortName() : device;
    setWindowTitle(tr("Set up %1 on this computer?").arg(board));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#setting-up-a-controller"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);
    QLabel *intro = new QLabel(tr("%1 is plugged in, and this computer has not set it up before. Pick the layout "
                                  "it is to be set up with.").arg(device), this);
    intro->setObjectName(QStringLiteral("newBoardIntro"));
    intro->setWordWrap(true);
    lay->addWidget(intro);
    for (const QString &name : std::as_const(m_layouts))
    {
        const SurfaceLayout l = SurfaceLayout::forProfile(name);
        QRadioButton *r = new QRadioButton(name == defaultLayout ? tr("%1 (Default)").arg(name) : name, this);
        r->setObjectName(QStringLiteral("newBoardLayout"));
        r->setProperty("layout", name);
        r->setToolTip(l.isValid() ? l.name() : name);
        r->setChecked(name == defaultLayout);
        m_group->addButton(r);
        lay->addWidget(r);
    }
    if (m_group->checkedButton() == nullptr && !m_group->buttons().isEmpty())
        m_group->buttons().first()->setChecked(true);
    QDialogButtonBox *box = new QDialogButtonBox(this);
    QPushButton *set = box->addButton(tr("Set Up"), QDialogButtonBox::AcceptRole);
    set->setObjectName(QStringLiteral("newBoardSetUp"));
    set->setDefault(true);
    set->setEnabled(!m_layouts.isEmpty());
    QPushButton *now = box->addButton(tr("Not Now"), QDialogButtonBox::RejectRole);
    now->setObjectName(QStringLiteral("newBoardNotNow"));
    now->setToolTip(tr("Leave it. This asks again the next time it is plugged in."));
    QPushButton *nev = box->addButton(tr("Never Set Up by Itself"), QDialogButtonBox::DestructiveRole);
    nev->setObjectName(QStringLiteral("newBoardNever"));
    nev->setToolTip(tr("Never set it up by itself on this computer. Control ▸ Control Surfaces…, its row, still sets it up."));
    QPushButton *all = box->addButton(tr("Control Surfaces…"), QDialogButtonBox::ActionRole);
    all->setObjectName(QStringLiteral("newBoardControlSurfaces"));
    all->setToolTip(tr("Control ▸ Control Surfaces…: every board this computer has found, with its layout, Set Up and Remove."));
    connect(all, &QPushButton::clicked, this, [this]() { ControlSurfacesWindow::open(m_doc, parentWidget()); });
    connect(set, &QPushButton::clicked, this, &NewBoardDialog::setUp);
    connect(now, &QPushButton::clicked, this, &NewBoardDialog::notNow);
    connect(nev, &QPushButton::clicked, this, &NewBoardDialog::never);
    lay->addWidget(box);
    resize(sizeHint().expandedTo(QSize(420, 0)));
}

QString NewBoardDialog::pickedLayout() const
{
    QAbstractButton *b = m_group->checkedButton();
    return b != nullptr ? b->property("layout").toString() : QString();
}

void NewBoardDialog::setUp()
{
    m_answer = SetUp;
    QLCIOPlugin *plugin = m_doc->ioPluginCache() != nullptr ? m_doc->ioPluginCache()->plugin(m_plugin) : nullptr;
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->autoPatch()->setUp(plugin, m_device, pickedLayout());
    close();
}

void NewBoardDialog::notNow()
{
    m_answer = NotNow;
    close();
}

void NewBoardDialog::never()
{
    m_answer = Never;
    SurfaceAutoPatch::setDeclined(m_device, true);
    close();
}

NewBoardDialog *NewBoardDialog::ask(Doc *doc, QWidget *parent, const QString &plugin, const QString &device,
                                    const QString &defaultLayout, const QStringList &layouts)
{
    static QHash<QString, QPointer<NewBoardDialog>> s_open;
    QWidget *top = parent != nullptr ? parent->window() : nullptr;
    if (QPointer<NewBoardDialog> w = s_open.value(device))
    {
        w->show();
        w->raise();
        return w;
    }
    NewBoardDialog *w = new NewBoardDialog(doc, plugin, device, defaultLayout, layouts, top);
    w->setAttribute(Qt::WA_DeleteOnClose);
    s_open.insert(device, w);
    w->show();
    w->raise();
    w->activateWindow();
    return w;
}
