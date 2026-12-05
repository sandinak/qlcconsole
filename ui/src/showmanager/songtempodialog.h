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
class QTreeWidget;

/** @addtogroup ui_functions
 * @{
 */

/**
 * A song's tempo on the Shows timeline (an audio item's Song Tempo...):
 * the beats per minute and the first downbeat, found in the audio or set
 * by hand -- typed, tapped (Tap), halved or doubled. A value set by hand
 * wins over a later detection.
 *
 * Its tempo map (Q400): the tempo points found across the song (where the
 * steady beat starts, and each place the tempo moves), listed with any
 * intro that has no steady beat. Pick a point to type or tap its tempo;
 * Add at Playhead sets a point by hand, Remove takes one away. A point set
 * by hand stays when the song is listened to again.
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

    /** The song's beats in a bar to start from (0: the show's) */
    void setMeter(int beatsPerBar);
    /** Its beats in a bar as chosen (0: the show's) */
    int meter() const;
    /** The clip's left trim (ms of the file skipped), for the line saying a
     *  silent lead-in is skipped */
    void setSourceOffset(quint32 ms) { m_sourceOffset = ms; updateStatus(); }

    /** The item's tempo map to start from (ShowFunction::tempoPoints) */
    void setTempoMap(const QVector<TempoPoint> &points, qint32 steadyFromMs);

    /** The song's tempo at its first downbeat (0: none) */
    double bpm() const;
    qint32 downbeatMs() const;
    /** The tempo map as it stands (empty: the one tempo, bpm()) */
    QVector<TempoPoint> points() const { return m_points; }
    qint32 steadyFromMs() const { return m_steadyFrom; }

    /** Add a point set by hand at @p ms from the song's start, at the tempo
     *  playing there; it becomes the point picked. False: no tempo yet. */
    bool addPoint(qint32 ms);
    /** Remove the point picked (the map's row @p row) */
    void removePoint(int row);
    /** The point the Tempo field edits (-1: none, the one tempo) */
    int currentPoint() const { return m_current; }
    void setCurrentPoint(int index);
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
    /** The map's list again, the picked point selected */
    void refreshMap();
    /** "1:02.350" from ms */
    static QString timeText(qint32 ms);

    QString m_path;
    TempoService::DecoderFactory m_makeDecoder;
    int m_beatsPerBar;
    int m_showBpm;
    qint64 m_playheadMs;
    ShowFunction::TempoSource m_source = ShowFunction::TempoUnknown;
    bool m_pending = false;
    bool m_unreadable = false;
    /** How far the song's beats are from the grid found, ms (-1: not known) */
    double m_gridMs = -1;
    /** Where a count-in before the music starts, ms (-1: none found) */
    qint32 m_countInMs = -1;

    QDoubleSpinBox *m_bpmSpin;
    QDoubleSpinBox *m_downbeatSpin;
    class QComboBox *m_meterCombo;
    quint32 m_sourceOffset = 0;
    QPushButton *m_tapButton;
    QPushButton *m_halfButton;
    QPushButton *m_doubleButton;
    QPushButton *m_hereButton;
    QPushButton *m_detectButton;
    QLabel *m_status;
    QTreeWidget *m_mapList;
    QPushButton *m_addPointButton;
    QPushButton *m_removePointButton;

    QVector<TempoPoint> m_points;
    qint32 m_steadyFrom = 0;
    int m_current = -1;

    QElapsedTimer m_tapClock;
    QList<qint64> m_taps;
};

/** @} */

#endif
