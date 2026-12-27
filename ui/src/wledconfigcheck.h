/*
  Q Light Controller Plus
  wledconfigcheck.h

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef WLEDCONFIGCHECK_H
#define WLEDCONFIGCHECK_H

#include <QJsonObject>
#include "qlcui_export.h"
#include <QStringList>
#include <QObject>
#include <QHash>

class QNetworkAccessManager;
class QNetworkReply;
class Fixture;
class QWidget;
class QTimer;
class Doc;

/** @addtogroup ui UI
 * @{
 */

/**
 * Whether each WLED is set up the way this show drives it ("does this tool
 * check the wled host for proper config .. wled control .. or artnet").
 *
 * Every so often it reads each WLED fixture's own settings (/json/cfg) and
 * compares them with the fixture: driven through WLED's API, nothing should
 * be able to take it over with a stream (realtime receive off); driven by
 * Art-Net or sACN, the device has to listen on that protocol, on the universe
 * its output sends, at its address, in the DMX mode of its definition's mode.
 * What does not match is a Finding -- in the readiness footer and on the
 * fixture -- with the settings that would fix it, which fix() writes to the
 * device (after confirmFix() has shown exactly what changes).
 */
class QLC_UI_EXPORT WledConfigCheck final : public QObject
{
    Q_OBJECT

public:
    explicit WledConfigCheck(Doc *doc, QObject *parent = nullptr);
    ~WledConfigCheck();

    /** The one the app runs (nullptr before it has one). */
    static WledConfigCheck *instance() { return s_instance; }

    struct Finding
    {
        quint32 fixtureId = 0;
        QString ip;
        /** What does not match, one line each ("listens for E1.31, but its
         *  universe goes out as Art-Net"). Empty: set up right. */
        QStringList problems;
        /** The /json/cfg settings that would put it right (empty when
         *  nothing can). */
        QJsonObject fix;
        /** In words, what fix() would change ("Protocol: E1.31 → Art-Net"). */
        QStringList changes;

        /** Its LED count against the device's, when both are known and
         *  differ (0 otherwise): set apart from @a fix, since a wrong count
         *  leaves LEDs dark and it is asked for on its own. */
        int fixtureLeds = 0;
        int deviceLeds = 0;
        /** The /json/cfg settings that make the device drive fixtureLeds:
         *  its whole hw.led as it is, the one output's length and the total
         *  changed (WLED rebuilds the outputs from what is sent). Empty when
         *  it has several outputs. */
        QJsonObject ledFix;
        /** Why the count can't be set from here (several outputs). */
        QString ledRefusal;

        /** What the show leaves alone and says so, for Set Up ("Brightness
         *  limit: not set from the show (LED supply voltage unknown); ..."). */
        QStringList notes;
    };

    /** The fixtures whose WLED is not set up as the show drives it. */
    QList<Finding> findings() const;
    /** One fixture's (problems empty when it is fine or not known yet). */
    Finding finding(quint32 fixtureId) const;

    /** Whether @p fx is a WLED this checks: a WLED definition, on the
     *  network, with an IP. */
    static bool isWled(const Fixture *fx);

    /** Whether Fix on Device turns on a WLED's "Force max brightness" for
     *  pixels (this machine's setting, off by default): off, the board's own
     *  brightness still scales what the show sends. */
    static QString forceMaxBrightnessKey();
    static bool forceMaxBrightness();
    static void setForceMaxBrightness(bool on);

    /** The rules: @p fx as the show drives it against its device's own
     *  settings @p cfg (the /json/cfg document). Pure -- no network. */
    static Finding evaluate(Doc *doc, const Fixture *fx, const QJsonObject &cfg);

    /** How many LEDs the show says @p fx has: its heads (a pixel mode), or
     *  the LEDs set on it in Fixture Properties. 0 = not said (the
     *  definition's own guess, which the device's count overrides). */
    static int fixtureLedCount(Doc *doc, const Fixture *fx);

    /** Read every WLED's settings now (and again every so often). */
    void checkNow();

    /** Write each of @p fixtureIds' fix to its device, then read it back. */
    void fix(const QList<quint32> &fixtureIds);

    /** Show what fix() would change on each of @p fixtureIds, and do it if
     *  the user agrees. True when it was written. */
    bool confirmFix(QWidget *parent, const QList<quint32> &fixtureIds);

    /** Set the LED count of @p fixtureId's device to the fixture's (its
     *  finding's ledFix), wait for it to take, then read it back. False when
     *  there is nothing to set or it is refused (writeStatus() says why). */
    bool setLedCount(quint32 fixtureId);

    /** The device write at @p ip in progress or just done, in words, and
     *  whether it is still working; empty when there has been none lately. */
    QString writeStatus(const QString &ip, bool *busy = nullptr) const;

    /** How long a new LED count is waited for (tests make it quick). */
    void setLedWaits(int applyMs, int rebootMs, int pollMs);

    /** The settings this show keeps on every WLED it drives, against its
     *  /json/cfg @p cfg (pure, no network): its name (and mDNS name) the
     *  fixture's, nothing taken from or sent to other WLEDs (WLED sync),
     *  dark at power-on, and its brightness limiter from the fixture's Max
     *  draw when it has one. Never Wi-Fi, LED type, pins or colour order.
     *  A setting the device does not say is left alone. @p setUp: for Set
     *  Up (offerSetUp()), where the mDNS name is set with the name; as a
     *  finding (evaluate()) it is only put right with a name that differs. */
    static Finding setUpFor(Doc *doc, const Fixture *fx, const QJsonObject &cfg, bool setUp);

