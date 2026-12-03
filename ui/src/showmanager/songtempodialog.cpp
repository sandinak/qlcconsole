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
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>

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

    m_detectButton = new QPushButton(tr("Find in the Audio"), this);
    m_detectButton->setObjectName(QStringLiteral("tempoDetect"));
    m_detectButton->setAutoDefault(false);
    m_detectButton->setToolTip(tr("Find the tempo and the first downbeat in the song again "
                                  "(replaces one set by hand)"));
    QHBoxLayout *detectRow = new QHBoxLayout();
    detectRow->addWidget(m_detectButton);
    detectRow->addStretch();
    lay->addLayout(detectRow);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("tempoStatus"));
    m_status->setWordWrap(true);
    m_status->setMinimumWidth(360);
    lay->addWidget(m_status);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);

    connect(m_bpmSpin, &QDoubleSpinBox::valueChanged, this, &SongTempoDialog::slotEdited);
    connect(m_downbeatSpin, &QDoubleSpinBox::valueChanged, this, &SongTempoDialog::slotEdited);
    connect(m_tapButton, &QPushButton::clicked, this, [this]()
    {
        if (m_tapClock.isValid() == false)
            m_tapClock.start();
        tap(m_tapClock.elapsed());
    });
    connect(m_halfButton, &QPushButton::clicked, this, [this]()
    {
        if (m_bpmSpin->value() > 0)
            m_bpmSpin->setValue(m_bpmSpin->value() / 2.0);
    });
    connect(m_doubleButton, &QPushButton::clicked, this, [this]()
    {
        if (m_bpmSpin->value() > 0)
            m_bpmSpin->setValue(qMin(m_bpmSpin->maximum(), m_bpmSpin->value() * 2.0));
    });
    connect(m_hereButton, &QPushButton::clicked, this, [this]()
    {
        m_downbeatSpin->setValue(double(m_playheadMs) / 1000.0);
    });
    connect(m_detectButton, &QPushButton::clicked, this, &SongTempoDialog::detect);
    connect(TempoService::instance(), &TempoService::detected,
            this, &SongTempoDialog::slotDetected);

    updateStatus();
}

void SongTempoDialog::setValues(double bpm, qint32 downbeatMs)
{
    const QSignalBlocker b1(m_bpmSpin);
    const QSignalBlocker b2(m_downbeatSpin);
    m_bpmSpin->setValue(bpm);
    m_downbeatSpin->setValue(double(downbeatMs) / 1000.0);
}

void SongTempoDialog::setTempo(double bpm, qint32 downbeatMs, ShowFunction::TempoSource source)
{
    setValues(bpm, downbeatMs);
    m_source = source;
    updateStatus();
}

double SongTempoDialog::bpm() const
{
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
    if (result.steady)
    {
        setValues(result.bpm, result.downbeatMs);
        m_source = ShowFunction::TempoDetected;
    }
    else
    {
        setValues(0, 0);
        m_source = ShowFunction::TempoNone;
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
            return tr("Found in the audio: %1 BPM, the first downbeat at %2 s. "
                      "Inside the song the position, ruler, count-in, click and snap use it.")
                    .arg(QString::number(bpm(), 'f', 2))
                    .arg(QString::number(double(downbeatMs()) / 1000.0, 'f', 2));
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
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const ShowFunction::TempoSource src = dialog.bpm() > 0 ? dialog.source() : ShowFunction::TempoNone;
    const double bpm = (src == ShowFunction::TempoNone) ? 0.0 : dialog.bpm();
    if (src == sf->tempoSource() && qFuzzyCompare(bpm + 1.0, sf->tempoBpm() + 1.0)
        && dialog.downbeatMs() == sf->downbeatMs())
        return false;
    if (beforeChange)
        beforeChange();
    sf->setTempo(bpm, dialog.downbeatMs(), src);
    doc->setModified();
    return true;
}
