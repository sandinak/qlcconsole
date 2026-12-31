/*
  Q Light Controller Plus
  webaccess.h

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

#ifndef WEBACCESS_H
#define WEBACCESS_H

#include <QSet>
#include <QHash>
#include <QElapsedTimer>

#include "webaccessbase.h"
#include "crewpingate.h"

class WebAccessRun;
class WebAccessSpotter;
class WebAccessCrew;
class WebAccessFocus;

class VCAudioTriggers;
class VirtualConsole;
class VCSoloFrame;
class SimpleDesk;
class VCCueList;
class VCButton;
class VCWidget;
class VCSlider;
class VCLabel;
class VCFrame;
class VCClock;
class VCMatrix;
class Doc;

class QHttpRequest;
class QHttpResponse;
class QHttpConnection;

class WebAccess final : public WebAccessBase
{
    Q_OBJECT
public:
    /** @a bindAddress: where to listen (--web-bind); null for this
     *  computer only (WebAccessBase::defaultBindAddress()) */
    explicit WebAccess(Doc *doc, VirtualConsole *vcInstance, SimpleDesk *sdInstance,
                       int portNumber, bool enableAuth, QString passwdFile = QString(),
                       const QHostAddress &bindAddress = QHostAddress(),
                       QObject *parent = 0);
    /** Destructor */
    ~WebAccess();

    QString getWidgetBackgroundImage(VCWidget *widget);
    QString getWidgetHTML(VCWidget *widget);
    QString getFrameHTML(VCFrame *frame);
    QString getSoloFrameHTML(VCSoloFrame *frame);
    QString getButtonHTML(VCButton *btn);
    QString getSliderHTML(VCSlider *slider);
    QString getLabelHTML(VCLabel *label);
    QString getAudioTriggersHTML(VCAudioTriggers *triggers);
    QString getCueListHTML(VCCueList *cue);
    QString getClockHTML(VCClock *clock);
    QString getMatrixHTML(VCMatrix *matrix);
    QString getGrandMasterSliderHTML();

    QString getChildrenHTML(VCWidget *frame, int pagesNum, int currentPageIdx);
    QString getVCHTML();

    QString getSimpleDeskHTML();

    bool phoneHoldsOrArms() const override;

    /** What a page on the crew network (phoneOnlyPeer()) may send: the
     *  spotter's and crew page's own commands (QLC+SPOT|, QLC+CREW|), the
     *  spotter's PIN included (QLC+SPOT|pin) -- never QLC+RUN| */
    static bool phonePageCommand(const QString &data);

    /** A page's command as the log may show it: no PIN, token or password */
    static QString loggable(const QString &data);

    /** A spotter's PIN (the show's) from the crew network: "ok", "bad" or
     *  "locked", by its own count (CrewPinGate), never the Run page's
     *  (WebAccessRun::checkPin()): the console's PIN stays usable on the
     *  show network throughout. @p pairing: the page's card
     *  (WebAccessSpotter::pairingKey()), what makes it known. With no show
     *  PIN set: "ok", counted nowhere, nobody made known. @p crewPin: it is
     *  the crew PIN (WebAccessSpotter::crewPinOpens()), right as well. */
    QString checkCrewPin(const QHostAddress &peer, const QString &pairing, const QString &pin, bool *crewPin = nullptr);

protected:
    void forgetConnection(QHttpConnection *conn) override;

protected slots:
    void slotHandleHTTPRequest(QHttpRequest *req, QHttpResponse *resp) override;
    void slotHandleWebSocketRequest(QHttpConnection *conn, QString data) override;
    void slotHandleWebSocketClose(QHttpConnection *conn) override;

    void slotFunctionStarted(quint32 fid) override;
    void slotFunctionStopped(quint32 fid) override;

    void slotVCLoaded();
    void slotButtonStateChanged(int state);
    void slotButtonDisableStateChanged(bool disable);
    void slotLabelDisableStateChanged(bool disable);
    void slotSliderValueChanged(QString val);
    void slotSliderDisableStateChanged(bool disable);
    void slotAudioTriggersToggled(bool toggle);
    void slotCueIndexChanged(int idx);
    void slotCueStepNoteChanged(int idx, QString note);
    void slotCueProgressStateChanged();
    void slotCueShowSideFaderPanel();
    void slotCueSideFaderValueChanged();
    void slotCuePlaybackStateChanged();
    void slotCueDisableStateChanged(bool disable);
    void slotClockTimeChanged(quint32 time);
    void slotClockDisableStateChanged(bool disable);
    void slotFramePageChanged(int pageNum);
    void slotFrameDisableStateChanged(bool disable);
    void slotMatrixSliderValueChanged(int value);
    void slotMatrixColorChanged(int);
    void slotMatrixAnimationValueChanged(QString name);
    void slotMatrixControlKnobValueChanged(int controlID, int value);

    void slotGrandMasterValueChanged(uchar value);

    /** The Run page's state changed: to every Run page open. */
    void slotRunState(const QByteArray &json);
    /** The focus remote's state changed: to every focus page open. */
    void slotFocusState(const QByteArray &json);
    /** A spotter's phone page's state changed: to that page (board Q403 A). */
    void slotSpotterState(const void *client, const QByteArray &json);
    /** A crew station's phone page's state changed (docs/design/CREW_CALLS.md). */
    void slotCrewState(const void *client, const QByteArray &json);
    void slotCallsBook(const void *client, const QByteArray &json);

