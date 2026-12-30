/*
  Q Light Controller Plus - qlcconsole
  footerbar_test.h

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

#ifndef FOOTERBAR_TEST_H
#define FOOTERBAR_TEST_H

#include <QObject>

/* The footer's message (bench 2026-11-27: two messages drawn on top of
   each other, a message under a chip's words). */
class FooterBar_Test final : public QObject
{
    Q_OBJECT

private slots:
    /** Two messages one after the other: one label, the second's text. */
    void twoMessagesShowOneAtATime();
    /** The message stops short of the permanent chips and is drawn under none. */
    void theMessageIsNeverUnderAPermanentChip();
    /** A left-hand chip shown again while a message stands stays under the
     *  message's own label (it is not drawn over the words). */
    void aChipShownDuringAMessageIsNotDrawnOverIt();
    /** A permanent chip shown while a message stands (Edit Live on going to
     *  Operate) is not covered: the message stops short of it, and a click
     *  on it reaches it. */
    void aPermanentChipShownDuringAMessageTakesItsClick();
    /** A long message is cut short with an ellipsis, the whole in its tooltip. */
    void aLongMessageIsElided();
    /** A press refused ("... Lanterns is not a Show Tree cue's layer") stays
     *  in full beside the messages after it, past its own seconds. */
    void aProblemStaysBesideLaterMessages();
    /** It folds into "⚠ 1" when its time is up, which stays until it is
     *  seen; × is seeing it. */
    void aProblemFoldsAndIsCountedUntilSeen();
    /** What it asked for is done ("STOP held. Press it again.", and the stop
     *  made): it goes, unread, and is not counted; the others stay. */
    void aProblemAnsweredGoesByItself();
    /** The same problem again is one, counted; a newer one takes its place
     *  and the first is still counted. */
    void repeatsAreCountedAndANewerProblemKeepsTheFirst();
    /** One with a button that puts it right ("Turn Off"): whole however long
     *  the words, before the ×, gone with the problem, and never the next's. */
    void aProblemsButtonPutsItRight();
    /** One on the line above the tabs is counted once it leaves it. */
    void aProblemShownElsewhereIsCountedOnceItIsNot();
    /** A menu's hint is no message, and leaving the menu takes no message away. */
    void aMenuHintIsNotAMessage();
    /** Every message is kept, newest last, with a time; not without end. */
    void messagesAreKept();
};

#endif
