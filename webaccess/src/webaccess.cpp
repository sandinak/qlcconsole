/*
  Q Light Controller Plus
  webaccess.cpp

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

#include <QDebug>
#include <QMap>
#include <QUrl>
#include <climits>
#include <qmath.h>

#include "webaccesssimpledesk.h"
#include "webaccessnetwork.h"
#include "commonjscss.h"
#include "vcaudiotriggers.h"
#include "virtualconsole.h"
#include "rgbalgorithm.h"
#include "vcsoloframe.h"
#include "simpledesk.h"
#include "webaccess.h"
#include <QTimer>
#include "vccuelist.h"
#include "vcbutton.h"
#include "vcslider.h"
#include "function.h"
#include "vcmatrix.h"
#include "vclabel.h"
#include "vcframe.h"
#include "vcframepageshortcut.h"
#include "vcclock.h"
#include "vcxypad.h"
#include "chaser.h"
#include "webaccesshome.h"
#include "webaccessrun.h"
#include "webaccessspotter.h"
#include "webaccesscrew.h"
#include "webaccesscalls.h"
#include "showoperate.h"
#include "showwebaccess.h"
#include "crewcalls.h"
#include "webaccessfocus.h"
#include "doc.h"
#include "grandmaster.h"
#include "qhttprequest.h"
#include "qhttpresponse.h"
#include "qhttpconnection.h"
#include "qlcconfig.h"


WebAccess::WebAccess(Doc *doc, VirtualConsole *vcInstance, SimpleDesk *sdInstance,
                     int portNumber, bool enableAuth, QString passwdFile,
                     const QHostAddress &bindAddress, QObject *parent) :
    WebAccessBase(doc, vcInstance, sdInstance, portNumber, enableAuth, passwdFile, bindAddress, parent)
{
    connect(m_vc, SIGNAL(loaded()),
            this, SLOT(slotVCLoaded()));

    m_run = new WebAccessRun(m_doc, this);
    connect(m_run, &WebAccessRun::stateChanged, this, &WebAccess::slotRunState);
    m_focus = new WebAccessFocus(m_doc, m_run, this);
    connect(m_focus, &WebAccessFocus::stateChanged, this, &WebAccess::slotFocusState);
    m_spotter = new WebAccessSpotter(m_doc, this);
    /* Each page's connection id: the keeper knows which phone holds and
       arms what by it, so the network thread's beats renew only their own. */
    m_spotter->setPhoneIds([this](const void *client) -> quint64 {
        for (QHttpConnection *conn : std::as_const(m_webSocketsList))
            if (conn == client)
                return conn->id();
        return 0;
    });
    connect(m_spotter, &WebAccessSpotter::stateChanged, this, &WebAccess::slotSpotterState);
    m_crew = new WebAccessCrew(m_doc, this);
    connect(m_crew, &WebAccessCrew::stateChanged, this, &WebAccess::slotCrewState);
    connect(m_crew, &WebAccessCrew::bookChanged, this, &WebAccess::slotCallsBook);
}

WebAccess::~WebAccess()
{
    // The page list goes before the spotter page's teardown: it asks nothing of it.
    if (m_spotter != nullptr)
        m_spotter->setPhoneIds(nullptr);
    // The server is off: no page is there (the Run tab's Remotes).
    if (m_doc->webAccess() != nullptr)
    {
        m_doc->webAccess()->setRunClients(0);
        m_doc->webAccess()->setFocusClients(0);
    }
}

void WebAccess::slotHandleHTTPRequest(QHttpRequest *req, QHttpResponse *resp)
{
    WebAccessUser user;
    if (!authenticateRequest(req, resp, user))
        return;

    /* A page from the crew network (Settings ▸ Web Pages ▸ Phones join) gets the
       crew and spotter pages only (and their socket, whose messages are checked in
       slotHandleWebSocketRequest()): the Virtual Console, the Run page and the rest
       stay where web access's reach puts them. The plain address names those pages. */
    const bool crewNetwork = phoneOnlyPeer(QHostAddress(req->remoteAddress()));
    const bool plain = req->method() == QHttpRequest::HTTP_GET
                       && (req->url().path().isEmpty() || req->url().path() == QLatin1String("/"));
    if (crewNetwork && !plain)
    {
        const QString path = req->url().path();
        // The socket exactly as handleCommonHTTPRequest() takes it ("/qlcplusWS?x" would be the VC page).
        const bool socket = req->url().toString() == QLatin1String("/qlcplusWS");
        if (req->method() != QHttpRequest::HTTP_GET
            || (path != QLatin1String("/crew") && path != QLatin1String("/calls") && path != QLatin1String("/spotter")
                && !socket))
        {
            sendForbidden(resp, tr("The crew network reaches the crew and spotter pages only."));
            return;
        }
    }

    // The plain address: a button for each phone page. The Virtual Console's page is a link down.
    if (plain)
    {
        sendHtmlResponse(resp, WebAccessHome::html(crewNetwork      ? WebAccessHome::CrewNetwork
                                                   : user.setupOnly ? WebAccessHome::FirstAdmin
                                                                    : WebAccessHome::Anyone));
        return;
    }

    QString reqUrl = req->url().toString();
    QString content;

    // The phone Run page: any visitor that got in may look at it; what it
    // sends is checked per command (remote GO, the PIN, the account's level)
    if (req->url().path() == QLatin1String("/run") && req->method() == QHttpRequest::HTTP_GET)
    {
        if (!permits(&user, LOGGED_IN_LEVEL))
            sendForbidden(resp, tr("Log in to use the Run page."));
        else
            sendHtmlResponse(resp, WebAccessRun::html());
        return;
    }
    // A spotter's phone (board Q403 A): the same rules as the Run page
    if (req->url().path() == QLatin1String("/spotter") && req->method() == QHttpRequest::HTTP_GET)
    {
        if (!permits(&user, LOGGED_IN_LEVEL))
            sendForbidden(resp, tr("Log in to use the spotter page."));
        else
            sendHtmlResponse(resp, WebAccessSpotter::html());
        return;
    }
    // A crew station's phone (docs/design/CREW_CALLS.md): the same rules as the Run page
    if (req->url().path() == QLatin1String("/crew") && req->method() == QHttpRequest::HTTP_GET)
    {
        if (!permits(&user, LOGGED_IN_LEVEL))
            sendForbidden(resp, tr("Log in to use the crew page."));
        else
            sendHtmlResponse(resp, WebAccessCrew::html());
        return;
    }
    // The stage manager's view of every call (docs/design/CREW_CALLS.md): the same rules
    if (req->url().path() == QLatin1String("/calls") && req->method() == QHttpRequest::HTTP_GET)
    {
        if (!permits(&user, LOGGED_IN_LEVEL))
            sendForbidden(resp, tr("Log in to use the stage manager's view."));
        else
            sendHtmlResponse(resp, WebAccessCalls::html());
        return;
    }
    // The focus remote (Steam Deck, phone): the same rules as the Run page
    if (req->url().path() == QLatin1String("/focus") && req->method() == QHttpRequest::HTTP_GET)
    {
        if (!permits(&user, LOGGED_IN_LEVEL))
            sendForbidden(resp, tr("Log in to use the focus remote."));
        else
            sendHtmlResponse(resp, WebAccessFocus::html());
        return;
    }

    // QLC+'s own page: the Virtual Console, with Simple Desk and Configuration (it was at the plain address)
    if (req->url().path() == WebAccessHome::oldPagePath() && req->method() == QHttpRequest::HTTP_GET)
    {
        sendHtmlResponse(resp, getVCHTML());
        return;
    }

    qDebug() << Q_FUNC_INFO << req->methodString() << req->url();

    CommonRequestResult commonResult = handleCommonHTTPRequest(req, resp, user, reqUrl, content);
    if (commonResult == CommonRequestResult::Handled)
        return;
    if (commonResult == CommonRequestResult::ContentReady)
    {
        sendHtmlResponse(resp, content);
        return;
    }

    content = getVCHTML();
    sendHtmlResponse(resp, content);
}

void WebAccess::handleProjectLoad(const QByteArray &projectXml)
{
    emit loadProject(QString(projectXml).toUtf8());
}

/* A widget's picture, as the page asks for it: its path on this computer
   (on Windows C:\tmp\pic.jpg turned into /c//tmp/pic.jpg to cheat the
   browser), percent-encoded for the CSS. */
static QString webImagePath(QString imgPath)
{
#if defined(WIN32) || defined(Q_OS_WIN)
    if (imgPath.contains(':'))
    {
        imgPath.prepend('/');
        imgPath.replace(':', '/');
    }
#endif
    return imgPath;
}

bool WebAccess::isShowImage(const QString &path) const
{
    if (m_vc == nullptr || m_vc->contents() == nullptr || path.isEmpty())
        return false;
    QList<VCWidget *> widgets = m_vc->contents()->findChildren<VCWidget *>();
    widgets.prepend(m_vc->contents());
    for (VCWidget *w : widgets)
    {
        const QString bg = w->backgroundImage();
        if (!bg.isEmpty() && webImagePath(bg) == path)
            return true;
    }
    return false;
}

bool WebAccess::storeFixtureDefinition(const QString &fxName, const QByteArray &fixtureXML)
{
    qDebug() << "Fixture name:" << fxName;
    qDebug() << "Fixture XML:\n\n" << fixtureXML << "\n\n";

    m_doc->fixtureDefCache()->storeFixtureDef(fxName, QString(fixtureXML).toUtf8());
    return true;
}

QString WebAccess::loggable(const QString &data)
{
    /* The PIN, a spotter's QR token, an account's password and the Wi-Fi's
       are secrets: never in the -d log (safety review N3). A Run page's
       command may carry its stamp in front (QLC+RUN|at|<stamp>|pin|...). */
    if (data.startsWith(QLatin1String("QLC+SPOT|pair|")) || data.startsWith(QLatin1String("QLC+RUN|pin|"))
        || data.startsWith(QLatin1String("QLC+RUN|at|")) || data.startsWith(QLatin1String("QLC+SPOT|pin|"))
        || data.startsWith(QLatin1String("QLC+CREW|pair|")) || data.startsWith(QLatin1String("QLC+CREW|calls|"))
        || data.startsWith(QLatin1String("QLC+CREW|pin|"))
        || data.startsWith(QLatin1String("QLC+AUTH|")) || data.startsWith(QLatin1String("QLC+SYS|")))
    {
        const bool stamped = data.startsWith(QLatin1String("QLC+RUN|at|"));
        const QString what = data.section(QLatin1Char('|'), 0, stamped ? 3 : 1);
        return stamped && !what.endsWith(QLatin1String("|pin")) ? data : what + QStringLiteral("|(hidden)");
    }
    return data;
}

