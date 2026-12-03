/*
  Q Light Controller Plus - Unit test
  webeditor_test.h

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

#ifndef WEBEDITOR_TEST_H
#define WEBEDITOR_TEST_H

#include <QObject>
#include <QString>
#include <QTemporaryDir>

class Doc;

/* The web editor's contract with the app (docs/design/WEB_EDITOR.md): the
   page's own code, run headless under node, edits a show; the engine opens
   the result, and the edits mean what they said while nothing else moved.
   Needs node 20 or later: missing, the test fails and says how to get it. */
class WebEditor_Test final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    /** The page's I/O layer, library pack and tools: webeditor/test under
     *  node --test (every sample show round-trips byte for byte). */
    void nodeUnitTests();

    /** apply-edits.mjs on a sample show, opened by the engine as the app
     *  opens a show, saved and opened again; every byte outside the edited
     *  elements is the input's. A row with no fixture library on this
     *  computer opens the new fixture from the show's embedded copy. */
    void editsTakeAndNothingElseMoves_data();
    void editsTakeAndNothingElseMoves();

    /** The Patch and Groups pages' own actions (patch.add, patch.readdress,
     *  group.create, group.addMember, group.moveMember, patch.remove ...)
     *  through apply-edits: the engine opens the result and finds the new
     *  fixture, its group with its folder, and the members in order. */
    void patchAndGroupsThroughThePage_data();
    void patchAndGroupsThroughThePage();

    /** Phases 4-5: a cue with a layer (group x colour, dimmer and pan/tilt
     *  palettes), a typed-number cue, a new cue list and four new palettes
     *  (colour with extra emitters, dimmer, pan/tilt, aim at a stage point)
     *  made by the page's own code load in the engine and mean what they
     *  said; EditedBy="web" is set; nothing the edits did not name moved;
     *  no Collection or Chaser is written; the engine saves it and opens it
     *  again. (The bake on open is not part of this branch.) */
    void cuesAndPalettesLoadInTheEngine();

private:
    QString runNode(const QStringList &args, int *exitCode, int timeoutMs = 180000) const;
    Doc *newDoc(bool library);
    bool open(Doc *doc, const QString &path);

    QString m_node;
    QString m_root;
    QTemporaryDir m_tmp;
};

#endif
