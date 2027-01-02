/*
  Q Light Controller Plus
  hazardinputtap.h

  Copyright (C) Branson Matheson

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

#ifndef HAZARDINPUTTAP_H
#define HAZARDINPUTTAP_H

#include <QMutex>
#include <QObject>

class InputPatch;

/**
 * An input patch's ear on its plugin's inputReadAtOnce(), which comes on the
 * device's own thread. That thread may be in the middle of a call as the
 * main thread closes or deletes the patch, and a disconnect does not wait
 * for it: so the call lands here, on an object that outlives the patch (it
 * is its plugin's child), and is passed on under a lock. After setPatch(null)
 * returns, nothing reaches the patch.
 */
class HazardInputTap final : public QObject
{
    Q_OBJECT

public:
    /** One on @p plugin with no patch: one a patch has left (a board
     *  unplugged and back never adds another), else a new one. */
    static HazardInputTap *on(QObject *plugin);

    /** Main thread */
    void setPatch(InputPatch *patch);

public slots:
    void slotInputReadAtOnce(quint32 input, quint32 channel, uchar value);

private:
    explicit HazardInputTap(QObject *plugin);

    QMutex m_mutex;
    InputPatch *m_patch = nullptr;
};

#endif