void WebAccess::slotHandleWebSocketRequest(QHttpConnection *conn, QString data)
{
    if (conn == NULL)
        return;

    WebAccessUser *user = static_cast<WebAccessUser*>(conn->userData);

    qDebug() << "[websocketDataHandler]" << loggable(data);

    // From the crew network: the phone pages' own commands only (setPhoneOnlyNetwork()).
    if (phoneOnlyPeer(conn->peerAddress()) && !phonePageCommand(data))
        return;

    QStringList cmdList = data.split("|");
    if (cmdList.isEmpty())
        return;

    if (cmdList[0] == "QLC+CMD")
    {
        if (cmdList.count() < 2)
            return;

        // Design <-> Operate is the console's, not a visitor's
        if (!permits(user, SUPER_ADMIN_LEVEL))
            return;

        if (cmdList[1] == "opMode")
            emit toggleDocMode();

        return;
    }
    if (cmdList[0] == "QLC+RUN")
    {
        handleRunCommand(conn, user, cmdList);
        return;
    }
    if (cmdList[0] == "QLC+FOCUS")
    {
        handleFocusCommand(conn, user, cmdList);
        return;
    }
    if (cmdList[0] == "QLC+SPOT")
    {
        handleSpotterCommand(conn, user, cmdList);
        return;
    }
    if (cmdList[0] == "QLC+CREW")
    {
        handleCrewCommand(conn, user, cmdList);
        return;
    }
    if (handleCommonWebSocketCommand(conn, user, cmdList, "[webaccess]", false))
        return;
    else if (cmdList[0] == "QLC+API")
    {
        // Asking is looking; what changes the show checks again below
        if (!permits(user, LOGGED_IN_LEVEL))
            return;

        if (cmdList.count() < 2)
            return;

        QString apiCmd = cmdList[1];
        // compose the basic API reply messages
        QString wsAPIMessage = QString("QLC+API|%1|").arg(apiCmd);

        if (apiCmd == "isProjectLoaded")
        {
            if (m_pendingProjectLoaded)
            {
                wsAPIMessage.append("true");
                m_pendingProjectLoaded = false;
            }
            else
                wsAPIMessage.append("false");
        }
        else if (apiCmd == "getFunctionsNumber")
        {
            wsAPIMessage.append(QString::number(m_doc->functions().count()));
        }
        else if (apiCmd == "getFunctionsList")
        {
            foreach (Function *f, m_doc->functions())
                wsAPIMessage.append(QString("%1|%2|").arg(f->id()).arg(f->name()));
            // remove trailing separator
            wsAPIMessage.truncate(wsAPIMessage.length() - 1);
        }
        else if (apiCmd == "getFunctionType")
        {
            if (cmdList.count() < 3)
                return;

            quint32 fID = cmdList[2].toUInt();
            Function *f = m_doc->function(fID);
            if (f != NULL)
                wsAPIMessage.append(m_doc->function(fID)->typeString());
            else
                wsAPIMessage.append(Function::typeToString(Function::Undefined));
        }
        else if (apiCmd == "getFunctionStatus")
        {
            if (cmdList.count() < 3)
                return;

            quint32 fID = cmdList[2].toUInt();
            Function *f = m_doc->function(fID);
            if (f != NULL)
            {
                if (f->isRunning())
                    wsAPIMessage.append("Running");
                else
                    wsAPIMessage.append("Stopped");
            }
            else
                wsAPIMessage.append(Function::typeToString(Function::Undefined));
        }
        else if (apiCmd == "setFunctionStatus")
        {
            if (cmdList.count() < 4)
                return;

            if (!permits(user, VC_ONLY_LEVEL))
                return;

            quint32 fID = cmdList[2].toUInt();
            quint32 newStatus = cmdList[3].toUInt();
            Function *f = m_doc->function(fID);

            if (f != NULL)
            {
                if (!f->isRunning() && newStatus)
                    f->start(m_doc->masterTimer(), FunctionParent::master());
                else if (f->isRunning() && !newStatus)
                    f->stop(FunctionParent::master());
            }
            return;
        }
        else if (apiCmd == "getWidgetsNumber")
        {
            VCFrame *mainFrame = m_vc->contents();
            QList<VCWidget *> chList = mainFrame->findChildren<VCWidget*>();
            wsAPIMessage.append(QString::number(chList.count()));
        }
        else if (apiCmd == "getWidgetsList")
        {
            VCFrame *mainFrame = m_vc->contents();
            foreach (VCWidget *widget, mainFrame->findChildren<VCWidget*>())
                wsAPIMessage.append(QString("%1|%2|").arg(widget->id()).arg(widget->caption()));
            // remove trailing separator
            wsAPIMessage.truncate(wsAPIMessage.length() - 1);
        }
        else if (apiCmd == "getWidgetType")
        {
            if (cmdList.count() < 3)
                return;

            quint32 wID = cmdList[2].toUInt();
            VCWidget *widget = m_vc->widget(wID);
            if (widget != NULL)
                wsAPIMessage.append(QString("%1|%2").arg(wID).arg(VCWidget::typeToString(widget->type())));
            else
                wsAPIMessage.append(QString("%1|%2").arg(wID).arg(VCWidget::typeToString(VCWidget::UnknownWidget)));
        }
        else if (apiCmd == "getWidgetFunction")
        {
            if (cmdList.count() < 3)
                return;

            quint32 wID = cmdList[2].toUInt();
            VCWidget *widget = m_vc->widget(wID);

            // Always return 4 fields after the command:
            // <widgetId>|<functionId>|<functionType>|<functionName>
            wsAPIMessage.append(QString("%1|").arg(wID));

            quint32 fID = Function::invalidId();    // 0 is a function's, the first made

            if (widget != NULL)
            {
                switch (widget->type())
                {
                    case VCWidget::ButtonWidget:
                    {
                        VCButton *button = qobject_cast<VCButton*>(widget);
                        if (button != NULL)
                        {
                            quint32 candidate = button->function();
                            if (candidate != Function::invalidId())
                                fID = candidate;
                        }
                    }
                    break;

                    case VCWidget::CueListWidget:
                    {
                        VCCueList *cue = qobject_cast<VCCueList*>(widget);
                        if (cue != NULL)
                        {
                            quint32 candidate = cue->chaserID();
                            if (candidate != Function::invalidId())
                                fID = candidate;
                        }
                    }
                    break;

                    case VCWidget::SliderWidget:
                    {
                        VCSlider *slider = qobject_cast<VCSlider*>(widget);
                        if (slider != NULL)
                        {
                            if (slider->sliderMode() == VCSlider::Playback)
                            {
                                quint32 candidate = slider->playbackFunction();
                                if (candidate != Function::invalidId())
                                    fID = candidate;
                            }
                        }
                    }
                    break;

                    default:
                        break;
                }
            }

            Function *f = m_doc->function(fID);
            if (f != NULL)
                wsAPIMessage.append(QString("%1|%2|%3").arg(f->id()).arg(f->typeString()).arg(f->name()));
            else
                wsAPIMessage.append(QString("0|%1|").arg(Function::typeToString(Function::Undefined)));
        }
        else if (apiCmd == "getWidgetStatus")
        {
            if (cmdList.count() < 3)
                return;

            quint32 wID = cmdList[2].toUInt();
            VCWidget *widget = m_vc->widget(wID);
            if (widget != NULL)
            {
                // add widget ID to the response
                wsAPIMessage.append(QString("%1|").arg(wID));

                switch(widget->type())
                {
                    case VCWidget::ButtonWidget:
                    {
                        VCButton *button = qobject_cast<VCButton*>(widget);
                        if (button->state() == VCButton::Active)
                            wsAPIMessage.append("255");
                        else if (button->state() == VCButton::Monitoring)
                            wsAPIMessage.append("127");
                        else
                            wsAPIMessage.append("0");
                    }
                    break;
                    case VCWidget::SliderWidget:
                    {
                        VCSlider *slider = qobject_cast<VCSlider*>(widget);
                        wsAPIMessage.append(QString::number(slider->sliderValue()));
                    }
                    break;
                    case VCWidget::CueListWidget:
                    {
                        VCCueList *cue = qobject_cast<VCCueList*>(widget);
                        quint32 chaserID = cue->chaserID();
                        Function *f = m_doc->function(chaserID);
                        if (f != NULL && f->isRunning())
                            wsAPIMessage.append(QString("PLAY|%2|").arg(cue->getCurrentIndex()));
                        else
                            wsAPIMessage.append("STOP");
                    }
                    break;
                    case VCWidget::AnimationWidget:
                    {
                        VCMatrix *animation = qobject_cast<VCMatrix*>(widget);
                        wsAPIMessage.append(QString::number(animation->sliderValue()));
                    }
                    break;
                    default:
                    {
                        wsAPIMessage.append("0");
                    }
                    break;
                }
            }
        }
        else if (apiCmd == "getWidgetSubIdList")
        {
            if (cmdList.count() < 3)
                return;

            quint32 wID = cmdList[2].toUInt();
            VCWidget *widget = m_vc->widget(wID);
            if (widget == NULL)
                return;
            switch(widget->type())
            {
                case VCWidget::AnimationWidget:
                {
                    VCMatrix *animation = qobject_cast<VCMatrix*>(widget);

                    QMapIterator <quint32,QString> it(animation->customControlsMap());
                    while (it.hasNext())
                    {
                        it.next();
                        wsAPIMessage.append(QString("%1|%2|").arg(it.key()).arg(it.value()));
                    }
                    // remove trailing separator
                    wsAPIMessage.truncate(wsAPIMessage.length() - 1);
                }
                break;
                case VCWidget::XYPadWidget:
                {
                    VCXYPad *xypad = qobject_cast<VCXYPad*>(widget);

                    QMapIterator <quint32,QString> it(xypad->presetsMap());
                    while (it.hasNext())
                    {
                        it.next();
                        wsAPIMessage.append(QString("%1|%2|").arg(it.key()).arg(it.value()));
                    }
                    // remove trailing separator
                    wsAPIMessage.truncate(wsAPIMessage.length() - 1);
                }
                break;
            }
        }
        else if (apiCmd == "getChannelsValues")
        {
            if (!permits(user, SIMPLE_DESK_AND_VC_LEVEL))
                return;

            if (cmdList.count() < 4)
                return;

            quint32 universe = cmdList[2].toUInt() - 1;
            int startAddr = cmdList[3].toInt() - 1;
            int count = 1;
            if (cmdList.count() == 5)
                count = cmdList[4].toInt();

            wsAPIMessage.append(WebAccessSimpleDesk::getChannelsMessage(m_doc, m_sd, universe, startAddr, count));
        }
        else if (apiCmd == "sdResetChannel")
        {
            if (!permits(user, SIMPLE_DESK_AND_VC_LEVEL))
                return;

            if (cmdList.count() < 3)
                return;

            quint32 chNum = cmdList[2].toUInt() - 1;
            m_sd->resetChannel(chNum);
            wsAPIMessage = "QLC+API|getChannelsValues|";
            // The page the channel is on: the console may be on another
            const int perPage = qMax(1, m_sd->getSlidersNumber());
            wsAPIMessage.append(WebAccessSimpleDesk::getChannelsMessage(
                                m_doc, m_sd, chNum >> 9, int(chNum & 0x01FF) / perPage * perPage, perPage));
        }
        else if (apiCmd == "sdResetUniverse")
        {
            if (!permits(user, SIMPLE_DESK_AND_VC_LEVEL))
                return;

            if (cmdList.count() < 3)
                return;

            quint32 universeIndex = cmdList[2].toUInt() - 1;
            m_sd->resetUniverse(universeIndex);
            wsAPIMessage = "QLC+API|getChannelsValues|";
            wsAPIMessage.append(WebAccessSimpleDesk::getChannelsMessage(
                                m_doc, m_sd, m_sd->getCurrentUniverseIndex(),
                                0, m_sd->getSlidersNumber()));
        }
        //qDebug() << "Simple desk channels:" << wsAPIMessage;

        conn->webSocketWrite(wsAPIMessage);
        return;
    }
    else if (cmdList[0] == "CH")
    {
        if (!permits(user, SIMPLE_DESK_AND_VC_LEVEL))
            return;

        if (cmdList.count() < 3)
            return;

        uint absAddress = cmdList[1].toInt() - 1;
        int value = cmdList[2].toInt();
        m_sd->setAbsoluteChannelValue(absAddress, uchar(value));

        return;
    }
    else if (cmdList[0] == "GM_VALUE")
    {
        // The Grand Master can black out the whole show
        if (!permits(user, SIMPLE_DESK_AND_VC_LEVEL) || cmdList.count() < 2)
            return;
        uchar value = uchar(qBound(0, cmdList[1].toInt(), 255));
        m_doc->inputOutputMap()->setGrandMasterValue(value);
        return;
    }
    else if (cmdList[0] == "POLL")
        return;

    if (!data.contains("|"))
        return;

    if (!permits(user, VC_ONLY_LEVEL))
        return;

    /** Handle direct widget operations;
     *  Commands start with the widget ID,
     *  followed by specific parameters */

    bool isId = false;
    const quint32 widgetID = cmdList[0].toUInt(&isId);
    if (!isId)
        return;         // no number is no widget, not widget 0
    VCWidget *widget = m_vc->widget(widgetID);
    uchar value = 0;
    if (cmdList.count() > 1)
        value = (uchar)cmdList[1].toInt();

    if (widget != NULL)
    {
        switch(widget->type())
        {
            case VCWidget::ButtonWidget:
            {
                VCButton *button = qobject_cast<VCButton*>(widget);
                if (value)
                    button->pressFunction();
                else
                    button->releaseFunction();
            }
            break;
            case VCWidget::SliderWidget:
            {
                VCSlider *slider = qobject_cast<VCSlider*>(widget);
                slider->setSliderValue(value, false, true);
                slider->updateFeedback();
            }
            break;
            case VCWidget::AudioTriggersWidget:
            {
                VCAudioTriggers *triggers = qobject_cast<VCAudioTriggers*>(widget);
                triggers->toggleEnableButton(value ? true : false);
            }
            break;
            case VCWidget::CueListWidget:
            {
                if (cmdList.count() < 2)
                    return;

                VCCueList *cue = qobject_cast<VCCueList*>(widget);
                const int argc = cmdList.count();
                if (cmdList[1] == "PLAY")
                    cue->slotPlayback();
                else if (cmdList[1] == "STOP")
                    cue->slotStop();
                else if (cmdList[1] == "PREV")
                    cue->slotPreviousCue();
                else if (cmdList[1] == "NEXT")
                    cue->slotNextCue();
                else if (cmdList[1] == "STEP" && argc >= 3)
                {
                    // A page opened before the list got shorter names a row that is gone
                    const int step = cmdList[2].toInt();
                    if (cue->chaser() != nullptr && step >= 0 && step < cue->chaser()->stepsCount())
                        cue->slotCurrentStepChanged(step);
                }
                else if (cmdList[1] == "CUE_STEP_NOTE" && argc >= 4)
                    cue->slotStepNoteChanged(cmdList[2].toInt(), cmdList[3]);
                else if (cmdList[1] == "CUE_SHOWPANEL" && argc >= 3)
                    cue->slotSideFaderButtonChecked(cmdList[2] == "1" ? false : true);
                else if (cmdList[1] == "CUE_SIDECHANGE" && argc >= 3)
                    cue->slotSetSideFaderValue((cmdList[2]).toInt());
            }
            break;
            case VCWidget::FrameWidget:
            case VCWidget::SoloFrameWidget:
            {
                VCFrame *frame = qobject_cast<VCFrame*>(widget);
                if (cmdList.count() < 2)
                    return;
                if (cmdList[1] == "NEXT_PG")
                    frame->slotNextPage();
                else if (cmdList[1] == "PREV_PG")
                    frame->slotPreviousPage();
                else if (cmdList[1] == "FRAME_DISABLE" && cmdList.count() >= 3)
                    frame->setDisableState(cmdList[2] == "1" ? false : true);
            }
            break;
            case VCWidget::ClockWidget:
            {
                VCClock *clock = qobject_cast<VCClock*>(widget);
                if (cmdList.count() < 2)
                    return;
                if (cmdList[1] == "S")
                    clock->playPauseTimer();
                else if (cmdList[1] == "R")
                    clock->resetTimer();
            }
            break;
            case VCWidget::AnimationWidget:
            {
                VCMatrix *matrix = qobject_cast<VCMatrix*>(widget);
                // every matrix command has at least a sub-command and a
                // value; the colour and knob ones one more
                if (cmdList.count() < 3)
                    return;
                if ((cmdList[1] == "MATRIX_COLOR_CHANGE" || cmdList[1] == "MATRIX_KNOB") && cmdList.count() < 4)
                    return;
                if (cmdList[1] == "MATRIX_SLIDER_CHANGE")
                    matrix->slotSetSliderValue(cmdList[2].toInt());
                if (cmdList[1] == "MATRIX_COMBO_CHANGE")
                    matrix->slotSetAnimationValue(cmdList[2]);
                if (cmdList[1] == "MATRIX_COLOR_CHANGE" && cmdList[2] == "COLOR_1")
                    matrix->slotColor1Changed(cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_COLOR_CHANGE" && cmdList[2] == "COLOR_2")
                    matrix->slotColor2Changed(cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_COLOR_CHANGE" && cmdList[2] == "COLOR_3")
                    matrix->slotColor3Changed(cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_COLOR_CHANGE" && cmdList[2] == "COLOR_4")
                    matrix->slotColor4Changed(cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_COLOR_CHANGE" && cmdList[2] == "COLOR_5")
                    matrix->slotColor5Changed(cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_KNOB")
                    matrix->slotMatrixControlKnobValueChanged(cmdList[2].toInt(), cmdList[3].toInt());
                if (cmdList[1] == "MATRIX_PUSHBUTTON")
                    matrix->slotMatrixControlPushButtonClicked(cmdList[2].toInt());
            }
            break;
            default:
            break;
        }
    }
}

void WebAccess::slotHandleWebSocketClose(QHttpConnection *conn)
{
    qDebug() << "Websocket Connection closed";
    if (conn->userData)
    {
        WebAccessUser* user = static_cast<WebAccessUser*>(conn->userData);
        delete user;
        conn->userData = 0;
    }
    conn->deleteLater();
    forgetConnection(conn);
}

qint64 WebAccess::crewPinNow()
{
    if (!m_crewPinClock.isValid())
        m_crewPinClock.start();
    return m_crewPinClock.elapsed();
}

void WebAccess::crewPinTripped(qint64 untilMs)
{
    const qint64 now = crewPinNow();
    const int seconds = int((untilMs - now + 999) / 1000);
    qWarning().noquote() << "Web access: wrong PINs from the crew network; new phones there wait" << seconds << "s";
    if (ShowWebAccess *web = m_doc->webAccess())
        web->setCrewPinAlert(tr("Wrong PINs from the crew network: someone there may be guessing the PIN. New "
                                "phones on it wait %n second(s); phones already in carry on.", "", seconds));
    if (m_crewPinAlertEnd == nullptr)
    {
        m_crewPinAlertEnd = new QTimer(this);
        m_crewPinAlertEnd->setSingleShot(true);
        connect(m_crewPinAlertEnd, &QTimer::timeout, this, [this]() {
            if (ShowWebAccess *web = m_doc->webAccess())
                web->setCrewPinAlert(QString());
        });
    }
    m_crewPinAlertEnd->start(int(qMax<qint64>(0, untilMs - now)));
}

QString WebAccess::checkCrewPin(const QHostAddress &peer, const QString &pairing, const QString &pin,
                                bool *crewPin)
{
    bool ok = false;
    const quint32 who = peer.toIPv4Address(&ok);
    const ShowOperate *op = m_doc->operateSettings();
    /* No show PIN: nothing to guess, and nobody made known by "giving" it (as the Run page: ok).
       Nothing is opened by the crew PIN either (WebAccessSpotter::locked()), so it isn't looked at. */
    if (op == nullptr || !op->hasPin())
        return QStringLiteral("ok");
    auto opensForCrew = [this, &pin, crewPin]() {
        if (crewPin == nullptr || m_spotter == nullptr || !m_spotter->crewPinOpens(pin))
            return false;
        *crewPin = true;
        return true;
    };
    bool tripped = false;
    const CrewPinGate::Answer a = m_spotterPinGate.attempt(ok ? who : 0, pairing, crewPinNow(), [op, &pin, &opensForCrew]() {
        return opensForCrew() || op->checkPin(pin);
    }, &tripped);
    if (tripped)
        crewPinTripped(m_spotterPinGate.networkLockedUntil());
    return a == CrewPinGate::Ok ? QStringLiteral("ok") : a == CrewPinGate::Locked ? QStringLiteral("locked")
                                                                                  : QStringLiteral("bad");
}

bool WebAccess::phonePageCommand(const QString &data)
{
    // Never QLC+RUN|pin: the operator's PIN tries (and its lockout) are not the crew network's to spend.
    return data.startsWith(QLatin1String("QLC+SPOT|")) || data.startsWith(QLatin1String("QLC+CREW|"));
}

bool WebAccess::phoneHoldsOrArms() const
{
    return m_spotter != nullptr && m_spotter->holdsOrArms();
}

void WebAccess::forgetConnection(QHttpConnection *conn)
{
    m_webSocketsList.removeOne(conn);
    m_runUnlocked.remove(conn);
    m_runNoteAt.remove(conn);
    // A spotter's page gone: its hold let go at once (board Q403 A).
    m_spotter->removeClient(conn);
    m_crew->removeClient(conn);
    if (m_runClients.remove(conn))
        m_run->setClients(m_runClients.count());
    if (m_focusClients.remove(conn))
        m_focus->setClients(m_focusClients.count());
}

bool WebAccess::runUnlocked(QHttpConnection *conn) const
{
    const auto it = m_runUnlocked.constFind(conn);
    return it != m_runUnlocked.constEnd() && !it.value().isEmpty()
            && it.value() == m_doc->operateSettings()->pinHash();
}

void WebAccess::handleRunCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList)
{
    // With accounts (-wa) the Run page needs one that may press VC buttons;
    // with -w alone, anyone the show's remote GO and PIN let in.
    if (cmdList.count() < 2 || !permits(user, LOGGED_IN_LEVEL))
        return;
    if (m_auth != nullptr && !permits(user, VC_ONLY_LEVEL))
        return;

    const QString what = cmdList.at(1);
    if (!m_runClock.isValid())
        m_runClock.start();
    if (what == QLatin1String("beat"))
    {
        // The page's link check, and the clock its next GO is stamped by.
        conn->webSocketWrite(QStringLiteral("RUN|beat|%1").arg(m_runClock.elapsed()));
        return;
    }
    if (what == QLatin1String("at"))
    {
        /* QLC+RUN|at|<stamp>|<command...>: pressed when the console's clock
           (the last beat the page heard) read <stamp>. A Wi-Fi that stalled
           delivers it seconds later, onto another moment of the show: not
           played, and the page says so. Without a stamp (Companion, a wired
           remote) a command goes as it always did. */
        bool ok = false;
        const qint64 age = m_runClock.elapsed() - cmdList.value(2).toLongLong(&ok);
        // Once only: one inside another is no press of the page's.
        if (cmdList.count() < 4 || cmdList.at(3) == QLatin1String("at"))
            return;
        if (!ok || age < 0 || age > WebAccessRun::kLateMs)
        {
            conn->webSocketWrite(QStringLiteral("RUN|ack|%1|late").arg(cmdList.at(3)));
            return;
        }
        handleRunCommand(conn, user, QStringList(cmdList.first()) + cmdList.mid(3));
        return;
    }
    if (what == QLatin1String("hello"))
    {
        m_runClients.insert(conn);
        m_run->setClients(m_runClients.count());
        conn->webSocketWrite(QStringLiteral("RUN|state|") + QString::fromUtf8(m_run->stateJson()));
        return;
    }
    if (what == QLatin1String("pin"))
    {
        const QString pin = cmdList.count() > 2 ? cmdList.at(2) : QString();
        switch (m_run->checkPin(pin))
        {
            case WebAccessRun::PinOk:
                // Which PIN it was: a new one, or another show, asks again.
                m_runUnlocked.insert(conn, m_doc->operateSettings()->pinHash());
                m_spotter->setUnlocked(conn);
                conn->webSocketWrite(QStringLiteral("RUN|pin|ok"));
                break;
            case WebAccessRun::PinBad:
                conn->webSocketWrite(QStringLiteral("RUN|pin|bad"));
                break;
            case WebAccessRun::PinLocked:
                conn->webSocketWrite(QStringLiteral("RUN|pin|locked"));
                break;
        }
        return;
    }

    WebAccessRun::Result result;
    if (what == QLatin1String("master"))
    {
        // QLC+RUN|master|<group id>|<percent>
        bool okId = false, okLevel = false;
        const quint32 id = cmdList.value(2).toUInt(&okId);
        const int level = cmdList.value(3).toInt(&okLevel);
        if (!okId || !okLevel)
            return;
        result = m_run->setMaster(id, level, runUnlocked(conn));
    }
    else if (what == QLatin1String("grand"))
    {
        // QLC+RUN|grand|<percent>
        bool ok = false;
        const int level = cmdList.value(2).toInt(&ok);
        if (!ok)
            return;
        result = m_run->setGrand(level, runUnlocked(conn));
    }
    else if (what == QLatin1String("nudge"))
    {
        // QLC+RUN|nudge|master|<group id>|<delta>  or  QLC+RUN|nudge|grand|<delta>
        // (a dial turn: a signed percent, added to what the level is now)
        bool ok = false;
        if (cmdList.value(2) == QLatin1String("grand"))
        {
            const int delta = cmdList.value(3).toInt(&ok);
            if (!ok)
                return;
            result = m_run->nudgeGrand(delta, runUnlocked(conn));
        }
        else if (cmdList.value(2) == QLatin1String("master"))
        {
            bool okId = false;
            const quint32 id = cmdList.value(3).toUInt(&okId);
            const int delta = cmdList.value(4).toInt(&ok);
            if (!okId || !ok)
                return;
            result = m_run->nudgeMaster(id, delta, runUnlocked(conn));
        }
        else
        {
            return;
        }
    }
    else if (what == QLatin1String("standby"))
    {
        // QLC+RUN|standby|next  or  |prev
        const QString dir = cmdList.value(2);
        if (dir != QLatin1String("next") && dir != QLatin1String("prev"))
            return;
        result = m_run->standby(dir == QLatin1String("next") ? 1 : -1, runUnlocked(conn));
    }
    else if (what == QLatin1String("hit"))
    {
        // QLC+RUN|hit[|<hit id>]: the H1 of the cue that is on when no id is given
        bool ok = true;
        const quint32 id = cmdList.count() > 2 ? cmdList.at(2).toUInt(&ok) : UINT_MAX;
        if (!ok)
            return;
        result = m_run->hit(id, runUnlocked(conn));
    }
    else if (what == QLatin1String("blackout"))
    {
        result = m_run->blackout(cmdList.value(2, QStringLiteral("toggle")), runUnlocked(conn));
    }
    else if (what == QLatin1String("blind"))
    {
        // QLC+RUN|blind[|on|off|toggle]: Design's Blind (Q229)
        result = m_run->blind(cmdList.value(2, QStringLiteral("toggle")), runUnlocked(conn));
    }
    else if (what == QLatin1String("solo"))
    {
        // QLC+RUN|solo|off|toggle|next|prev|<layer id>: a layer of the previewed cue (Q229)
        result = m_run->solo(cmdList.value(2, QStringLiteral("toggle")), runUnlocked(conn));
    }
    else if (what == QLatin1String("note"))
    {
        // QLC+RUN|note|<cue id>|<text>: a note on the cue the console's pad
        // walks (Q192), the cue the page showed; the text may hold a '|'.
        bool ok = false;
        const quint32 cueId = cmdList.value(2).toUInt(&ok);
        if (!ok)
            return;
        if (!m_noteClock.isValid())
            m_noteClock.start();
        const auto last = m_runNoteAt.constFind(conn);
        if (last != m_runNoteAt.constEnd() && m_noteClock.elapsed() - last.value() < WebAccessRun::kNoteGapMs)
        {
            result = WebAccessRun::TooSoon;
        }
        else
        {
            result = m_run->walkNote(cueId, cmdList.mid(3).join(QLatin1Char('|')), runUnlocked(conn));
            if (result == WebAccessRun::Done)
                m_runNoteAt.insert(conn, m_noteClock.elapsed());
        }
    }
    else
    {
        // QLC+RUN|go[|<cue>[|<list>]] -- a cue, on a list, by number
        result = m_run->command(what, runUnlocked(conn), cmdList.value(2), cmdList.value(3));
    }
    QString answer;
    switch (result)
    {
        case WebAccessRun::Done:        answer = QStringLiteral("ok"); break;
        case WebAccessRun::NothingToDo: answer = QStringLiteral("nothing"); break;
        case WebAccessRun::Refused:     answer = QStringLiteral("refused"); break;
        case WebAccessRun::NeedPin:     answer = QStringLiteral("needpin"); break;
        case WebAccessRun::WrongMode:   answer = QStringLiteral("design"); break;
        case WebAccessRun::NotInDesign: answer = QStringLiteral("operate"); break;
        case WebAccessRun::NoPin:       answer = QStringLiteral("nopin"); break;
        case WebAccessRun::Moved:       answer = QStringLiteral("moved"); break;
        case WebAccessRun::TooSoon:     answer = QStringLiteral("toosoon"); break;
        case WebAccessRun::Unknown:     return;
    }
    conn->webSocketWrite(QStringLiteral("RUN|ack|%1|%2").arg(what, answer));
}

void WebAccess::handleFocusCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList)
{
    // As the Run page: with accounts, one that may press VC buttons.
    if (cmdList.count() < 2 || !permits(user, LOGGED_IN_LEVEL))
        return;
    if (m_auth != nullptr && !permits(user, VC_ONLY_LEVEL))
        return;

    const QString what = cmdList.at(1);
    if (what == QLatin1String("hello"))
    {
        m_focusClients.insert(conn);
        m_focus->setClients(m_focusClients.count());
        conn->webSocketWrite(QStringLiteral("FOCUS|state|") + QString::fromUtf8(m_focus->stateJson()));
        return;
    }
    if (what == QLatin1String("ping"))
    {
        // The page's round trip: its own clock, echoed (a number, nothing else).
        bool ok = false;
        cmdList.value(2).toDouble(&ok);
        if (ok)
            conn->webSocketWrite(QStringLiteral("FOCUS|pong|") + cmdList.value(2));
        return;
    }

    const bool unlocked = runUnlocked(conn);
    WebAccessRun::Result result;
    if (what == QLatin1String("nudge"))
    {
        // QLC+FOCUS|nudge|<pan degrees>|<tilt degrees>: a move, not a position
        bool okPan = false, okTilt = false;
        const double dPan = cmdList.value(2).toDouble(&okPan);
        const double dTilt = cmdList.value(3).toDouble(&okTilt);
        if (!okPan || !okTilt)
            return;
        result = m_focus->nudge(dPan, dTilt, unlocked);
        // A stick sends 40 a second: only a refusal is answered.
        if (result == WebAccessRun::Done)
            return;
    }
    else if (what == QLatin1String("press"))
    {
        result = m_focus->press(cmdList.value(2), unlocked);
    }
    else if (what == QLatin1String("call"))
    {
        bool ok = false;
        const int index = cmdList.value(2).toInt(&ok);
        if (!ok)
            return;
        result = m_focus->selectCall(index, unlocked);
    }
    else if (what == QLatin1String("fixture"))
    {
        bool ok = false;
        const quint32 fid = cmdList.value(2).toUInt(&ok);
        if (!ok)
            return;
        result = m_focus->selectFixture(fid, unlocked);
    }
    else
    {
        return;
    }
    QString answer;
    switch (result)
    {
        case WebAccessRun::Done:        answer = QStringLiteral("ok"); break;
        case WebAccessRun::NothingToDo: answer = QStringLiteral("nothing"); break;
        case WebAccessRun::Refused:     answer = QStringLiteral("refused"); break;
        case WebAccessRun::NeedPin:     answer = QStringLiteral("needpin"); break;
        case WebAccessRun::WrongMode:   answer = QStringLiteral("design"); break;
        case WebAccessRun::NotInDesign: answer = QStringLiteral("operate"); break;
        case WebAccessRun::NoPin:       answer = QStringLiteral("nopin"); break;
        case WebAccessRun::Moved:       answer = QStringLiteral("moved"); break;
        case WebAccessRun::TooSoon:     answer = QStringLiteral("toosoon"); break;
        case WebAccessRun::Unknown:     return;
    }
    conn->webSocketWrite(QStringLiteral("FOCUS|ack|%1|%2").arg(what, answer));
}

void WebAccess::handleSpotterCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList)
{
    // As the Run page: with accounts, one that may press VC buttons.
    if (cmdList.count() < 2 || !permits(user, LOGGED_IN_LEVEL))
        return;
    if (m_auth != nullptr && !permits(user, VC_ONLY_LEVEL))
        return;
    const QString what = cmdList.at(1);
    if (what == QLatin1String("hello"))
    {
        m_spotter->addClient(conn);
        return;
    }
    if (what == QLatin1String("pick"))
    {
        // A spotter's name may hold a '|': the rest of the message is it.
        m_spotter->pick(conn, cmdList.mid(2).join(QLatin1Char('|')).simplified());
        return;
    }
    if (what == QLatin1String("pin"))
    {
        // QLC+SPOT|pin|<PIN>: the show's PIN, as the Run page's QLC+RUN|pin (answered RUN|pin|ok|bad|locked).
        const QString pin = cmdList.count() > 2 ? cmdList.at(2) : QString();
        // (Asking whether a PIN is right takes a while, on purpose: never while tries are locked out.)
        if (!phoneOnlyPeer(conn->peerAddress()))
        {
            /* The crew PIN, on a spotter's sheet: this page alone, never the Run page. A wrong one
               counts as the show's does, and a lockout holds for both. */
            if (!m_run->pinLockedOut() && m_spotter->crewPinOpens(pin))
            {
                m_spotter->setCrewUnlocked(conn);
                conn->webSocketWrite(QStringLiteral("RUN|pin|ok"));
                return;
            }
            handleRunCommand(conn, user, { QStringLiteral("QLC+RUN"), QStringLiteral("pin"), pin });
            return;
        }
        /* From the crew network: its own count of wrong tries, a phone's and the network's, so a crew
           phone can neither lock the console's PIN for the operator nor try more than a few. */
        bool crewPin = false;
        const QString answer = checkCrewPin(conn->peerAddress(), m_spotter->pairingKey(conn), pin, &crewPin);
        if (answer == QLatin1String("ok") && crewPin)
            m_spotter->setCrewUnlocked(conn);
        else if (answer == QLatin1String("ok"))
            m_spotter->setUnlocked(conn);
        conn->webSocketWrite(QStringLiteral("RUN|pin|") + answer);
        return;
    }
    if (what == QLatin1String("pair"))
    {
        // Board Q410 (H2): a spotter's QR -- QLC+SPOT|pair|<show>|<id>|<token>, never a name.
        bool idOk = false;
        const quint32 id = cmdList.value(3).toUInt(&idOk);
        const WebAccessSpotter::Result paired = idOk ? m_spotter->pair(conn, cmdList.value(2).trimmed(), id,
                                                                      cmdList.value(4).trimmed())
                                                     : WebAccessSpotter::BadPair;
        conn->webSocketWrite(QStringLiteral("SPOT|pairack|%1")
                                 .arg(paired == WebAccessSpotter::Done          ? QStringLiteral("ok")
                                      : paired == WebAccessSpotter::NeedsRelease ? QStringLiteral("release")
                                      : paired == WebAccessSpotter::NotYet       ? QStringLiteral("wait")
                                                                                 : QStringLiteral("bad")));
        return;
    }
    if (what == QLatin1String("beat"))
    {
        /* The leases were renewed on the network thread as the beat came in
           (however busy this thread was): here only what the page shows. */
        m_spotter->beat(conn, cmdList.value(2) == QLatin1String("1"), (phoneFast() & FastLeaseDone) != 0);
        // The page's own link check: no word back for a while is NO LINK.
        if (!(phoneFast() & FastAnswered))
            conn->webSocketWrite(QStringLiteral("SPOT|alive"));
        return;
    }
    if (what == QLatin1String("kill") && (phoneFast() & FastKillDone))
    {
        // Taken and answered on the network thread; the keeper finishes it here.
        m_spotter->killedFromPhone(conn);
        return;
    }
    // H1 (board Q411/Q412): the spotter's ARM for their Running hazards, and KILL.
    WebAccessSpotter::Result result;
    if (what == QLatin1String("hold"))
        result = m_spotter->hold(conn, cmdList.value(2) == QLatin1String("1"));
    else if (what == QLatin1String("arm"))
    {
        // QLC+SPOT|arm|1|<seen>: the last state this page drew (arm()).
        bool seenOk = false;
        const qint64 seen = cmdList.value(3).toLongLong(&seenOk);
        result = m_spotter->arm(conn, cmdList.value(2) == QLatin1String("1"), seenOk ? seen : -1);
    }
    else if (what == QLatin1String("kill"))
        result = m_spotter->kill(conn);
    else if (what == QLatin1String("place"))
        result = m_spotter->inPlace(conn, cmdList.value(2).toUInt());
    else
        return;
    QString answer;
    switch (result)
    {
        case WebAccessSpotter::Done:          answer = QStringLiteral("ok"); break;
        case WebAccessSpotter::NoSpotter:     answer = QStringLiteral("nospotter"); break;
        case WebAccessSpotter::HeldElsewhere: answer = QStringLiteral("elsewhere"); break;
        case WebAccessSpotter::NeedsRelease:  answer = QStringLiteral("release"); break;
        case WebAccessSpotter::NeedPin:       answer = QStringLiteral("needpin"); break;
        case WebAccessSpotter::NothingToArm:  answer = QStringLiteral("noarm"); break;
        case WebAccessSpotter::BadPair:       answer = QStringLiteral("badpair"); break;
        case WebAccessSpotter::NotAsked:      answer = QStringLiteral("over"); break;
        case WebAccessSpotter::NotYet:        answer = QStringLiteral("wait"); break;
    }
    // The hold's answer as it always was; ARM's and KILL's their own.
    conn->webSocketWrite(what == QLatin1String("hold") ? QStringLiteral("SPOT|ack|%1").arg(answer)
                                                        : QStringLiteral("SPOT|%1ack|%2").arg(what, answer));
}

void WebAccess::slotSpotterState(const void *client, const QByteArray &json)
{
    // Only to a connection still open (a page closed meanwhile is gone).
    for (QHttpConnection *conn : std::as_const(m_webSocketsList))
        if (conn == client)
        {
            conn->webSocketWrite(QStringLiteral("SPOT|state|") + QString::fromUtf8(json));
            return;
        }
}

void WebAccess::handleCrewCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList)
{
    // As the Run page: with accounts, one that may press VC buttons.
    if (cmdList.count() < 2 || !permits(user, LOGGED_IN_LEVEL))
        return;
    if (m_auth != nullptr && !permits(user, VC_ONLY_LEVEL))
        return;
    const QString what = cmdList.at(1);
    if (what == QLatin1String("hello"))
    {
        m_crew->addClient(conn);
        return;
    }
    if (what == QLatin1String("pair"))
    {
        // A station's QR: QLC+CREW|pair|<show>|<id>|<token>, never a name.
        bool idOk = false;
        const quint32 id = cmdList.value(3).toUInt(&idOk);
        const WebAccessCrew::Result paired = idOk ? m_crew->pair(conn, cmdList.value(2).trimmed(), id,
                                                                cmdList.value(4).trimmed())
                                                  : WebAccessCrew::BadPair;
        conn->webSocketWrite(paired == WebAccessCrew::Done ? QStringLiteral("CREW|pairack|ok")
                                                           : QStringLiteral("CREW|pairack|bad"));
        return;
    }
    if (what == QLatin1String("calls"))
    {
        // The stage manager's view: QLC+CREW|calls|<show>, from its QR (typed: empty).
        m_crew->watchCalls(conn, cmdList.value(2).trimmed().left(64));
        return;
    }
    if (what == QLatin1String("pin"))
    {
        /* The crew PIN: it unlocks this crew page alone -- never the Run
           page (m_runUnlocked) nor a spotter's. */
        /* From the crew network: its own count (CrewPinGate), so it never locks the crew pages on the
           show network out, nor adds its guesses to theirs. */
        if (phoneOnlyPeer(conn->peerAddress()))
        {
            bool ok = false;
            const quint32 who = conn->peerAddress().toIPv4Address(&ok);
            const QString pin = cmdList.value(2);
            const CrewCalls *calls = m_doc->crewCalls();
            if (calls == nullptr || !calls->hasPin())
            {
                // No crew PIN: nothing to try, nothing counted (the page says to set one).
                conn->webSocketWrite(QStringLiteral("CREW|pin|bad"));
                return;
            }
            bool tripped = false;
            const CrewPinGate::Answer a = m_crewPinGate.attempt(ok ? who : 0, m_crew->pairingKey(conn), crewPinNow(),
                                                                [calls, &pin]() { return calls->checkPin(pin); },
                                                                &tripped);
            if (tripped)
                crewPinTripped(m_crewPinGate.networkLockedUntil());
            if (a == CrewPinGate::Ok)
                m_crew->setUnlocked(conn);
            conn->webSocketWrite(a == CrewPinGate::Ok       ? QStringLiteral("CREW|pin|ok")
                                 : a == CrewPinGate::Locked ? QStringLiteral("CREW|pin|locked")
                                                            : QStringLiteral("CREW|pin|bad"));
            return;
        }
        switch (m_crew->unlock(conn, cmdList.value(2)))
        {
            case WebAccessCrew::PinOk:     conn->webSocketWrite(QStringLiteral("CREW|pin|ok")); break;
            case WebAccessCrew::PinBad:    conn->webSocketWrite(QStringLiteral("CREW|pin|bad")); break;
            case WebAccessCrew::PinLocked: conn->webSocketWrite(QStringLiteral("CREW|pin|locked")); break;
        }
        return;
    }
    if (what == QLatin1String("beat"))
    {
        m_crew->beat(conn);
        // Answered on the network thread already (it is the page's link check).
        if (!(phoneFast() & FastAnswered))
            conn->webSocketWrite(QStringLiteral("CREW|alive"));
        return;
    }
    if (what == QLatin1String("ack") || what == QLatin1String("done"))
    {
        // QLC+CREW|ack|<cue id>; QLC+CREW|done|<fixture>|<call>: a move by hand is made
        bool ok = false, callOk = true;
        const quint32 id = cmdList.value(2).toUInt(&ok);
        const bool done = what == QLatin1String("done");
        const quint32 call = done ? cmdList.value(3).toUInt(&callOk) : 0;
        const WebAccessCrew::Result r = !ok || !callOk ? WebAccessCrew::NoCall
                                        : done ? m_crew->moveDone(conn, id, call)
                                               : m_crew->acknowledge(conn, id);
        QString answer;
        switch (r)
        {
            case WebAccessCrew::Done:      answer = QStringLiteral("ok"); break;
            case WebAccessCrew::NeedPin:   answer = QStringLiteral("needpin"); break;
            case WebAccessCrew::NoStation: answer = QStringLiteral("nostation"); break;
            case WebAccessCrew::BadPair:
            case WebAccessCrew::NoCall:    answer = QStringLiteral("nocall"); break;
        }
        conn->webSocketWrite((done ? QStringLiteral("CREW|doneack|") : QStringLiteral("CREW|ackack|")) + answer);
        return;
    }
    if (what == QLatin1String("place"))
    {
        // "Yes, I'm in place", for the ready check it names.
        const WebAccessCrew::Result r = m_crew->inPlace(conn, cmdList.value(2).toUInt());
        conn->webSocketWrite(QStringLiteral("CREW|placeack|")
                             + (r == WebAccessCrew::Done      ? QStringLiteral("ok")
                                : r == WebAccessCrew::NeedPin ? QStringLiteral("needpin")
                                                              : QStringLiteral("over")));
    }
}

void WebAccess::slotCrewState(const void *client, const QByteArray &json)
{
    // Only to a connection still open (a page closed meanwhile is gone).
    for (QHttpConnection *conn : std::as_const(m_webSocketsList))
        if (conn == client)
        {
            conn->webSocketWrite(QStringLiteral("CREW|state|") + QString::fromUtf8(json));
            return;
        }
}

void WebAccess::slotCallsBook(const void *client, const QByteArray &json)
{
    for (QHttpConnection *conn : std::as_const(m_webSocketsList))
        if (conn == client)
        {
            conn->webSocketWrite(QStringLiteral("CREW|book|") + QString::fromUtf8(json));
            return;
        }
}

void WebAccess::slotFocusState(const QByteArray &json)
{
    const QString message = QStringLiteral("FOCUS|state|") + QString::fromUtf8(json);
    for (QHttpConnection *conn : m_focusClients)
        conn->webSocketWrite(message);
}

void WebAccess::slotRunState(const QByteArray &json)
{
    const QString message = QStringLiteral("RUN|state|") + QString::fromUtf8(json);
    for (QHttpConnection *conn : m_runClients)
        conn->webSocketWrite(message);
}

void WebAccess::slotFunctionStarted(quint32 fid)
{
    QString wsMessage = QString("FUNCTION|%1|Running").arg(fid);

    sendWebSocketMessage(wsMessage.toUtf8());
}

void WebAccess::slotFunctionStopped(quint32 fid)
{
    QString wsMessage = QString("FUNCTION|%1|Stopped").arg(fid);

    sendWebSocketMessage(wsMessage.toUtf8());
}

void WebAccess::handleAutostartProject(const QString &path)
{
    emit storeAutostartProject(path);
}

QString WebAccess::getWidgetBackgroundImage(VCWidget *widget)
{
    if (widget == NULL || widget->backgroundImage().isEmpty())
        return QString();

    // percent-encoded: a quote or bracket in the file name can't end the
    // CSS or the style attribute it sits in
    const QString imgPath = QString::fromLatin1(
            QUrl::toPercentEncoding(webImagePath(widget->backgroundImage()), "/"));
    QString str = QString("background-image: url(%1); ").arg(imgPath);
    str += "background-position: center; ";
    str += "background-repeat: no-repeat; ";
    str += "background-size: cover; "; // or contain

    return str;
}

QString WebAccess::getWidgetHTML(VCWidget *widget)
{
    QString str = "<div class=\"vcwidget\" style=\""
            "left: " + QString::number(widget->x()) + "px; "
            "top: " + QString::number(widget->y()) + "px; "
            "width: " + QString::number(widget->width()) + "px; "
            "height: " + QString::number(widget->height()) + "px; "
            "background-color: " + widget->backgroundColor().name() + ";" +
            getWidgetBackgroundImage(widget) + "\">\n";

    str +=  tr("Widget not supported (yet) for web access") + "</div>\n";

    return str;
}

void WebAccess::slotFramePageChanged(int pageNum)
{
    VCWidget *frame = qobject_cast<VCWidget *>(sender());
    if (frame == NULL)
        return;

    QString wsMessage = QString("%1|FRAME|%2").arg(frame->id()).arg(pageNum);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotFrameDisableStateChanged(bool disable)
{
    VCWidget *frame = qobject_cast<VCWidget *>(sender());
    if (frame == NULL)
        return;

    QString wsMessage = QString("%1|FRAME_DISABLE|%2").arg(frame->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getFrameHTML(VCFrame *frame)
{
    QColor border(90, 90, 90);
    QSize origSize = frame->originalSize();
    int w = frame->isCollapsed() ? 200 : origSize.width();
    int h = frame->isCollapsed() ? 36 : origSize.height();
    // page select component width + margin
    int pw = frame->multipageMode() ? frame->isCollapsed() ? 64 : 168 : 0;
    // enable button width + margin
    int ew = frame->isEnableButtonVisible() ? 36 : 0;
    // collapse button width + margin
    int cw = 36;
    // header width
    int hw = w - pw - ew - cw;

    QString str = "<div class=\"vcframe\" id=\"fr" + QString::number(frame->id()) + "\" "
                  "style=\"left: " + QString::number(frame->x()) +
                  "px; top: " + QString::number(frame->y()) + "px; width: " + QString::number(w) +
                  "px; height: " + QString::number(h) + "px; "
                  "background-color: " + frame->backgroundColor().name() + "; " + getWidgetBackgroundImage(frame) +
                  "border: 1px solid " + border.name() + ";\">\n";

    str += getChildrenHTML(frame, frame->totalPagesNumber(), frame->currentPage());

    if (frame->isHeaderVisible())
    {
        // header caption
        QString caption = QString(frame->caption());
        QString currentPageName = "";

        if (frame->multipageMode())
        {
            m_JScode += "framesPageNames[" + QString::number(frame->id()) + "] = new Array();\n";

            const QList<VCFramePageShortcut*> shortcuts = frame->shortcuts();
            int index = 0;
            for (const VCFramePageShortcut* shortcut : shortcuts)
            {
                m_JScode += "framesPageNames[" + QString::number(frame->id()) + "][" + QString::number(index) + "] = " +
                            jsString(shortcut->name()) + ";\n";
                index++;
            }
            currentPageName = QString(shortcuts[frame->currentPage()]->name());

            if (caption != "")
                caption += " - ";

            if (currentPageName == "")
                currentPageName = tr("Page: %1").arg(frame->currentPage() + 1);

            caption += currentPageName;
        }

        str += "<div style=\"position: absolute; display: flex; align-items: center; justify-content: center; flex-direction: row; width: 100%;\">";
        str += "<a class=\"vcframeButton\" href=\"javascript:frameToggleCollapse(" +
               QString::number(frame->id()) + ");\"><img src=\"expand.png\" title=\"" + tr("Expand/Collapse") + "\" width=\"27\"></a>\n";

        str += "<div class=\"vcframeHeader\" id=\"vcframeHeader" + QString::number(frame->id()) + "\" style=\"color:" +
               frame->foregroundColor().name() + "; width: "+ QString::number(hw) +"px \">";
        str += "<div class=\"vcFrameText\" id=\"fr" + QString::number(frame->id()) + "Caption\">" + htmlEscaped(caption) + "</div>\n";
        str += "</div>\n";

        m_JScode += "frameCaption[" + QString::number(frame->id()) + "] = " +
                    jsString(frame->caption()) + ";\n";

        if (frame->isEnableButtonVisible()) {
            str += "<a class=\"vcframeButton\" id=\"frEnBtn" + QString::number(frame->id()) + "\" " +
                   "style=\"background-color: " + QString((frame->isDisabled() ? "#E0DFDF" : "#D7DE75")) + ";\" " +
                   "href=\"javascript:frameDisableStateChange(" + QString::number(frame->id()) + ");\">" +
                   "<img src=\"check.png\" title=\"" + tr("Enable/Disable frame") + "\" width=\"27\"></a>\n";

            m_JScode += "frameDisableState[" + QString::number(frame->id()) + "] = " + QString::number(frame->isDisabled() ? 1 : 0) + ";\n";
            connect(frame, SIGNAL(disableStateChanged(bool)), this, SLOT(slotFrameDisableStateChanged(bool)), Qt::UniqueConnection);
        }

        m_JScode += "framesWidth[" + QString::number(frame->id()) + "] = " + QString::number(origSize.width()) + ";\n";
        m_JScode += "framesHeight[" + QString::number(frame->id()) + "] = " + QString::number(origSize.height()) + ";\n";

        if (frame->multipageMode())
        {
            str += "<div id=\"frMpHdr" + QString::number(frame->id()) + "\" style=\"display:flex; align-items:center; justify-content:center; flex-direction:row; margin-right: 2px;\">\n";

            str += "<a class=\"vcframeButton\" id=\"frMpHdrPrev" + QString::number(frame->id()) + "\" href=\"javascript:framePreviousPage(" +
                   QString::number(frame->id()) + ");\" style=\"display: " + QString(!frame->isCollapsed() ? "block" : "none") + ";\">" +
                   "<img src=\"back.png\" title=\"" + tr("Back") + "\" width=\"27\"></a>";

            str += "<div class=\"vcframePageLabel\" id=\"frPglbl" + QString::number(frame->id()) + "\" style=\"width: " + QString::number(frame->isCollapsed() ? 60 : 100)+"px;\">" +
                   "<div class=\"vcFrameText\" id=\"fr" + QString::number(frame->id()) + "Page\">" + htmlEscaped(currentPageName) + "</div></div>\n";

            str += "<a class=\"vcframeButton\" id=\"frMpHdrNext" + QString::number(frame->id()) + "\" href=\"javascript:frameNextPage(" +
                   QString::number(frame->id()) + ");\" style=\"display: " + QString(!frame->isCollapsed() ? "block" : "none") + ";\">" +
                   "<img src=\"forward.png\" title=\"" + tr("Forward") + "\" width=\"27\"></a>\n";

            str += "</div>\n";

            m_JScode += "framesCurrentPage[" + QString::number(frame->id()) + "] = " + QString::number(frame->currentPage()) + ";\n";
            m_JScode += "framesTotalPages[" + QString::number(frame->id()) + "] = " + QString::number(frame->totalPagesNumber()) + ";\n";

            connect(frame, SIGNAL(pageChanged(int)), this, SLOT(slotFramePageChanged(int)), Qt::UniqueConnection);
        }
        m_JScode += "\n";
        str += "</div>\n";
    }

    str += "</div>\n";

    return str;
}

QString WebAccess::getSoloFrameHTML(VCSoloFrame *frame)
{
    QColor border(255, 0, 0);
    QSize origSize = frame->originalSize();
    int w = frame->isCollapsed() ? 200 : origSize.width();
    int h = frame->isCollapsed() ? 36 : origSize.height();
    // page select component width + margin
    int pw = frame->multipageMode() ? frame->isCollapsed() ? 64 : 168 : 0;
    // enable button width + margin
    int ew = frame->isEnableButtonVisible() ? 36 : 0;
    // collapse button width + margin
    int cw = 36;
    // header width
    int hw = w - pw - ew - cw;

    QString str = "<div class=\"vcframe\" id=\"fr" + QString::number(frame->id()) + "\" "
                  "style=\"left: " + QString::number(frame->x()) +
                  "px; top: " + QString::number(frame->y()) + "px; width: " + QString::number(w) +
                  "px; height: " + QString::number(h) + "px; "
                  "background-color: " + frame->backgroundColor().name() + "; " + getWidgetBackgroundImage(frame) +
                  "border: 1px solid " + border.name() + ";\">\n";

    str += getChildrenHTML(frame, frame->totalPagesNumber(), frame->currentPage());

    if (frame->isHeaderVisible())
    {
        // header caption
        QString caption = QString(frame->caption());
        QString currentPageName = "";

        if (frame->multipageMode())
        {
            m_JScode += "framesPageNames[" + QString::number(frame->id()) + "] = new Array();\n";

            const QList<VCFramePageShortcut*> shortcuts = frame->shortcuts();
            int index = 0;
            for (const VCFramePageShortcut* shortcut : shortcuts)
            {
                m_JScode += "framesPageNames[" + QString::number(frame->id()) + "][" + QString::number(index) + "] = " +
                            jsString(shortcut->name()) + ";\n";
                index++;
            }
            currentPageName = QString(shortcuts[frame->currentPage()]->name());

            if (caption != "")
                caption += " - ";

            if (currentPageName == "")
                currentPageName = tr("Page: %1").arg(frame->currentPage() + 1);

            caption += currentPageName;
        }

        str += "<div style=\"position: absolute; display: flex; align-items: center; justify-content: center; flex-direction: row; width: 100%;\">";
        str += "<a class=\"vcframeButton\" href=\"javascript:frameToggleCollapse(" +
               QString::number(frame->id()) + ");\"><img src=\"expand.png\" title=\"" + tr("Expand/Collapse") + "\" width=\"27\"></a>\n";

        str += "<div class=\"vcsoloframeHeader\" id=\"vcframeHeader" + QString::number(frame->id()) + "\" style=\"color:" +
               frame->foregroundColor().name() + "; width: "+ QString::number(hw) +"px \">";
        str += "<div class=\"vcFrameText\" id=\"fr" + QString::number(frame->id()) + "Caption\">" + htmlEscaped(caption) + "</div>\n";
        str += "</div>\n";

        m_JScode += "frameCaption[" + QString::number(frame->id()) + "] = " +
                    jsString(frame->caption()) + ";\n";

        if (frame->isEnableButtonVisible()) {
            str += "<a class=\"vcframeButton\" id=\"frEnBtn" + QString::number(frame->id()) + "\" " +
                   "style=\" background-color: " + QString((frame->isDisabled() ? "#E0DFDF" : "#D7DE75")) + ";\" " +
                   "href=\"javascript:frameDisableStateChange(" + QString::number(frame->id()) + ");\">" +
                   "<img src=\"check.png\" title=\"" + tr("Enable/Disable Solo frame") + "\" width=\"27\"></a>\n";

            m_JScode += "frameDisableState[" + QString::number(frame->id()) + "] = " + QString::number(frame->isDisabled() ? 1 : 0) + ";\n";
            connect(frame, SIGNAL(disableStateChanged(bool)), this, SLOT(slotFrameDisableStateChanged(bool)), Qt::UniqueConnection);
        }

        m_JScode += "framesWidth[" + QString::number(frame->id()) + "] = " + QString::number(origSize.width()) + ";\n";
        m_JScode += "framesHeight[" + QString::number(frame->id()) + "] = " + QString::number(origSize.height()) + ";\n";

        if (frame->multipageMode())
        {
            str += "<div id=\"frMpHdr" + QString::number(frame->id()) + "\" style=\"display:flex; align-items:center; justify-content:center; flex-direction:row; margin-right: 2px;\">\n";

            str += "<a class=\"vcframeButton\" id=\"frMpHdrPrev" + QString::number(frame->id()) + "\" href=\"javascript:framePreviousPage(" +
                   QString::number(frame->id()) + ");\" style=\"display: " + QString(!frame->isCollapsed() ? "block" : "none") + ";\">" +
                   "<img src=\"back.png\" title=\"" + tr("Back") + "\" width=\"27\"></a>";

            str += "<div class=\"vcframePageLabel\" id=\"frPglbl" + QString::number(frame->id()) + "\" style=\"width: " + QString::number(frame->isCollapsed() ? 60 : 100) + "px;\">" +
                   "<div class=\"vcFrameText\" id=\"fr" + QString::number(frame->id()) + "Page\">" + htmlEscaped(currentPageName) + "</div></div>\n";

            str += "<a class=\"vcframeButton\" id=\"frMpHdrNext" + QString::number(frame->id()) + "\" href=\"javascript:frameNextPage(" +
                   QString::number(frame->id()) + ");\" style=\"display: " + QString(!frame->isCollapsed() ? "block" : "none") + ";\">" +
                   "<img src=\"forward.png\" title=\"" + tr("Forward") + "\" width=\"27\"></a>\n";


            str += "</div>\n";

            m_JScode += "framesCurrentPage[" + QString::number(frame->id()) + "] = " + QString::number(frame->currentPage()) + ";\n";
            m_JScode += "framesTotalPages[" + QString::number(frame->id()) + "] = " + QString::number(frame->totalPagesNumber()) + ";\n";
            connect(frame, SIGNAL(pageChanged(int)), this, SLOT(slotFramePageChanged(int)), Qt::UniqueConnection);
        }
        m_JScode += "\n";
        str += "</div>\n";
    }

    str += "</div>\n";

    return str;
}

void WebAccess::slotButtonStateChanged(int state)
{
    VCButton *btn = qobject_cast<VCButton *>(sender());
    if (btn == NULL)
        return;

    qDebug() << "Button state changed" << state;

    QString wsMessage = QString::number(btn->id());
    if (state == VCButton::Active)
        wsMessage.append("|BUTTON|255");
    else if (state == VCButton::Monitoring)
        wsMessage.append("|BUTTON|127");
    else
        wsMessage.append("|BUTTON|0");

    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotButtonDisableStateChanged(bool disable)
{
    VCButton *btn = qobject_cast<VCButton *>(sender());
    if (btn == NULL)
        return;

    QString wsMessage = QString("%1|BUTTON_DISABLE|%2").arg(btn->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getButtonHTML(VCButton *btn)
{
    QString onCSS = "";
    if (btn->state() == VCButton::Active)
        onCSS = " border: 3px solid #00E600;";
    else if (btn->state() == VCButton::Monitoring)
        onCSS = " border: 3px solid #FFAA00;";

    QString str = "<div class=\"vcbutton-wrapper\" style=\""
            "left: " + QString::number(btn->x()) + "px; "
            "top: " + QString::number(btn->y()) + "px;\">\n";
    str +=  "<a class=\"vcbutton" + QString(btn->isDisabled() ? " vcbutton-disabled" : "") + "\""
            " id=\"" + QString::number(btn->id()) + "\" href=\"javascript:void(0);\" ";
    if (!btn->isDisabled()) {
        str += "onmousedown=\"buttonPress(" + QString::number(btn->id()) + ");\" "
               "onmouseup=\"buttonRelease(" + QString::number(btn->id()) + ");\" ";
    }
    str +=  "style=\""
            "width: " + QString::number(btn->width()) + "px; "
            "height: " + QString::number(btn->height()) + "px; "
            "color: " + btn->foregroundColor().name() + "; " +
            getWidgetBackgroundImage(btn) +
            "background-color: " + btn->backgroundColor().name() + "; " + onCSS + "\">" +
            htmlEscaped(btn->caption()) + "</a>\n</div>\n";

    connect(btn, SIGNAL(stateChanged(int)),
            this, SLOT(slotButtonStateChanged(int)), Qt::UniqueConnection);
    connect(btn, SIGNAL(disableStateChanged(bool)),
            this, SLOT(slotButtonDisableStateChanged(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotSliderValueChanged(QString val)
{
    VCSlider *slider = qobject_cast<VCSlider *>(sender());
    if (slider == NULL)
        return;

    // <ID>|SLIDER|<SLIDER VALUE>|<DISPLAY VALUE>
    QString wsMessage = QString("%1|SLIDER|%2|%3").arg(slider->id()).arg(slider->sliderValue()).arg(val);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotSliderDisableStateChanged(bool disable)
{
    VCSlider *slider = qobject_cast<VCSlider *>(sender());
    if (slider == NULL)
        return;

    QString wsMessage = QString("%1|SLIDER_DISABLE|%2").arg(slider->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getSliderHTML(VCSlider *slider)
{
    QString slID = QString::number(slider->id());

    QString str = "<div class=\"vcslider\" style=\""
            "left: " + QString::number(slider->x()) + "px; "
            "top: " + QString::number(slider->y()) + "px; "
            "width: " + QString::number(slider->width()) + "px; "
            "height: " + QString::number(slider->height()) + "px; "
            "background-color: " + slider->backgroundColor().name() + ";" +
            getWidgetBackgroundImage(slider) + "\">\n";

    str += "<div style=\"height: 100%; display: flex; flex-direction: column; justify-content: space-between;\">";

    str += "<div id=\"slv" + slID + "\" class=\"vcslLabel" + QString(slider->isDisabled() ? " vcslLabel-disabled" : "") + "\">" + htmlEscaped(slider->topLabelText()) + "</div>\n";

    int mt = slider->invertedAppearance() ? -slider->height() + 50 : slider->height() - 50;
    int rotate = slider->invertedAppearance() ? 90 : 270;
    int min = 0;
    int max = 255;
    if (slider->sliderMode() == VCSlider::Level) {
        min = slider->levelLowLimit();
        max = slider->levelHighLimit();
    }

    str +=  "<input type=\"range\" class=\"vVertical" + QString(slider->isDisabled() ? " vVertical-disabled" : "") + "\" "
            "id=\"" + slID + "\" "
            "oninput=\"slVchange(" + slID + ");\" ontouchmove=\"slVchange(" + slID + ");\" "
            "style=\"display: "+(slider->widgetStyle() == VCSlider::SliderWidgetStyle::WSlider ? "block" : "none") +"; "
            "width: " + QString::number(slider->height() - 50) + "px; "
            "margin-top: " + QString::number(mt) + "px; "
            "margin-left: " + QString::number(slider->width() / 2) + "px; "
            "--rotate: "+QString::number(rotate)+"\" "
            "min=\""+QString::number(min)+"\" max=\""+QString::number(max)+"\" "
            "step=\"1\" value=\"" + QString::number(slider->sliderValue()) + "\"";
    if (slider->isDisabled())
        str += " disabled ";
    str += ">\n";

    if (slider->widgetStyle() == VCSlider::SliderWidgetStyle::WKnob) {
        int shortSide = slider->width() > slider->height() ? slider->height() : slider->width();
        shortSide = shortSide - 50;
        float arcWidth = shortSide / 15;
        float pieWidth = shortSide - (arcWidth * 2);
        float knobWrapperWidth = pieWidth - arcWidth;
        float knobWidth = knobWrapperWidth - (arcWidth * 3);
        float spotWidth = knobWrapperWidth * 2 / 15;
        if (spotWidth < 6) spotWidth = 6;

        str += "<div class=\"pieWrapper\" data=\"" + slID + "\">";
        str += "<div class=\"pie\" id=\"pie" + slID + "\" style=\"--degValue:0;--color1:" + QString(slider->isDisabled() ? "#c0c0c0" : "lime") + ";--pieWidth: " + QString::number(pieWidth) + "px;\">";
        str += "<div class=\"knobWrapper\" id=\"knobWrapper" + slID + "\" style=\"--knobWrapperWidth: " + QString::number(knobWrapperWidth) + "px;\">";
        str += "<div class=\"knob\" id=\"knob" + slID + "\" style=\"--knobWidth: " + QString::number(knobWidth) + "px;\">";
        str += "<div class=\"spot\" id=\"spot" + slID + "\" style=\"--spotWidth: " + QString::number(spotWidth) + "px;\"></div>";
        str += "</div>\n</div>\n</div>\n</div>\n";

        m_JScode += "maxVal[" + slID + "] = " + QString::number(max) + "; \n";
        m_JScode += "minVal[" + slID + "] = " + QString::number(min) + "; \n";
        m_JScode += "initVal[" + slID + "] = " + QString::number(slider->sliderValue()) + "; \n";
        m_JScode += "inverted[" + slID + "] = " + QString::number(slider->invertedAppearance()) + "; \n";
        m_JScode += "isDragging[" + slID + "] = false;\n";
        m_JScode += "isDisableKnob[" + slID + "] = "+QString::number(slider->isDisabled() ? 1 : 0)+";\n";
    }

    str += "<div id=\"sln" + slID + "\" class=\"vcslLabel" + QString(slider->isDisabled() ? " vcslLabel-disabled" : "") + "\">" + htmlEscaped(slider->caption()) + "</div>";

    str += "</div>\n";
    str += "</div>\n";

    connect(slider, SIGNAL(valueChanged(QString)),
            this, SLOT(slotSliderValueChanged(QString)), Qt::UniqueConnection);
    connect(slider, SIGNAL(disableStateChanged(bool)),
            this, SLOT(slotSliderDisableStateChanged(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotLabelDisableStateChanged(bool disable)
{
    VCLabel *label = qobject_cast<VCLabel *>(sender());
    if (label == NULL)
        return;

    QString wsMessage = QString("%1|LABEL_DISABLE|%2").arg(label->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getLabelHTML(VCLabel *label)
{
    QString str = "<div class=\"vclabel-wrapper\" style=\""
            "left: " + QString::number(label->x()) + "px; "
            "top: " + QString::number(label->y()) + "px;\">\n";
    str +=  "<div id=\"lbl" + QString::number(label->id()) + "\" "
            "class=\"vclabel" + QString(label->isDisabled() ? " vclabel-disabled" : "") + "\" "
            "style=\"width: " + QString::number(label->width()) + "px; ";
    if (m_doc->mode() != Doc::Design)
        str += "border: none!important; ";
    str +=  "height: " + QString::number(label->height()) + "px; "
            "color: " + label->foregroundColor().name() + "; "
            "background-color: " + label->backgroundColor().name() + "; " +
            getWidgetBackgroundImage(label) + "\">" +
            htmlEscaped(label->caption()) + "</div>\n</div>\n";

    connect(label, SIGNAL(disableStateChanged(bool)),
            this, SLOT(slotLabelDisableStateChanged(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotAudioTriggersToggled(bool toggle)
{
    VCAudioTriggers *triggers = qobject_cast<VCAudioTriggers *>(sender());
    if (triggers == NULL)
        return;

    qDebug() << "AudioTriggers state changed " << toggle;

    QString wsMessage = QString("%1|AUDIOTRIGGERS|%2").arg(triggers->id()).arg(toggle ? 255 : 0);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getAudioTriggersHTML(VCAudioTriggers *triggers)
{
    QString str = "<div class=\"vcaudiotriggers\" style=\"left: " + QString::number(triggers->x()) +
          "px; top: " + QString::number(triggers->y()) + "px; width: " +
           QString::number(triggers->width()) +
          "px; height: " + QString::number(triggers->height()) + "px; "
          "background-color: " + triggers->backgroundColor().name() + ";\">\n";

    str += "<div class=\"vcaudioHeader\" style=\"color:" +
            triggers->foregroundColor().name() + "\">" + htmlEscaped(triggers->caption()) + "</div>\n";

    str += "<div class=\"vcatbutton-wrapper\">\n";
    str += "<a  class=\"vcatbutton\" id=\"" + QString::number(triggers->id()) + "\" "
            "href=\"javascript:atButtonClick(" + QString::number(triggers->id()) + ");\" "
            "style=\""
            "width: " + QString::number(triggers->width() - 2) + "px; "
            "height: " + QString::number(triggers->height() - 42) + "px;\">"
            + tr("Enable") + "</a>\n";

    str += "</div></div>\n";

    connect(triggers, SIGNAL(captureEnabled(bool)),
            this, SLOT(slotAudioTriggersToggled(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotCueIndexChanged(int idx)
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE|%2").arg(cue->id()).arg(idx);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCueStepNoteChanged(int idx, QString note)
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE_STEP_NOTE|%2|%3").arg(cue->id()).arg(idx).arg(note);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCueProgressStateChanged()
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE_PROGRESS|%2|%3").arg(cue->id()).arg(cue->progressPercent()).arg(cue->progressText());
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCueShowSideFaderPanel()
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE_SHOWPANEL|%2").arg(cue->id()).arg(cue->sideFaderButtonIsChecked());
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCueSideFaderValueChanged()
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE_SIDECHANGE|%2|%3|%4|%5|%6|%7|%8")
                            .arg(cue->id())
                            .arg(cue->topPercentageValue())
                            .arg(cue->bottomPercentageValue())
                            .arg(cue->topStepValue())
                            .arg(cue->bottomStepValue())
                            .arg(cue->primaryTop())
                            .arg(cue->sideFaderValue())
                            .arg(cue->sideFaderMode() == VCCueList::FaderMode::Steps);

    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCuePlaybackStateChanged()
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;
    Chaser *chaser = cue->chaser();
    QString playbackButtonImage = "player_play.png";
    bool playbackButtonPaused = false;
    QString stopButtonImage = "player_stop.png";
    bool stopButtonPaused = false;

    if (chaser != NULL && chaser->isRunning()) {
        if (cue->playbackLayout() == VCCueList::PlayPauseStop) {
            if (chaser->isPaused()) {
                playbackButtonImage = "player_play.png";
                playbackButtonPaused = true;
            } else {
                playbackButtonImage  = "player_pause.png";
            }
        } else if (cue->playbackLayout() == VCCueList::PlayStopPause) {
            playbackButtonImage = "player_stop.png";
            stopButtonImage = "player_pause.png";
            if (chaser->isPaused()) {
                stopButtonPaused = true;
            }
        }
    } else {
        if (cue->playbackLayout() == VCCueList::PlayStopPause) {
            stopButtonImage = "player_pause.png";
        }
    }

    QString wsMessage = QString("%1|CUE_CHANGE|%2|%3|%4|%5")
                            .arg(cue->id())
                            .arg(playbackButtonImage)
                            .arg(QString::number(playbackButtonPaused))
                            .arg(stopButtonImage)
                            .arg(QString::number(stopButtonPaused));

    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotCueDisableStateChanged(bool disable)
{
    VCCueList *cue = qobject_cast<VCCueList *>(sender());
    if (cue == NULL)
        return;

    QString wsMessage = QString("%1|CUE_DISABLE|%2").arg(cue->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getCueListHTML(VCCueList *cue)
{
    QString str = "<div id=\"" + QString::number(cue->id()) + "\" "
            "class=\"vccuelist\" style=\"left: " + QString::number(cue->x()) +
            "px; top: " + QString::number(cue->y()) + "px; width: " +
             QString::number(cue->width()) +
            "px; height: " + QString::number(cue->height()) + "px; "
            "background-color: " + cue->backgroundColor().name() + ";\">\n";

    QString topStepBgColor = "inherit";
    QString bottomStepBgColor = "inherit";
    QString playbackButtonImage = "player_play.png";
    bool playbackButtonPaused = false;
    QString stopButtonImage = "player_stop.png";
    bool stopButtonPaused = false;

    Chaser *chaser = cue->chaser();
    Doc *doc = m_vc->getDoc();

    if (cue->primaryTop())
    {
        topStepBgColor = cue->topStepValue() != "" ? "#4E8DDE" : "inherit";
        bottomStepBgColor = cue->sideFaderMode() == VCCueList::FaderMode::Steps && cue->bottomStepValue() != "" ? "#4E8DDE" : cue->bottomStepValue() != "" ? "orange" : "inherit";
    }
    else
    {
        topStepBgColor = cue->topStepValue() != "" ? "orange" : "inherit";
        bottomStepBgColor = cue->sideFaderMode() == VCCueList::FaderMode::Steps || cue->bottomStepValue() != "" ? "#4E8DDE" : "inherit";
    }

    // fader mode
    if (cue->sideFaderMode() != VCCueList::FaderMode::None)
    {
        str += "<div style=\"display: flex; flex-direction: row; align-items: center; justify-content: space-between;\">";
        str += "<div id=\"fadePanel"+QString::number(cue->id())+"\" "
               "style=\"display: " + (cue->isSideFaderVisible() ? "block" : "none") + "; width: 45px; height: " +
               QString::number(cue->height() - 2) + "px;\">";
        if (cue->sideFaderMode() == VCCueList::FaderMode::Crossfade)
        {
            str += "<div style=\"position: relative;\">";
            str += "<div id=\"cueCTP"+QString::number(cue->id())+"\" class=\"vcslLabel" + QString(cue->isDisabled() ? " vcslLabel-disabled" : "") + "\" style=\"top:0px;\">" +
                   cue->topPercentageValue() + "</div>\n";
            str += "<div id=\"cueCTS"+QString::number(cue->id())+"\" class=\"vcslLabel\" "
                   "style=\"top:25px; border: solid 1px #aaa; background-color: "+ topStepBgColor +";\">" +
                   cue->topStepValue() + "</div>\n";

            str += "<input type=\"range\" class=\"vVertical" + QString(cue->isDisabled() ? " vVertical-disabled" : "") + "\" id=\"cueC"+QString::number(cue->id())+"\" "
                   "oninput=\"cueCVchange("+QString::number(cue->id())+");\" ontouchmove=\"cueCVchange("+QString::number(cue->id())+");\" "
                   "style=\"width: " + QString::number(cue->height() - 100) + "px; margin-top: " +
                   QString::number(cue->height() - 100) + "px; margin-left: 22px;\" ";
            str += "min=\"0\" max=\"100\" step=\"1\" value=\"" + QString::number(cue->sideFaderValue()) + "\" " + QString(cue->isDisabled() ? "disabled" : "") + " >\n";

            str += "<div id=\"cueCBS"+QString::number(cue->id())+"\" class=\"vcslLabel\" "
                   "style=\"bottom:25px; border: solid 1px #aaa;  background-color: "+ bottomStepBgColor +"\">" +
                   cue->bottomStepValue() + "</div>\n";
            str += "<div id=\"cueCBP"+QString::number(cue->id())+"\" class=\"vcslLabel" + QString(cue->isDisabled() ? " vcslLabel-disabled" : "") + "\" style=\"bottom:0px;\">" +
                   cue->bottomPercentageValue() + "</div>\n";
            str += "</div>";
        }
        if (cue->sideFaderMode() == VCCueList::FaderMode::Steps)
        {
            str += "<div style=\"position: relative;\">";
            str += "<div id=\"cueCTP"+QString::number(cue->id())+"\" class=\"vcslLabel" + QString(cue->isDisabled() ? " vcslLabel-disabled" : "") + "\" style=\"top:0px;\">" +
                   cue->topPercentageValue() + "</div>\n";

            str += "<input type=\"range\" class=\"vVertical" + QString(cue->isDisabled() ? " vVertical-disabled" : "") + "\" id=\"cueC" + QString::number(cue->id()) + "\" "
                   "oninput=\"cueCVchange(" + QString::number(cue->id()) + ");\" ontouchmove=\"cueCVchange(" + QString::number(cue->id())+");\" "
                   "style=\"width: " + QString::number(cue->height() - 50) + "px; margin-top: " +
                   QString::number(cue->height() - 50) + "px; margin-left: 22px;\" ";
            str += "min=\"0\" max=\"255\" step=\"1\" value=\"" + QString::number(cue->sideFaderValue()) + "\" " + QString(cue->isDisabled() ? "disabled" : "") + " >\n";

            str += "<div id=\"cueCBS"+QString::number(cue->id())+"\" class=\"vcslLabel\" style=\"bottom:25px; border: solid 1px #aaa;\">" +
                   cue->bottomStepValue() + "</div>\n";
            str += "</div>";
        }
        str += "</div>";
        m_JScode += "showPanel[" + QString::number(cue->id()) + "] = " + QString::number(cue->sideFaderButtonIsChecked()) + ";\n";
    }

    str += "<div style=\"width: 100%;\"><div style=\"width: 100%; height: " + QString::number(cue->height() - 54) + "px; overflow: scroll;\" >\n";

    str += "<table class=\"hovertable" + QString(cue->isDisabled() ? " cell-disabled" : "") + "\" id=\"cueTable" + QString::number(cue->id()) + "\" style=\"width: 100%;\">\n";
    str += "<tr><th>#</th><th>" + tr("Name") + "</th>";
    str += "<th>" + tr("Fade In") + "</th>";
    str += "<th>" + tr("Fade Out") + "</th>";
    str += "<th>" + tr("Duration") + "</th>";
    str += "<th>" + tr("Notes") + "</th></tr>\n";

    if (chaser != NULL)
    {
        for (int i = 0; i < chaser->stepsCount(); i++)
        {
            QString stepID = QString::number(cue->id()) + "_" + QString::number(i);
            str += "<tr id=\"" + stepID + "\" "
                   "onclick=\"enableCue(" + QString::number(cue->id()) + ", " + QString::number(i) + ");\">\n";

            ChaserStep *step = chaser->stepAt(i);
            str += "<td>" + QString::number(i + 1) + "</td>";
            Function* function = doc->function(step->fid);
            if (function != NULL)
            {
                str += "<td>" + htmlEscaped(function->name()) + "</td>";

                switch (chaser->fadeInMode())
                {
                    case Chaser::Common:
                    {
                        if (chaser->fadeInSpeed() == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(chaser->fadeInSpeed()) + "</td>";
                    }
                    break;
                    case Chaser::PerStep:
                    {
                        if (step->fadeIn == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(step->fadeIn) + "</td>";
                    }
                    break;
                    default:
                    case Chaser::Default:
                        str += "<td></td>";
                }

                //if (step.hold != 0)
                //    str +=  "<td>" + Function::speedToString(step.hold) + "</td>";
                //else str += "<td></td>";

                switch (chaser->fadeOutMode())
                {
                    case Chaser::Common:
                    {
                        if (chaser->fadeOutSpeed() == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(chaser->fadeOutSpeed()) + "</td>";
                    }
                    break;
                    case Chaser::PerStep:
                    {
                        if (step->fadeOut == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(step->fadeOut) + "</td>";
                    }
                    break;
                    default:
                    case Chaser::Default:
                        str += "<td></td>";
                }

                switch (chaser->durationMode())
                {
                    case Chaser::Common:
                    {
                        if (chaser->duration() == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(chaser->duration()) + "</td>";
                    }
                    break;
                    case Chaser::PerStep:
                    {
                        if (step->duration == Function::infiniteSpeed())
                            str += "<td>&#8734;</td>";
                        else
                            str += "<td>" + Function::speedToString(step->duration) + "</td>";
                    }
                    break;
                    default:
                    case Chaser::Default:
                        str += "<td></td>";
                }

                str += "<td ondblclick=\"changeCueNoteToEditMode(" + QString::number(cue->id()) + ", " + QString::number(i) + ");\">" +
                         "<span id=\"cueNoteSpan" + stepID + "\" style=\"display: block;\">" + htmlEscaped(step->note) + "</span>" +
                         "<input type=\"text\" id=\"cueNoteInput" + stepID + "\" value=\"" + htmlEscaped(step->note) + "\" style=\"display: none; width: 60px;\" " +
                         "onfocusout=\"changeCueNoteToTextMode(" + QString::number(cue->id()) + ", " + QString::number(i) + ");\" />"
                       "</td>\n";
            }
            str += "</tr>\n";
        }
    }
    str += "</table>\n";
    str += "</div>\n";

    // progress bar
    str += "<div class=\"vccuelistProgress\">";
    str += "<div class=\"vccuelistProgressBar\" id=\"vccuelistPB" + QString::number(cue->id()) + "\" style=\"width: " +
           QString::number(cue->progressPercent()) + "%;\"></div>";
    str += "<div class=\"vccuelistProgressVal\" id=\"vccuelistPV" + QString::number(cue->id())+"\">" +
           QString(cue->progressText()) + "</div>";
    str += "</div>";

    // play, stop, next, and preview buttons
    if (cue->sideFaderMode() != VCCueList::FaderMode::None)
    {
        str += "<div style=\"width: 100%; display: flex; flex-direction: row; align-items: center; justify-content: space-between;\">";
        str += "<a class=\"vccuelistFadeButton"+QString(cue->isDisabled() ? " vccuelistFadeButton-disabled" : "") + "\" id=\"fade" + QString::number(cue->id()) + "\" ";
        str += "href=\"javascript:wsShowCrossfadePanel(" + QString::number(cue->id()) + ");\">\n";
        str += "<img src=\"slider.png\" title=\"" + tr("Slider") + "\" width=\"27\"></a>\n";
    }
    str += "<div style=\"width: 100%; display: flex; flex-direction: row; align-items: center; justify-content: space-between;\">";

    if (chaser != NULL && chaser->isRunning())
    {
        if (cue->playbackLayout() == VCCueList::PlayPauseStop)
        {
            if (chaser->isPaused())
            {
                playbackButtonImage = "player_play.png";
                playbackButtonPaused = true;
            }
            else
            {
                playbackButtonImage  = "player_pause.png";
            }
        }
        else if (cue->playbackLayout() == VCCueList::PlayStopPause)
        {
            playbackButtonImage = "player_stop.png";
            stopButtonImage = "player_pause.png";
            if (chaser->isPaused())
                stopButtonPaused = true;
        }
    }
    else
    {
        if (cue->playbackLayout() == VCCueList::PlayStopPause)
            stopButtonImage = "player_pause.png";
    }

    str += "<a class=\"vccuelistButton" + QString(cue->isDisabled() ? " vccuelistButton-disabled" : "") + QString(playbackButtonPaused ? " vccuelistButtonPaused" : "")+"\" id=\"play" + QString::number(cue->id()) + "\" ";
    str += "href=\"javascript:sendCueCmd(" + QString::number(cue->id()) + ", 'PLAY');\">\n";
    str += "<img src=\""+playbackButtonImage+"\" title=\"" + tr("Play Cue list") + "\" width=\"27\"></a>\n";

    str += "<a class=\"vccuelistButton" + QString(cue->isDisabled() ? " vccuelistButton-disabled" : "") + QString(stopButtonPaused ? " vccuelistButtonPaused" : "")+"\" id=\"stop" + QString::number(cue->id()) + "\" ";
    str += "href=\"javascript:sendCueCmd(" + QString::number(cue->id()) + ", 'STOP');\">\n";
    str += "<img src=\""+stopButtonImage+"\" title=\"" + tr("Stop Cue list") + "\" width=\"27\"></a>\n";

    str += "<a class=\"vccuelistButton" + QString(cue->isDisabled() ? " vccuelistButton-disabled" : "") + "\" id=\"prev" + QString::number(cue->id()) + "\" href=\"javascript:sendCueCmd(";
    str += QString::number(cue->id()) + ", 'PREV');\">\n";
    str += "<img src=\"back.png\" title=\"" + tr("Go to the previous step in the list") + "\" width=\"27\"></a>\n";

    str += "<a class=\"vccuelistButton" + QString(cue->isDisabled() ? " vccuelistButton-disabled" : "") + "\" id=\"next" + QString::number(cue->id()) + "\" href=\"javascript:sendCueCmd(";
    str += QString::number(cue->id()) + ", 'NEXT');\" style=\"margin-right: 0px!important;\">\n";
    str += "<img src=\"forward.png\" title=\"" + tr("Go to the next step in the list") + "\" width=\"27\"></a>\n";

    if (cue->sideFaderMode() != VCCueList::FaderMode::None) {
        str += "</div>\n";
    }
    str +="</div></div>";
    if (cue->sideFaderMode() != VCCueList::FaderMode::None) {
        str += "</div>\n";
    }

    str += "</div>\n";

    m_JScode += "isDisableCue[" + QString::number(cue->id()) + "] = " + QString::number(cue->isDisabled()) + ";\n";

    connect(cue, SIGNAL(stepChanged(int)),
            this, SLOT(slotCueIndexChanged(int)), Qt::UniqueConnection);
    connect(cue, SIGNAL(stepNoteChanged(int, QString)),
            this, SLOT(slotCueStepNoteChanged(int, QString)), Qt::UniqueConnection);
    connect(cue, SIGNAL(progressStateChanged()),
            this, SLOT(slotCueProgressStateChanged()), Qt::UniqueConnection);
    connect(cue, SIGNAL(sideFaderButtonToggled()),
            this, SLOT(slotCueShowSideFaderPanel()), Qt::UniqueConnection);
    connect(cue, SIGNAL(sideFaderValueChanged()),
            this, SLOT(slotCueSideFaderValueChanged()), Qt::UniqueConnection);
    connect(cue, SIGNAL(playbackButtonClicked()),
            this, SLOT(slotCuePlaybackStateChanged()), Qt::UniqueConnection);
    connect(cue, SIGNAL(stopButtonClicked()),
            this, SLOT(slotCuePlaybackStateChanged()), Qt::UniqueConnection);
    connect(cue, SIGNAL(playbackStatusChanged()),
            this, SLOT(slotCuePlaybackStateChanged()), Qt::UniqueConnection);
    connect(cue, SIGNAL(disableStateChanged(bool)),
            this, SLOT(slotCueDisableStateChanged(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotClockTimeChanged(quint32 time)
{
    VCClock *clock = qobject_cast<VCClock *>(sender());
    if (clock == NULL)
        return;

    QString wsMessage = QString("%1|CLOCK|%2").arg(clock->id()).arg(time);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotClockDisableStateChanged(bool disable)
{
    VCClock *clock = qobject_cast<VCClock *>(sender());
    if (clock == NULL)
        return;

    QString wsMessage = QString("%1|CLOCK_DISABLE|%2").arg(clock->id()).arg(disable);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getClockHTML(VCClock *clock)
{
    QString str = "<div class=\"vclabel-wrapper\" style=\""
            "left: " + QString::number(clock->x()) + "px; "
            "top: " + QString::number(clock->y()) + "px;\">\n";
    str +=  "<a id=\"" + QString::number(clock->id()) + "\" class=\"vclabel" + QString(clock->isDisabled() ? " vclabel-disabled" : "") + "";

    if (clock->clockType() == VCClock::Stopwatch ||
        clock->clockType() == VCClock::Countdown)
    {
        str += " vcclockcount\" href=\"javascript:controlWatch(";
        str += QString::number(clock->id()) + ", 'S')\" ";
        str += "oncontextmenu=\"javascript:controlWatch(";
        str += QString::number(clock->id()) + ", 'R'); return false;\"";
        connect(clock, SIGNAL(timeChanged(quint32)),
                this, SLOT(slotClockTimeChanged(quint32)), Qt::UniqueConnection);
    }
    else
    {
        str += " vcclock\"";
    }

    str +=  " style=\"width: " + QString::number(clock->width()) + "px; ";

    if (m_doc->mode() != Doc::Design)
        str += "border: none!important; ";

    str +=  "height: " + QString::number(clock->height()) + "px; "
            "color: " + clock->foregroundColor().name() + "; "
            "background-color: " + clock->backgroundColor().name() + ";" +
            getWidgetBackgroundImage(clock) + "\">";


    if (clock->clockType() == VCClock::Stopwatch)
    {
        str += "00:00:00";
    }
    else if (clock->clockType() == VCClock::Countdown)
    {
        QString curTime = QString("%1:%2:%3").arg(clock->getHours(), 2, 10, QChar('0'))
                                             .arg(clock->getMinutes(), 2, 10, QChar('0'))
                                             .arg(clock->getSeconds(), 2, 10, QChar('0'));
        str += curTime;
    }


    str += "</a></div>\n";

    connect(clock, SIGNAL(disableStateChanged(bool)),
            this, SLOT(slotClockDisableStateChanged(bool)), Qt::UniqueConnection);

    return str;
}

void WebAccess::slotMatrixSliderValueChanged(int value)
{
    VCMatrix *matrix = qobject_cast<VCMatrix *>(sender());
    if (matrix == NULL)
        return;

    QString wsMessage = QString("%1|MATRIX_SLIDER|%2").arg(matrix->id()).arg(value);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotMatrixColorChanged(int index)
{
    VCMatrix *matrix = qobject_cast<VCMatrix *>(sender());
    if ((matrix == NULL) || (index < 1) || (index > 5))
        return;

    QString wsMessage = QString("%1|MATRIX_COLOR_%2|%3").arg(matrix->id()).arg(index).arg(matrix->mtxColor(index-1).name());
    sendWebSocketMessage(wsMessage.toUtf8());
}

void WebAccess::slotMatrixAnimationValueChanged(QString name)
{
    VCMatrix *matrix = qobject_cast<VCMatrix *>(sender());
    if (matrix == NULL)
        return;

    QString wsMessage = QString("%1|MATRIX_COMBO|%2").arg(matrix->id()).arg(name);
    sendWebSocketMessage(wsMessage);
}

void WebAccess::slotMatrixControlKnobValueChanged(int controlID, int value)
{
    VCMatrix *matrix = qobject_cast<VCMatrix *>(sender());
    if (matrix == NULL)
        return;

    QString wsMessage = QString("%1|MATRIX_KNOB|%2|%3").arg(matrix->id()).arg(controlID).arg(value);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getMatrixHTML(VCMatrix *matrix)
{
    QString str = "<div id=\"" + QString::number(matrix->id()) + "\" "
                  "class=\"vcmatrix\" style=\"left: " + QString::number(matrix->x()) +
                  "px; top: " + QString::number(matrix->y()) + "px; width: " +
                  QString::number(matrix->width()) +
                  "px; height: " + QString::number(matrix->height()) + "px; "
                  "background-color: " + matrix->backgroundColor().name() + ";\">\n";

    str += "<div style=\"display: flex; flex-direction: row; align-items: center; width: 100%; height: 100%;\">";
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowSlider) {
        str +=  "<div style=\"height: 100%; width: 50px;\">";
        str +=  "<input type=\"range\" class=\"vVertical\" "
                "id=\"msl" + QString::number(matrix->id()) + "\" "
                "oninput=\"matrixSliderValueChange(" + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixSliderValueChange(" + QString::number(matrix->id()) + ");\" "
                "style=\"width: " + QString::number(matrix->height() - 20) + "px; "
                "margin-top: " + QString::number(matrix->height() - 10) + "px; margin-left: 25px;\" "
                "min=\"0\" max=\"255\" step=\"1\" value=\"" + QString::number(matrix->sliderValue()) + "\">\n";
        str +=  "</div>";
    }
    str +=  "<div style=\"display: flex; flex-direction: column; align-items: center; justify-content: space-around; height: 100%; width: 100%; margin: 8px;\">";
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowLabel) {
        str += "<div style=\"text-align: center; width: 100%; margin-top: 4px; margin-bottom: 4px; \">" + htmlEscaped(matrix->caption()) + "</div>";
    }
    str += "<div style=\"display: flex; flex-direction: row; align-items: center; justify-content: space-around; width: 100%; margin-top: 4px; margin-bottom: 4px;\">";
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowColor1Button) {
        str += "<input type=\"color\" id=\"mc1i"+QString::number(matrix->id())+"\" class=\"vMatrix\" value=\""+(matrix->mtxColor(0).name())+"\" "
               "oninput=\"matrixColorChanged(1, " + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixColorChanged(1, " + QString::number(matrix->id()) + ");\">";
    }
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowColor2Button) {
        str += "<input type=\"color\" id=\"mc2i"+QString::number(matrix->id())+"\" class=\"vMatrix\" value=\""+(matrix->mtxColor(1).name())+"\" "
               "oninput=\"matrixColorChanged(2, " + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixColorChanged(2, " + QString::number(matrix->id()) + ");\">";
    }
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowColor3Button) {
        str += "<input type=\"color\" id=\"mc3i"+QString::number(matrix->id())+"\" class=\"vMatrix\" value=\""+(matrix->mtxColor(2).name())+"\" "
               "oninput=\"matrixColorChanged(3, " + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixColorChanged(3, " + QString::number(matrix->id()) + ");\">";
    }
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowColor4Button) {
        str += "<input type=\"color\" id=\"mc4i"+QString::number(matrix->id())+"\" class=\"vMatrix\" value=\""+(matrix->mtxColor(3).name())+"\" "
               "oninput=\"matrixColorChanged(4, " + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixColorChanged(4, " + QString::number(matrix->id()) + ");\">";
    }
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowColor5Button) {
        str += "<input type=\"color\" id=\"mc5i"+QString::number(matrix->id())+"\" class=\"vMatrix\" value=\""+(matrix->mtxColor(4).name())+"\" "
               "oninput=\"matrixColorChanged(5, " + QString::number(matrix->id()) + ");\" ontouchmove=\"matrixColorChanged(5, " + QString::number(matrix->id()) + ");\">";
    }
    str += "</div>";
    if (matrix->visibilityMask() & VCMatrix::Visibility::ShowPresetCombo) {
        QStringList list = RGBAlgorithm::algorithms(m_doc);

        str += "<div style=\"width: 100%; margin-top: 4px; margin-bottom: 4px;\"><select class=\"matrixSelect\" id=\"mcb" + QString::number(matrix->id()) + "\" onchange=\"matrixComboChanged("+QString::number(matrix->id())+");\">";
        for (int i = 0; i < list.length(); i++) {
            str += "<option value=\"" + htmlEscaped(list[i]) + "\" " + (list[i] == matrix->animationValue() ? "selected" : "") + " >" + htmlEscaped(list[i]) + "</option>";
        }
        str += "</select></div>";
    }
    QList<VCMatrixControl *> customControls = matrix->customControls();
    if (customControls.length() > 0) {
        m_JScode += "matrixID = "+QString::number(matrix->id())+"; \n";
        str += "<div style=\"display: flex; flex-direction: row; flex-wrap: wrap; align-content: flex-start; width: 100%; height: 100%; margin-top: 4px; margin-bottom: 4px;\">";
        for (int i = 0; i < customControls.length(); i++) {
            VCMatrixControl *control = customControls[i];
            if (control->m_type == VCMatrixControl::Color1) {
                str += "<div class=\"pushButton\" style=\"width: 32px; height: 32px; "
                       "background-color: "+(control->m_color.name())+"; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">1</div>";
            } else if (control->m_type == VCMatrixControl::Color2) {
                str += "<div class=\"pushButton\" style=\"width: 32px; height: 32px; "
                       "background-color: "+(control->m_color.name())+"; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">2</div>";
            } else if (control->m_type == VCMatrixControl::Color2Reset) {
                QString btnLabel = tr("Color 2 Reset");
                str += "<div class=\"pushButton\" style=\"width: 66px; justify-content: flex-start!important; height: 32px; "
                       "background-color: #bbbbbb; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">"+btnLabel+"</div>";
            } else if (control->m_type == VCMatrixControl::Color3) {
                str += "<div class=\"pushButton\" style=\"width: 32px; height: 32px; "
                       "background-color: "+(control->m_color.name())+"; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">3</div>";
            } else if (control->m_type == VCMatrixControl::Color3Reset) {
                QString btnLabel = tr("Color 3 Reset");
                str += "<div class=\"pushButton\" style=\"width: 66px; justify-content: flex-start!important; height: 32px; "
                       "background-color: #bbbbbb; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">"+btnLabel+"</div>";
            } else if (control->m_type == VCMatrixControl::Color4) {
                str += "<div class=\"pushButton\" style=\"width: 32px; height: 32px; "
                       "background-color: "+(control->m_color.name())+"; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">4</div>";
            } else if (control->m_type == VCMatrixControl::Color4Reset) {
                QString btnLabel = tr("Color 4 Reset");
                str += "<div class=\"pushButton\" style=\"width: 66px; justify-content: flex-start!important; height: 32px; "
                       "background-color: #bbbbbb; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">"+btnLabel+"</div>";
            } else if (control->m_type == VCMatrixControl::Color5) {
                str += "<div class=\"pushButton\" style=\"width: 32px; height: 32px; "
                       "background-color: "+(control->m_color.name())+"; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">5</div>";
            } else if (control->m_type == VCMatrixControl::Color5Reset) {
                QString btnLabel = tr("Color 5 Reset");
                str += "<div class=\"pushButton\" style=\"width: 66px; justify-content: flex-start!important; height: 32px; "
                       "background-color: #bbbbbb; margin-right: 4px; margin-bottom: 4px;\" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">"+btnLabel+"</div>";
            } else if (control->m_type == VCMatrixControl::Animation || control->m_type == VCMatrixControl::Text) {
                QString btnLabel = control->m_resource;
                if (!control->m_properties.isEmpty())
                {
                        btnLabel += " (";
                        QMapIterator<QString, QString> it(control->m_properties);
                        while (it.hasNext())
                        {
                            it.next();
                            btnLabel += it.value();
                            if (it.hasNext())
                                btnLabel += ",";
                        }
                        btnLabel += ")";
                }
                str += "<div class=\"pushButton\" style=\"max-width: 66px; justify-content: flex-start!important; height: 32px; "
                       "background-color: #BBBBBB; margin-right: 4px; margin-bottom: 4px; \" "
                       "onclick=\"wcMatrixPushButtonClicked("+(QString::number(control->m_id))+")\">" + htmlEscaped(btnLabel) + "</div>";
            } else if (control->m_type == VCMatrixControl::Color1Knob
                    || control->m_type == VCMatrixControl::Color2Knob
                    || control->m_type == VCMatrixControl::Color3Knob
                    || control->m_type == VCMatrixControl::Color4Knob
                    || control->m_type == VCMatrixControl::Color5Knob) {
                KnobWidget *knob = qobject_cast<KnobWidget*>(matrix->getWidget(control));
                QString slID = QString::number(control->m_id);
                QColor color = control->m_type == VCMatrixControl::Color1Knob ? control->m_color : control->m_color.darker(250);

                str += "<div class=\"mpieWrapper\" data=\"" + slID + "\" style=\"margin-right: 4px; margin-bottom: 4px;\">";
                str += "<div class=\"mpie\" id=\"mpie" + slID + "\" style=\"--degValue:0;\">";
                str += "<div class=\"mknobWrapper\" id=\"mknobWrapper" + slID + "\">";
                str += "<div class=\"mknob\" id=\"mknob" + slID + "\" style=\"background-color: "+(color.name())+";\">";
                str += "<div class=\"mspot\" id=\"mspot" + slID + "\"></div>";
                str += "</div>\n</div>\n</div>\n</div>\n";

                m_JScode += "m_initVal[" + slID + "] = "+QString::number(knob->value())+"; \n";
                m_JScode += "m_isDragging[" + slID + "] = false;\n";
                connect(matrix, SIGNAL(matrixControlKnobValueChanged(int, int)),
                        this, SLOT(slotMatrixControlKnobValueChanged(int, int)), Qt::UniqueConnection);

            }
        }
        str += "</div>";
    }
    str += "</div>";

    str += "</div>";
    str += "</div>\n";

    connect(matrix, SIGNAL(sliderValueChanged(int)),
            this, SLOT(slotMatrixSliderValueChanged(int)), Qt::UniqueConnection);
    connect(matrix, SIGNAL(mtxColorChanged(int)),
            this, SLOT(slotMatrixColorChanged(int)), Qt::UniqueConnection);
    connect(matrix, SIGNAL(animationValueChanged(QString)),
            this, SLOT(slotMatrixAnimationValueChanged(QString)), Qt::UniqueConnection);

    return str;
}

QString WebAccess::getChildrenHTML(VCWidget *frame, int pagesNum, int currentPageIdx)
{
    if (frame == NULL)
        return QString();

    QString unifiedHTML;
    QStringList pagesHTML;
    VCFrame *lframe = qobject_cast<VCFrame *>(frame);
    if (lframe == NULL)
        return "";

    if (lframe->multipageMode())
    {
        for (int i = 0; i < pagesNum; i++)
        {
            QString fpID = QString("fp%1_%2").arg(frame->id()).arg(i);
            QString pg = "<div class=\"vcframePage\" id=\"" + fpID + "\"";
            if (i == currentPageIdx)
                pg += " style=\"visibility: inherit;\"";
            pg += ">\n";
            pagesHTML << pg;
        }
    }

    QList<VCWidget *> chList = frame->findChildren<VCWidget*>();

    qDebug () << "getChildrenHTML: found " << chList.count() << " children";

    foreach (VCWidget *widget, chList)
    {
        if (widget->parentWidget() != frame)
            continue;

        QString str;
        bool restoreDisable = false;

        if (pagesNum > 0 && !widget->isEnabled())
        {
            widget->setEnabled(true);
            restoreDisable = true;
        }

        switch (widget->type())
        {
            case VCWidget::FrameWidget:
                str = getFrameHTML(qobject_cast<VCFrame *>(widget));
            break;
            case VCWidget::SoloFrameWidget:
                str = getSoloFrameHTML(qobject_cast<VCSoloFrame *>(widget));
            break;
            case VCWidget::ButtonWidget:
                str = getButtonHTML(qobject_cast<VCButton *>(widget));
            break;
            case VCWidget::SliderWidget:
                str = getSliderHTML(qobject_cast<VCSlider *>(widget));
            break;
            case VCWidget::LabelWidget:
                str = getLabelHTML(qobject_cast<VCLabel *>(widget));
            break;
            case VCWidget::AudioTriggersWidget:
                str = getAudioTriggersHTML(qobject_cast<VCAudioTriggers *>(widget));
            break;
            case VCWidget::CueListWidget:
                str = getCueListHTML(qobject_cast<VCCueList *>(widget));
            break;
            case VCWidget::ClockWidget:
                str = getClockHTML(qobject_cast<VCClock *>(widget));
            break;
            case VCWidget::AnimationWidget:
                str = getMatrixHTML(qobject_cast<VCMatrix *>(widget));
            break;
            default:
                str = getWidgetHTML(widget);
            break;
        }
        if (lframe->multipageMode() && pagesNum > 0)
        {
            if (widget->page() < pagesHTML.count())
                pagesHTML[widget->page()] += str;
        }
        else
            unifiedHTML += str;

        // Off on the console: looking at it from a browser doesn't turn it on
        if (restoreDisable)
            widget->setEnabled(false);
    }

    if (pagesNum > 0)
    {
        for (int i = 0; i < pagesHTML.count(); i++)
        {
            unifiedHTML += pagesHTML.at(i);
            unifiedHTML += "</div>\n";
        }
    }
    return unifiedHTML;
}

void WebAccess::slotGrandMasterValueChanged(uchar value)
{
    GrandMaster::ValueMode gmValueMode = m_vc->properties().grandMasterValueMode();
    QString gmDisplayValue;
    if (gmValueMode == GrandMaster::Limit)
    {
        gmDisplayValue = QString("%1").arg(value, 3, 10, QChar('0'));
    }
    else
    {
        int p = qFloor(((double(value) / double(UCHAR_MAX)) * double(100)) + 0.5);
        gmDisplayValue = QString("%1%").arg(p, 2, 10, QChar('0'));
    }
    QString wsMessage = QString("GM_VALUE|%1|%2").arg(value).arg(gmDisplayValue);
    sendWebSocketMessage(wsMessage);
}

QString WebAccess::getGrandMasterSliderHTML()
{
    if (!m_vc->properties().grandMasterVisible())
        return "";

    GrandMaster::ValueMode gmValueMode = m_vc->properties().grandMasterValueMode();
    GrandMaster::SliderMode gmSliderMode = m_vc->properties().grandMasterSliderMode();
    uchar gmValue = m_doc->inputOutputMap()->grandMasterValue();

    QString gmDisplayValue;
    if (gmValueMode == GrandMaster::Limit)
    {
        gmDisplayValue = QString("%1").arg(gmValue, 3, 10, QChar('0'));
    }
    else
    {
        int p = qFloor(((double(gmValue) / double(UCHAR_MAX)) * double(100)) + 0.5);
        gmDisplayValue = QString("%1%").arg(p, 2, 10, QChar('0'));
    }

    QString str = "<div id=\"vcGM\">";
    str += "<div class=\"vcslLabel\" id=\"vcGMSliderLabel\">"+gmDisplayValue+"</div>\n";

    int rotate = gmSliderMode == GrandMaster::SliderMode::Inverted ? 90 : 270;
    QString mt = gmSliderMode == GrandMaster::SliderMode::Inverted ? "calc(-100vh + 120px)" : "calc(100vh - 120px)";
    int min = 0;
    int max = 255;

    str +=  "<input type=\"range\" class=\"vVertical\" id=\"vcGMSlider\" "
                "oninput=\"grandMasterValueChange();\" ontouchmove=\"grandMasterValueChange();\" "
                "style=\"width: calc(100vh - 120px); margin-top: " + mt + "; "
                "margin-left: 20px; "
                "--rotate: "+QString::number(rotate)+"\" "
                "min=\""+QString::number(min)+"\" max=\""+QString::number(max)+"\" "
                "step=\"1\" value=\"" + QString::number(gmValue) + "\">\n";
    str += "<div class=\"vcslLabel\">GM</div>";
    str += "</div>\n";

    connect(m_doc->inputOutputMap(), SIGNAL(grandMasterValueChanged(uchar)),
            this, SLOT(slotGrandMasterValueChanged(uchar)), Qt::UniqueConnection);

    return str;
}

QString WebAccess::getVCHTML()
{
    m_CSScode = "<link href=\"common.css\" rel=\"stylesheet\" media=\"screen\">\n";
    m_CSScode += "<link href=\"virtualconsole.css\" rel=\"stylesheet\" media=\"screen\">\n";
    m_JScode = "<script src=\"virtualconsole.js\"></script>\n"
               "<script src=\"websocket.js\"></script>\n"
               "<script>\n";

    VCFrame *mainFrame = m_vc->contents();
    QSize mfSize = mainFrame->size();
    QString widgetsHTML =
            "<form action=\"/loadProject\" method=\"POST\" enctype=\"multipart/form-data\">\n"
                "<input id=\"loadTrigger\" type=\"file\" accept=\".qxw\" "
                "onchange=\"document.getElementById('submitTrigger').click();\" name=\"qlcprj\">\n"
                "<input id=\"submitTrigger\" type=\"submit\">\n"
            "</form>\n"

            "<div class=\"controlBar\">\n"
            "<a class=\"button button-blue\" href=\"javascript:document.getElementById('loadTrigger').click();\">\n"
            "<span>" + tr("Load project") + "</span></a>\n"

            "<a class=\"button button-blue\" href=\"/simpleDesk\"><span>" + tr("Simple Desk") + "</span></a>\n"

            "<a class=\"button button-blue\" href=\"/config\"><span>" + tr("Configuration") + "</span></a>\n"

            "<div class=\"swInfo\">" + QString(APPNAME) + " " + QString(APPVERSION) + "</div>"
            "</div>\n";

    widgetsHTML += "<div id=\"vc\">\n";
    widgetsHTML += getGrandMasterSliderHTML();
    widgetsHTML += "<div id=\"vcScrollContainer\">\n";
    widgetsHTML += "<div style=\"position: relative; "
            "width: " + QString::number(mfSize.width()) +
            "px; height: " + QString::number(mfSize.height()) + "px; "
            "background-color: " + mainFrame->backgroundColor().name() + ";\">\n";

    widgetsHTML += getChildrenHTML(mainFrame, 0, 0);

    widgetsHTML += "</div>\n";
    widgetsHTML += "</div>\n";
    m_JScode += "\n</script>\n";

    QString str = HTML_HEADER + m_CSScode + "</head>\n<body>\n" + widgetsHTML + "</div>\n" + m_JScode + "</body>\n</html>";
    return str;
}

QString WebAccess::getSimpleDeskHTML()
{
    QString str = HTML_HEADER;
    return str;
}

void WebAccess::slotVCLoaded()
{
    m_pendingProjectLoaded = true;
}