    /** The brightness limit (mA of its LED supply, what WLED's hw.led.maxpwr
     *  holds) that @p fx's Max draw allows: its watts at its circuit's
     *  voltage (@p volts, 120 V when it has none) over its LED supply's
     *  voltage (Fixture Properties ▸ LED supply). 0: no Max draw, or its LED
     *  supply is not known -- nothing is guessed. */
    static int limiterMilliamps(Doc *doc, const Fixture *fx, double *volts = nullptr);

    /** Offer, once, to set @p fixtureId's WLED up as this show drives it
     *  (setUpFor()): read its settings, ask with exactly what would change
     *  (confirmSetUp()), write only those, read them back. Asynchronous; how
     *  it went is writeStatus(). Nothing is asked when a Teaching show holds
     *  real output, the device does not answer, or nothing needs changing. */
    void offerSetUp(QWidget *parent, quint32 fixtureId);
    /** The same for several (a batch added or patched at once): every
     *  device is read first, then ONE confirmation lists each one's changes
     *  under its name. */
    void offerSetUp(QWidget *parent, const QList<quint32> &fixtureIds);

    /** Set @p fixtureIds' WLEDs up as this show drives them, without asking:
     *  patching a universe to a WLED is the one step that brings it in ("one
     *  step to include a device whatever it is"). Each device is read, sent
     *  what Set Up and Fix on Device would send (setUpFor() and evaluate():
     *  its name, sync off, dark at power-on, its limiter, and streams off
     *  for a lantern driven through its API), read back, and what happened
     *  is writeStatus(): "Set up …" for one that only needed this show's
     *  settings, "Reconfigured …" with what it was taking before when it was
     *  set up for something else, or why it could not be (writeFailed()). */
    void setUpNow(const QList<quint32> &fixtureIds, const QString &prefix = QString());
    /** The WLED fixtures on @p universe whose IP its WLED output sends to
     *  (primary or backup), the ones setUpNow() is for when that universe is
     *  patched. */
    static QList<quint32> fixturesSentTo(Doc *doc, quint32 universe);
    /** setUpNow() for every device @p universe's WLED output sends to: a
     *  device with no WLED fixture on that universe is said not set up
     *  (the show has nothing to name or size it by). What patching a
     *  universe to WLED calls. */
    void setUpUniverse(quint32 universe);
    /** Where @p universe's WLED should be sent instead: its fixture's own
     *  address, when nothing answers at the universe's and that fixture's
     *  WLED answers there (empty: no such suggestion). */
    QString suggestedIp(quint32 universe) const;
    /** Send @p universe's WLED to suggestedIp() (one undo step), then set it
     *  up. False when there is no suggestion. */
    bool sendThere(quint32 universe);
    /** The IPs @p universe's WLED output sends to (primary and backups). */
    static QStringList wledIps(Doc *doc, quint32 universe);
    /** The last write at @p ip (or reading it to set it up) failed. */
    bool writeFailed(const QString &ip) const;

    /** One device in the Set Up confirmation. */
    struct SetUpItem
    {
        QString fixtureName;
        QString ip;
        QStringList changes;
        QStringList notes;
    };
    /** The one confirmation: "Set up 'Staff L' (WLED 172.18.2.100) …", or
     *  for several, each under its name. */
    static bool confirmSetUp(QWidget *parent, const QList<SetUpItem> &items);

    /** How often it reads them again, ms (tests make it quick). */
    void setInterval(int ms);

    /** Where a fixture's device is asked, "http://<ip>" -- a test points
     *  this elsewhere. */
    static QString baseUrl(const QString &ip);

signals:
    /** The findings changed. */
    void changed();
    /** writeStatus(@p ip) changed. */
    void writeChanged(const QString &ip);

private:
    friend class WledConfigCheck_Test;
    /** A /json/cfg reply has finished: read it if it succeeded. */
    void replied(const QString &ip, QNetworkReply *reply);
    void receive(const QString &ip, const QByteArray &body, bool ok);
    /** Keep @p text as what the write at @p ip says now. */
    void noteWrite(const QString &ip, const QString &text, bool busy, bool failed = false);
    /** A device IP of @p universe that no fixture on it has, its MAC (empty:
     *  not learned) and whether it answered: follows a fixture known by that
     *  MAC to it, names both addresses, or sets it up without a fixture.
     *  @p deviceIps: how many such IPs the universe has. */
    void resolveDevice(quint32 universe, const QString &ip, const QString &mac, bool answered,
                       int deviceIps);
    QHash<quint32, QString> m_suggestions;      ///< universe -> fixture's IP to send to
    QHash<quint32, QString> m_suggestionFrom;   ///< universe -> the dead IP it replaces
    /** Write @p fix (Set Up's) to the device at @p ip, then read it back;
     *  @p done is said when it reads back as sent (else the plain one). */
    void writeSetUp(const QString &ip, const QJsonObject &fix, const QString &done = QString(),
                    const QString &prefix = QString());
    /** The footer's "wled.setup" entry: what the writes did lately. */
    void publishWrites();
    /** The footer's "wled.config" entry, from the findings. */
    void publish();

    static WledConfigCheck *s_instance;
    Doc *m_doc;
    QNetworkAccessManager *m_nam;
    QTimer *m_timer;
    QHash<QString, QJsonObject> m_cfg;          ///< ip -> its last /json/cfg
    QHash<QString, bool> m_answered;            ///< ip -> answered last time
    QHash<quint32, Finding> m_findings;
    struct Write { QString text; bool busy = false; bool failed = false; qint64 at = 0; };
    QHash<QString, Write> m_writes;             ///< ip -> its last device write
    int m_ledWaits[3] = { 8000, 45000, 1000 };
};

/** @} */

#endif
