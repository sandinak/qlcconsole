/*
  Q Light Controller Plus
  betweenframes.h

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

#ifndef BETWEENFRAMES_H
#define BETWEENFRAMES_H

#include <QtGlobal>

class InputOutputMap;
class Doc;

/** \addtogroup engine Engine
 * @{
 */

/**
 * While one lives, no output frame is worked out.
 *
 * A frame (MasterTimer, its own thread) reads the show as it stands: which
 * looks, lights and groups there are, what a look sets, who is in a group,
 * where a light hangs. All of it is edited live on the Doc's thread. An edit
 * that takes something apart while a frame reads it (a map given another
 * entry, a list of values replaced, a look deleted) goes inside one of these:
 * it waits for the frame under way, a few milliseconds at most, and the next
 * one waits for the edit.
 *
 * Kept short: the change itself, never a signal (done() before it), a file or
 * a device. Taken before any other lock, since a frame takes the others while
 * it holds this one. It nests, and does nothing without a Doc (a look not yet
 * in a show, a show being taken down).
 */
class BetweenFrames final
{
    Q_DISABLE_COPY(BetweenFrames)

public:
    explicit BetweenFrames(const Doc *doc);
    ~BetweenFrames() { done(); }

    /** Let the frames go on, before the end of the scope. */
    void done();

private:
    InputOutputMap *m_held;
};

/** @} */

#endif
