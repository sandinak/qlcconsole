/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/history.js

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


/* Undo for the session: before every action the show's bytes are kept; an
   undo opens them again as the show. An action that throws (or any step of
   it) leaves the show as it was. Redo goes the other way. */

import { Show } from './show.js';

const same = (a, b) => a === b || (a.length === b.length && a.every((v, i) => v === b[i]));

export class History
{
    /** @param {Show} show  @param {number} limit  how many steps back are kept */
    constructor(show, limit = 30)
    {
        this.show = show;
        this.limit = limit;
        this.undoStack = [];
        this.redoStack = [];
        this.saved = show.toBytes();     // what is on disk (opened, or saved last)
    }

    get canUndo() { return this.undoStack.length > 0; }
    get canRedo() { return this.redoStack.length > 0; }
    get undoLabel() { return this.canUndo ? this.undoStack[this.undoStack.length - 1].label : ''; }
    get redoLabel() { return this.canRedo ? this.redoStack[this.redoStack.length - 1].label : ''; }

    _open(bytes)
    {
        return new Show(bytes, this.show.fileName);
    }

    /** Run an action on the show as one undoable step. @returns what it returns. */
    run(label, fn)
    {
        const before = this.show.toBytes();
        let result;
        try
        {
            result = fn(this.show);
        }
        catch (e)
        {
            // Back to how it was, whatever part of the action got done.
            if (!same(this.show.toBytes(), before))
                this.show = this._open(before);
            throw e;
        }
        if (same(this.show.toBytes(), before))
            return result;                // it changed nothing: no step
        this.undoStack.push({ label, bytes: before });
        if (this.undoStack.length > this.limit)
            this.undoStack.shift();
        this.redoStack = [];
        return result;
    }

    undo()
    {
        const step = this.undoStack.pop();
        if (step === undefined)
            return null;
        this.redoStack.push({ label: step.label, bytes: this.show.toBytes() });
        this.show = this._open(step.bytes);
        return step.label;
    }

    redo()
    {
        const step = this.redoStack.pop();
        if (step === undefined)
            return null;
        this.undoStack.push({ label: step.label, bytes: this.show.toBytes() });
        this.show = this._open(step.bytes);
        return step.label;
    }

    /** True when the show differs from what is on disk. */
    isModified()
    {
        return !same(this.show.toBytes(), this.saved);
    }

    /** The file was written: what is open is now what is on disk. */
    markSaved()
    {
        this.saved = this.show.toBytes();
    }
}