protected:
    /** QLC+RUN|hello, pin|<PIN>, go, back, stop, subgo, subback from the
     *  phone Run page (/run); answered RUN|state|{json}, RUN|pin|ok|bad|locked
     *  and RUN|ack|<command>|ok|refused|needpin|nothing */
    void handleRunCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList);

    /** QLC+FOCUS|hello, nudge|<dPan>|<dTilt>, press|<role>, call|<index>,
     *  fixture|<id>, ping|<t> from the focus remote (/focus); the PIN is
     *  the Run page's (QLC+RUN|pin). Answered FOCUS|state|{json},
     *  FOCUS|ack|<what>|ok|refused|needpin|nothing and FOCUS|pong|<t>. */
    void handleFocusCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList);

    /** QLC+SPOT|hello, pick|<spotter>, hold|1|0, beat|1|0 from a spotter's
     *  phone (/spotter, board Q403 A); the PIN is the Run page's
     *  (QLC+RUN|pin). Answered SPOT|state|{json} and
     *  SPOT|ack|hold|ok|elsewhere|release|needpin|nospotter. */
    void handleSpotterCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList);
    /** QLC+CREW|hello, pair|show|id|token, beat, ack|<cue id> from a crew
     *  station's phone (/crew); answers CREW|pairack|ok|bad, CREW|alive,
     *  CREW|ackack|ok|needpin|nocall|nostation. */
    void handleCrewCommand(QHttpConnection *conn, WebAccessUser *user, const QStringList &cmdList);

    WebAccessRun *m_run = nullptr;
    WebAccessFocus *m_focus = nullptr;
    WebAccessSpotter *m_spotter = nullptr;
    WebAccessCrew *m_crew = nullptr;
    QSet<QHttpConnection *> m_focusClients;  ///< focus pages that said hello
    QSet<QHttpConnection *> m_runClients;    ///< connections that said hello
    /** ... and gave the show's PIN: the PIN's hash then (runUnlocked()) */
    QHash<QHttpConnection *, QString> m_runUnlocked;
    /** @a conn gave the PIN the show has now. A page let in before one was
     *  set, or under the one before, or in another show, is asked again. */
    bool runUnlocked(QHttpConnection *conn) const;
    /** When each Run page's last note was kept (m_noteClock ms): one a
     *  second (WebAccessRun::kNoteGapMs). */
    QHash<QHttpConnection *, qint64> m_runNoteAt;
    QElapsedTimer m_noteClock;
    /** The clock a Run page's GO is stamped by (QLC+RUN|beat, |at) */
    QElapsedTimer m_runClock;
    /** Wrong PINs from the crew network (checkCrewPin()), per phone and in all */
    CrewPinGate m_spotterPinGate;   ///< the show's PIN, from the crew network
    CrewPinGate m_crewPinGate;      ///< the crew PIN, from the crew network
    QElapsedTimer m_crewPinClock;
    class QTimer *m_crewPinAlertEnd = nullptr;
    /** The crew network's wrong PINs locked it: said to the operator
     *  (ShowWebAccess::setCrewPinAlert()) until @p untilMs (steady ms) */
    void crewPinTripped(qint64 untilMs);
    qint64 crewPinNow();
    QString m_JScode;
    QString m_CSScode;

    void handleProjectLoad(const QByteArray &projectXml) override;
    bool storeFixtureDefinition(const QString &fxName, const QByteArray &fixtureXML) override;
    bool isShowImage(const QString &path) const override;
    void handleAutostartProject(const QString &path) override;

signals:
    void toggleDocMode();
    void loadProject(QString xmlData);
    void storeAutostartProject(QString filename);

public slots:

};

#endif // WEBACCESS_H
