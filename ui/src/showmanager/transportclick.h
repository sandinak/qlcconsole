/*
  Q Light Controller Plus
  transportclick.h

  The Shows timeline transport's click (count-in and metronome,
  docs/design/TIMELINE_TRANSPORT.md): two short generated tones, the high
  one for the first beat of a bar.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#ifndef TRANSPORTCLICK_H
#define TRANSPORTCLICK_H

#include <QObject>
#include <QPointer>

class QSoundEffect;
class QTemporaryDir;

/** @addtogroup ui_shows
 * @{
 */

class TransportClick final : public QObject
{
    Q_OBJECT

public:
    explicit TransportClick(QObject *parent = nullptr);
    ~TransportClick();

    /** One click; @p accent for the first beat of a bar. */
    void click(bool accent);

    /** Clicks so far (and accented ones): what the tests read, since the
     *  offscreen test platform opens no sound device. */
    int count() const { return m_count; }
    int accents() const { return m_accents; }

    /** False on the offscreen platform (tests): counted, not played. */
    bool audible() const;

signals:
    /** Every click, for the position display's flash. */
    void clicked(bool accent);

private:
    /** Write the two tones and load them, the first time a click sounds. */
    void ensureSounds();

    int m_count = 0;
    int m_accents = 0;
    bool m_tried = false;
    QTemporaryDir *m_dir = nullptr;
    QSoundEffect *m_high = nullptr;
    QSoundEffect *m_low = nullptr;
};

/** @} */

#endif
