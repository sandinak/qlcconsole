/*
  Q Light Controller Plus
  songtempodialog.cpp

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
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QHeaderView>
#include <QTreeWidget>

#include "songtempodialog.h"
#include "audioplugincache.h"
#include "audiodecoder.h"
#include "audioitem.h"
#include "doc.h"

SongTempoDialog::SongTempoDialog(const QString &path, const TempoService::DecoderFactory &makeDecoder,
                                 int beatsPerBar, int showBpm, qint64 playheadMs, QWidget *parent)
    : QDialog(parent)
    , m_path(path)
    , m_makeDecoder(makeDecoder)
    , m_beatsPerBar(beatsPerBar)
    , m_showBpm(showBpm)
    , m_playheadMs(playheadMs)
{
    setWindowTitle(tr("Song Tempo"));
    setObjectName(QStringLiteral("songTempoDialog"));

    QVBoxLayout *lay = new QVBoxLayout(this);
    QFormLayout *form = new QFormLayout();
    lay->addLayout(form);

    // The tempo: typed, tapped, halved or doubled.
    QWidget *tempoRow = new QWidget(this);
    QHBoxLayout *tl = new QHBoxLayout(tempoRow);
    tl->setContentsMargins(0, 0, 0, 0);
    m_bpmSpin = new QDoubleSpinBox(tempoRow);
    m_bpmSpin->setObjectName(QStringLiteral("tempoBpm"));
    m_bpmSpin->setRange(0, 300);
    m_bpmSpin->setDecimals(2);
    m_bpmSpin->setSuffix(tr(" BPM"));
    m_bpmSpin->setSpecialValueText(tr("None (the show's)"));
    m_bpmSpin->setToolTip(tr("The song's beats per minute; 0 counts the show's tempo here"));
    tl->addWidget(m_bpmSpin);
    m_tapButton = new QPushButton(tr("Tap"), tempoRow);
    m_tapButton->setObjectName(QStringLiteral("tempoTap"));
    m_tapButton->setToolTip(tr("Click on each beat: the tempo of your clicks"));
    m_tapButton->setAutoDefault(false);
    tl->addWidget(m_tapButton);
    m_halfButton = new QPushButton(QStringLiteral("½×"), tempoRow);
    m_halfButton->setObjectName(QStringLiteral("tempoHalf"));
    m_halfButton->setToolTip(tr("Half the tempo (the beat was counted twice as fast)"));
    m_halfButton->setAutoDefault(false);
    tl->addWidget(m_halfButton);
    m_doubleButton = new QPushButton(QStringLiteral("2×"), tempoRow);
    m_doubleButton->setObjectName(QStringLiteral("tempoDouble"));
    m_doubleButton->setToolTip(tr("Twice the tempo (the beat was counted half as fast)"));
    m_doubleButton->setAutoDefault(false);
    tl->addWidget(m_doubleButton);
    form->addRow(tr("Tempo"), tempoRow);

    // The first downbeat: bar 1, beat 1, from the song's start.
    QWidget *downRow = new QWidget(this);
    QHBoxLayout *dl = new QHBoxLayout(downRow);
    dl->setContentsMargins(0, 0, 0, 0);
    m_downbeatSpin = new QDoubleSpinBox(downRow);
    m_downbeatSpin->setObjectName(QStringLiteral("tempoDownbeat"));
    m_downbeatSpin->setRange(-10, 3600);
    m_downbeatSpin->setDecimals(3);
    m_downbeatSpin->setSingleStep(0.01);
    m_downbeatSpin->setSuffix(tr(" s"));
    m_downbeatSpin->setToolTip(tr("Where bar 1 beat 1 falls, from the start of the song"));
    dl->addWidget(m_downbeatSpin);
    m_hereButton = new QPushButton(tr("At the Playhead"), downRow);
    m_hereButton->setObjectName(QStringLiteral("tempoDownbeatHere"));
    m_hereButton->setAutoDefault(false);
    m_hereButton->setEnabled(m_playheadMs >= 0);
    m_hereButton->setToolTip(m_playheadMs >= 0
                             ? tr("Bar 1 beat 1 where the playhead is")
                             : tr("Put the playhead on the song's first downbeat to use this"));
    dl->addWidget(m_hereButton);
    form->addRow(tr("First downbeat"), downRow);

    // The meter: the beats in a bar (a waltz is 3), found when the accents
    // show it; the bars, the position and the count-in count in it.
    m_meterCombo = new QComboBox(this);
    m_meterCombo->setObjectName(QStringLiteral("tempoMeter"));
    m_meterCombo->addItem(tr("The show's (%1)").arg(m_beatsPerBar), 0);
    for (int b : { 2, 3, 4, 6 })
        m_meterCombo->addItem(tr("%1 beats (%1/4)").arg(b), b);
    m_meterCombo->setToolTip(tr("Beats in a bar of this song (a waltz: 3): its bars on the ruler, "
                                "the position, the click's accent and the count-in"));
    form->addRow(tr("Beats per bar"), m_meterCombo);

    m_detectButton = new QPushButton(tr("Find in the Audio"), this);
    m_detectButton->setObjectName(QStringLiteral("tempoDetect"));
    m_detectButton->setAutoDefault(false);
    m_detectButton->setToolTip(tr("Find the tempo and the first downbeat in the song again "
                                  "(replaces one set by hand)"));
    QHBoxLayout *detectRow = new QHBoxLayout();
    detectRow->addWidget(m_detectButton);
    detectRow->addStretch();
    lay->addLayout(detectRow);

    // The tempo map: the points found across the song, and those set here.
    QLabel *mapLabel = new QLabel(tr("Tempo map"), this);
    lay->addWidget(mapLabel);
    m_mapList = new QTreeWidget(this);
    m_mapList->setObjectName(QStringLiteral("tempoMap"));
    m_mapList->setRootIsDecorated(false);
    m_mapList->setHeaderLabels(QStringList() << tr("From") << tr("Tempo") << tr("Set"));
    m_mapList->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_mapList->setMinimumHeight(110);
    m_mapList->setToolTip(tr("The song's tempo from each point to the next. Pick one to type or "
                             "tap its tempo."));
    lay->addWidget(m_mapList);
    QHBoxLayout *mapButtons = new QHBoxLayout();
    m_addPointButton = new QPushButton(tr("Add at Playhead"), this);
    m_addPointButton->setObjectName(QStringLiteral("tempoPointAdd"));
    m_addPointButton->setAutoDefault(false);
    m_addPointButton->setToolTip(m_playheadMs >= 0
                                 ? tr("A tempo point set by hand where the playhead is: type or tap "
                                      "the tempo from there on")
                                 : tr("Put the playhead where the tempo changes to use this"));
    mapButtons->addWidget(m_addPointButton);
    m_removePointButton = new QPushButton(tr("Remove"), this);
    m_removePointButton->setObjectName(QStringLiteral("tempoPointRemove"));
    m_removePointButton->setAutoDefault(false);
    m_removePointButton->setToolTip(tr("Take the picked tempo point away"));
    mapButtons->addWidget(m_removePointButton);
    mapButtons->addStretch();
    lay->addLayout(mapButtons);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("tempoStatus"));
    m_status->setWordWrap(true);
    m_status->setMinimumWidth(360);
    lay->addWidget(m_status);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);

    connect(m_bpmSpin, &QDoubleSpinBox::valueChanged, this, [this](double v)
    {
        // The picked point's tempo, set by hand; none: the song has no tempo
        if (v <= 0)
        {
            m_points.clear();
            m_current = -1;
        }
        else if (m_current >= 0 && m_current < m_points.count())
        {
            m_points[m_current].bpm = v;
            m_points[m_current].manual = true;
        }
        refreshMap();
        slotEdited();
    });
    connect(m_downbeatSpin, &QDoubleSpinBox::valueChanged, this, &SongTempoDialog::slotEdited);
    connect(m_tapButton, &QPushButton::clicked, this, [this]()
    {
        if (m_tapClock.isValid() == false)
            m_tapClock.start();
        tap(m_tapClock.elapsed());
    });
    // Half and double: the whole map (the beat was counted at the wrong speed)
    auto scale = [this](double f)
    {
        if (m_bpmSpin->value() <= 0)
            return;
        for (TempoPoint &p : m_points)
            p.bpm = qBound(1.0, p.bpm * f, m_bpmSpin->maximum());
        m_bpmSpin->setValue(qMin(m_bpmSpin->maximum(), m_bpmSpin->value() * f));
    };
    connect(m_halfButton, &QPushButton::clicked, this, [scale]() { scale(0.5); });
    connect(m_doubleButton, &QPushButton::clicked, this, [scale]() { scale(2.0); });
    connect(m_hereButton, &QPushButton::clicked, this, [this]()
    {
        m_downbeatSpin->setValue(double(m_playheadMs) / 1000.0);
    });
    connect(m_detectButton, &QPushButton::clicked, this, &SongTempoDialog::detect);
    connect(m_mapList, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item)
    {
        if (item != nullptr && item->data(0, Qt::UserRole).isValid())
            setCurrentPoint(item->data(0, Qt::UserRole).toInt());
    });
    connect(m_addPointButton, &QPushButton::clicked, this, [this]()
    {
        addPoint(qint32(m_playheadMs));
    });
    connect(m_removePointButton, &QPushButton::clicked, this, [this]()
    {
        removePoint(m_current);
    });
    connect(TempoService::instance(), &TempoService::detected,
            this, &SongTempoDialog::slotDetected);

    refreshMap();
    updateStatus();
}

void SongTempoDialog::setValues(double bpm, qint32 downbeatMs)
{
    const QSignalBlocker b1(m_bpmSpin);
    const QSignalBlocker b2(m_downbeatSpin);
    m_bpmSpin->setValue(bpm);
    m_downbeatSpin->setValue(double(downbeatMs) / 1000.0);
}

void SongTempoDialog::setMeter(int beatsPerBar)
{
    const int i = m_meterCombo->findData(beatsPerBar);
    m_meterCombo->setCurrentIndex(i >= 0 ? i : 0);
}

int SongTempoDialog::meter() const
{
    return m_meterCombo->currentData().toInt();
}

void SongTempoDialog::setTempo(double bpm, qint32 downbeatMs, ShowFunction::TempoSource source)
{
    setValues(bpm, downbeatMs);
    m_source = source;
    // The grid found in the audio this session, when it is the one shown
    m_gridMs = -1;
    m_countInMs = -1;
    TempoResult found;
    if (source == ShowFunction::TempoDetected
        && TempoService::instance()->known(m_path, m_beatsPerBar, &found)
        && found.steady && found.downbeatMs == downbeatMs)
    {
        m_gridMs = found.gridMs;
        m_countInMs = found.countInMs;
    }
    updateStatus();
}

void SongTempoDialog::setTempoMap(const QVector<TempoPoint> &points, qint32 steadyFromMs)
{
    m_points = points;
    m_steadyFrom = steadyFromMs;
    // The point the first downbeat plays at
    m_current = -1;
    for (int i = 0; i < m_points.count(); i++)
        if (m_current < 0 || m_points[i].ms <= downbeatMs())
            m_current = i;
    if (m_current >= 0)
    {
        const QSignalBlocker b(m_bpmSpin);
        m_bpmSpin->setValue(m_points[m_current].bpm);
    }
    refreshMap();
    updateStatus();
}

void SongTempoDialog::setCurrentPoint(int index)
{
    if (index < 0 || index >= m_points.count() || index == m_current)
        return;
    m_current = index;
    {
        const QSignalBlocker b(m_bpmSpin);
        m_bpmSpin->setValue(m_points[index].bpm);
    }
    refreshMap();
}

bool SongTempoDialog::addPoint(qint32 ms)
{
    if (ms < 0 || m_bpmSpin->value() <= 0)
        return false;
    // The one tempo so far: a point of it at the downbeat first, so the new
    // one changes the song from here on only.
    if (m_points.isEmpty())
    {
        TempoPoint first;
        first.ms = downbeatMs();
        first.bpm = m_bpmSpin->value();
        first.manual = (m_source == ShowFunction::TempoManual);
        m_points.append(first);
    }
    const TempoMap map(m_points, double(downbeatMs()));
    TempoPoint p;
    p.ms = ms;
    p.bpm = map.bpmAt(double(ms));
    p.manual = true;
    int at = 0;
    while (at < m_points.count() && m_points[at].ms < ms)
        at++;
    if (at < m_points.count() && m_points[at].ms == ms)
        m_points[at] = p;
    else
        m_points.insert(at, p);
    m_current = at;
    {
        const QSignalBlocker b(m_bpmSpin);
        m_bpmSpin->setValue(p.bpm);
    }
    refreshMap();
    slotEdited();
    return true;
}

void SongTempoDialog::removePoint(int index)
{
    if (index < 0 || index >= m_points.count())
        return;
    m_points.remove(index);
    m_current = qMin(index, int(m_points.count()) - 1);
    if (m_current >= 0)
    {
        const QSignalBlocker b(m_bpmSpin);
        m_bpmSpin->setValue(m_points[m_current].bpm);
    }
    refreshMap();
    slotEdited();
}

QString SongTempoDialog::timeText(qint32 ms)
{
    const QString sign = ms < 0 ? QStringLiteral("-") : QString();
    const qint64 a = qAbs(qint64(ms));
    // units-ok: minutes and seconds
    return QStringLiteral("%1%2:%3.%4").arg(sign).arg(a / 60000)
                                       .arg((a / 1000) % 60, 2, 10, QLatin1Char('0'))
                                       .arg(a % 1000, 3, 10, QLatin1Char('0'));
}

void SongTempoDialog::refreshMap()
{
    const QSignalBlocker b(m_mapList);
    m_mapList->clear();
    // An intro with no steady beat: counted on the first tempo
    if (m_steadyFrom > 0 && m_points.isEmpty() == false)
    {
        QTreeWidgetItem *intro = new QTreeWidgetItem(m_mapList);
        intro->setText(0, timeText(0));
        intro->setText(1, tr("Free"));
        intro->setText(2, tr("no steady beat before %1").arg(timeText(m_steadyFrom)));
        intro->setFlags(Qt::ItemIsEnabled);
        intro->setToolTip(1, tr("No steady beat here (an intro): the grid counts it on the first tempo"));
    }
    if (m_points.isEmpty() && m_bpmSpin->value() > 0)
    {
        QTreeWidgetItem *one = new QTreeWidgetItem(m_mapList);
        one->setText(0, tr("All through"));
        one->setText(1, tr("%1 BPM").arg(m_bpmSpin->value(), 0, 'f', 2));
        one->setText(2, m_source == ShowFunction::TempoManual ? tr("by hand") : QString());
        one->setFlags(Qt::ItemIsEnabled);
    }
    for (int i = 0; i < m_points.count(); i++)
    {
        const TempoPoint &p = m_points[i];
        QTreeWidgetItem *item = new QTreeWidgetItem(m_mapList);
        item->setText(0, timeText(p.ms));
        item->setText(1, tr("%1 BPM").arg(p.bpm, 0, 'f', 2));
        item->setText(2, p.manual ? tr("by hand") : tr("found"));
        item->setData(0, Qt::UserRole, i);
        if (i == m_current)
            m_mapList->setCurrentItem(item);
    }
    m_addPointButton->setEnabled(m_playheadMs >= 0 && m_bpmSpin->value() > 0);
    m_removePointButton->setEnabled(m_current >= 0 && m_current < m_points.count());
}

double SongTempoDialog::bpm() const
{
    // With a map: the tempo at the first downbeat (the Tempo field is the
    // picked point's)
    if (m_points.isEmpty() == false && m_bpmSpin->value() > 0)
        return TempoMap(m_points, double(downbeatMs())).bpmAt(double(downbeatMs()));
    return m_bpmSpin->value();
}

qint32 SongTempoDialog::downbeatMs() const
{
    return qint32(qRound64(m_downbeatSpin->value() * 1000.0));
}

void SongTempoDialog::slotEdited()
{
    // Typed, tapped, halved or doubled: set by hand, which wins over a
    // later detection. No tempo: the show's.
    m_pending = false;
    m_source = m_bpmSpin->value() > 0 ? ShowFunction::TempoManual : ShowFunction::TempoNone;
    updateStatus();
}

void SongTempoDialog::tap(qint64 ms)
{
    if (m_taps.isEmpty() == false && ms - m_taps.last() > 2000)
        m_taps.clear();
    m_taps.append(ms);
    while (m_taps.count() > 9)
        m_taps.removeFirst();
    if (m_taps.count() < 2)
    {
        m_status->setText(tr("Tap on each beat…"));
        return;
    }
    const double interval = double(m_taps.last() - m_taps.first()) / double(m_taps.count() - 1);
    if (interval <= 0)
        return;
    m_bpmSpin->setValue(qBound(1.0, 60000.0 / interval, m_bpmSpin->maximum()));
}

void SongTempoDialog::detect()
{
    m_unreadable = false;
    m_pending = TempoService::instance()->request(m_path, m_beatsPerBar, m_makeDecoder);
    m_unreadable = !m_pending;
    updateStatus();
}

void SongTempoDialog::slotDetected(const QString &path, const TempoResult &result)
{
    if (m_pending == false || path != m_path)
        return;
    m_pending = false;
    m_gridMs = result.steady ? result.gridMs : -1;
    m_countInMs = result.steady ? result.countInMs : -1;
    if (result.steady && result.beatsPerBar > 0)
        setMeter(result.beatsPerBar);
    if (result.steady)
    {
        setValues(result.bpm, result.downbeatMs);
        m_source = ShowFunction::TempoDetected;
        // the map found, with the points set here by hand
        setTempoMap(TempoMap::merged(result.points, m_points, m_beatsPerBar), result.steadyFromMs);
    }
    else
    {
        setValues(0, 0);
        m_source = ShowFunction::TempoNone;
        setTempoMap(QVector<TempoPoint>(), 0);
    }
    updateStatus();
}

QString SongTempoDialog::statusText() const
{
    if (m_pending)
        return tr("Finding the tempo…");
    if (m_unreadable)
        return tr("Can't read the song's file: type the tempo, or tap it.");
    switch (m_source)
    {
        case ShowFunction::TempoDetected:
        {
            const TempoMap map(m_points, double(downbeatMs()));
            QString text = map.varies(0.5)
                    ? tr("Found in the audio: %1 BPM at the first downbeat (%2 s), moving between "
                         "%3 and %4 BPM (the tempo map below).")
                          .arg(QString::number(bpm(), 'f', 2))
                          .arg(QString::number(double(downbeatMs()) / 1000.0, 'f', 2))
                          .arg(QString::number(map.minBpm(), 'f', 1))
                          .arg(QString::number(map.maxBpm(), 'f', 1))
                    : tr("Found in the audio: %1 BPM, the first downbeat at %2 s.")
                          .arg(QString::number(bpm(), 'f', 2))
                          .arg(QString::number(double(downbeatMs()) / 1000.0, 'f', 2));
            // The beat grid: where it starts and how well it lands on the song's beats
            if (m_gridMs >= 0)
                text += QLatin1Char(' ') + tr("The beat grid starts there (bar 1 beat 1 at %1) and "
                                              "lands on the song's beats within %2 ms.")
                                               .arg(timeText(downbeatMs()))
                                               .arg(qMax(1, qRound(m_gridMs)));
            // A count-in before the music: its pickup bars, not bar 1
            if (m_countInMs >= 0 && m_countInMs < downbeatMs())
                text += QLatin1Char(' ') + tr("The count-in from %1 counts as pickup bars before it "
                                              "(bar 0, bar -1).").arg(timeText(m_countInMs));
            if (m_sourceOffset > 0 && qAbs(qint64(m_sourceOffset) - qint64(downbeatMs())) <= 1)
                text += QLatin1Char(' ') + tr("Its silent lead-in (%1) is skipped: the clip starts "
                                              "on bar 1.").arg(timeText(qint32(m_sourceOffset)));
            if (m_steadyFrom > 0)
                text += QLatin1Char(' ') + tr("No steady beat before %1 (an intro): it counts on "
                                              "the first tempo.").arg(timeText(m_steadyFrom));
            return text + QLatin1Char(' ')
                   + tr("Inside the song the position, ruler, count-in, click and snap use it.");
        }
        case ShowFunction::TempoManual:
            return tr("Set by hand: it stays when the audio is looked at again.");
        case ShowFunction::TempoNone:
            return tr("No steady tempo: the show's tempo (%1 BPM) counts inside the song. "
                      "Type the tempo, or tap it.").arg(m_showBpm);
        default:
            return tr("Not looked at yet: Find in the Audio, or type the tempo, or tap it.");
    }
}

void SongTempoDialog::updateStatus()
{
    m_status->setText(statusText());
    m_detectButton->setEnabled(m_pending == false);
}

bool SongTempoDialog::editItem(AudioItem *item, int beatsPerBar, int showBpm, quint32 playheadMs,
                               QWidget *parent, const std::function<void()> &beforeChange)
{
    if (item == nullptr || item->showFunction() == nullptr || item->getAudio() == nullptr)
        return false;
    ShowFunction *sf = item->showFunction();
    Audio *audio = item->getAudio();
    const QString path = audio->getSourceFileName();
    Doc *doc = audio->doc();
    const qint64 playhead = (playheadMs >= sf->startTime() && playheadMs < sf->startTime() + sf->duration())
                            ? qint64(playheadMs - sf->startTime()) + qint64(sf->sourceOffset()) : -1;   // a point of the file
    SongTempoDialog dialog(path, [doc, path]() -> AudioDecoder *
                           { return doc->audioPluginCache()->getDecoderForFile(path); },
                           beatsPerBar, showBpm, playhead, parent);
    dialog.setTempo(sf->tempoBpm(), sf->downbeatMs(),
                    item->tempoPending() ? ShowFunction::TempoUnknown : sf->tempoSource());
    dialog.setTempoMap(sf->tempoPoints(), sf->tempoSteadyFromMs());
    dialog.setMeter(sf->beatsPerBar());
    dialog.setSourceOffset(sf->sourceOffset());
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const ShowFunction::TempoSource src = dialog.bpm() > 0 ? dialog.source() : ShowFunction::TempoNone;
    const double bpm = (src == ShowFunction::TempoNone) ? 0.0 : dialog.bpm();
    const QVector<TempoPoint> points = (src == ShowFunction::TempoNone) ? QVector<TempoPoint>()
                                                                        : dialog.points();
    const qint32 steadyFrom = points.isEmpty() ? 0 : dialog.steadyFromMs();
    if (src == sf->tempoSource() && qFuzzyCompare(bpm + 1.0, sf->tempoBpm() + 1.0)
        && dialog.downbeatMs() == sf->downbeatMs() && points == sf->tempoPoints()
        && steadyFrom == sf->tempoSteadyFromMs() && dialog.meter() == sf->beatsPerBar())
        return false;
    if (beforeChange)
        beforeChange();
    sf->setTempo(bpm, dialog.downbeatMs(), src);
    sf->setTempoMap(points, steadyFrom);
    sf->setBeatsPerBar(dialog.meter());
    doc->setModified();
    return true;
}
