/*
  Q Light Controller Plus - qlcconsole
  desksetupwindow.cpp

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
#include <QVBoxLayout>
#include <QPointer>
#include <QScreen>

#include "desksetupwindow.h"
#include "desksetuppanel.h"
#include "doc.h"

DeskSetupWindow::DeskSetupWindow(Doc *doc, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("deskSetupWindow"));
    setWindowTitle(tr("Desk Set-Up"));
    setProperty("helpTopic", QStringLiteral("control-surfaces.md#this-computers-desk"));
    setModal(false);
    QVBoxLayout *lay = new QVBoxLayout(this);
    m_panel = new DeskSetupPanel(doc, this, DeskSetupPanel::Both);
    lay->addWidget(m_panel, 1);
    QDialogButtonBox *close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::close);
    lay->addWidget(close);
    resize(sizeHint().expandedTo(QSize(560, 420)));
}

DeskSetupWindow *DeskSetupWindow::open(Doc *doc, QWidget *parent, bool hazards)
{
    static QPointer<DeskSetupWindow> s_open;
    QWidget *top = parent != nullptr ? parent->window() : nullptr;
    if (s_open != nullptr && s_open->panel() != nullptr && s_open->parentWidget() == top)
    {
        if (hazards)
            s_open->panel()->showHazards();
        s_open->show();
        s_open->raise();
        s_open->activateWindow();
        return s_open;
    }
    delete s_open;
    DeskSetupWindow *w = new DeskSetupWindow(doc, top);
    w->setAttribute(Qt::WA_DeleteOnClose);
    if (hazards)
        w->panel()->showHazards();
    s_open = w;
    w->show();
    w->raise();
    w->activateWindow();
    return w;
}
