/*
  Q Light Controller Plus
  songtempodialog.h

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

#ifndef SONGTEMPODIALOG_H
#define SONGTEMPODIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include <QList>

#include <functional>

#include "showfunction.h"
#include "tempodetect.h"

class AudioItem;
class QDoubleSpinBox;
class QPushButton;
class QLabel;

/** @addtogroup ui_functions
 * @{
 */

/**
 * A song's tempo on the Shows timeline (an audio item's Song Tempo...):
 * the beats per minute and the first downbeat, found in the audio or set
 * by hand -- typed, tapped (Tap), halved or doubled. A value set by hand
 * wins over a later detection.
 */
class SongTempoDialog final : public QDialog
{
    Q_OBJECT

public:
    /** @p path the song's file, @p makeDecoder its decoder (Find in the
     *  Audio), @p showBpm the show's tempo (used where the song has none),
     *  @p playheadMs the playhead from the item's start (-1: not on it) */
    SongTempoDialog(const QString &path, const TempoService::DecoderFactory &makeDecoder,
                    int beatsPerBar, int showBpm, qint64 playheadMs, QWidget *parent = nullptr);

    /** The item's values to start from */
    void setTempo(double bpm, qint32 downbeatMs, ShowFunction::TempoSource source);

    double bpm() const;
    qint32 downbeatMs() const;
    ShowFunction::TempoSource source() const { return m_source; }

    /** A tap at @p ms (the Tap button's clock): from the second tap on, the
     *  tempo of the taps; a pause over two seconds starts again */
    void tap(qint64 ms);

    /** Find the tempo in the audio again (it replaces a tempo set by hand) */
    void detect();

    /** The line saying where the tempo came from */
    QString statusText() const;

    /** Song Tempo... of @p item: the dialog, and on OK the item's tempo,
     *  @p beforeChange called first when something changes (an Undo step).
     *  @p playheadMs is the show's playhead. True: changed. */
    static bool editItem(AudioItem *item, int beatsPerBar, int showBpm, quint32 playheadMs,
                         QWidget *parent, const std::function<void()> &beforeChange);

private slots:
    void slotEdited();
    void slotDetected(const QString &path, const TempoResult &result);

private:
    void setValues(double bpm, qint32 downbeatMs);
    void updateStatus();

    QString m_path;
    TempoService::DecoderFactory m_makeDecoder;
    int m_beatsPerBar;
    int m_showBpm;
    qint64 m_playheadMs;
    ShowFunction::TempoSource m_source = ShowFunction::TempoUnknown;
    bool m_pending = false;
    bool m_unreadable = false;

    QDoubleSpinBox *m_bpmSpin;
    QDoubleSpinBox *m_downbeatSpin;
    QPushButton *m_tapButton;
    QPushButton *m_halfButton;
    QPushButton *m_doubleButton;
    QPushButton *m_hereButton;
    QPushButton *m_detectButton;
    QLabel *m_status;

    QElapsedTimer m_tapClock;
    QList<qint64> m_taps;
};

/** @} */

#endif
