/*
  Q Light Controller Plus - qlcconsole
  webeditor/src/session.js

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

/*
  Session undo for the page: each action is one step. A step keeps the
  file's bytes from before it, so undo is exact whatever the action did
  (even one made through the Show API directly, with no command to invert),
  and an action that throws half way is rolled back whole. Kept in memory
  only, for this session; at most `limit` steps (a show is a few MB).
*/

import { Show } from './show.js';

export class Session
{
    /** @param {Show} show  @param {{limit?: number}} opts */
    constructor(show, { limit = 40 } = {})
    {
        this.show = show;
        this.limit = limit;
        this.undoStack = [];
        this.redoStack = [];
        this.baseline = show.toBytes();
        this.listeners = [];
    }

    onChange(fn)
    {
        this.listeners.push(fn);
    }

    _changed()
    {
        for (const fn of this.listeners)
            fn(this);
    }

    _reopen(bytes)
    {
        this.show = new Show(bytes, this.show.fileName);
    }

    /** Run `fn(show)` as one undoable step; returns its result. A throw
        puts the file back as it was and rethrows. */
    run(label, fn)
    {
        const before = this.show.toBytes();
        try
        {
            const result = fn(this.show);
            if (this.show.isModified() && !sameBytes(this.show.toBytes(), before))
            {
                this.undoStack.push({ label, bytes: before });
                if (this.undoStack.length > this.limit)
                    this.undoStack.shift();
                this.redoStack = [];
            }
            this._changed();
            return result;
        }
        catch (e)
        {
            this._reopen(before);
            this._changed();
            throw e;
        }
    }

    canUndo() { return this.undoStack.length > 0; }
    canRedo() { return this.redoStack.length > 0; }
    undoLabel() { return this.undoStack.length > 0 ? this.undoStack[this.undoStack.length - 1].label : ''; }
    redoLabel() { return this.redoStack.length > 0 ? this.redoStack[this.redoStack.length - 1].label : ''; }

    undo()
    {
        const step = this.undoStack.pop();
        if (step === undefined)
            return false;
        this.redoStack.push({ label: step.label, bytes: this.show.toBytes() });
        this._reopen(step.bytes);
        this._changed();
        return true;
    }

    redo()
    {
        const step = this.redoStack.pop();
        if (step === undefined)
            return false;
        this.undoStack.push({ label: step.label, bytes: this.show.toBytes() });
        this._reopen(step.bytes);
        this._changed();
        return true;
    }

    /** Whether the file differs from what was opened or last saved. */
    isDirty()
    {
        return !sameBytes(this.show.toBytes(), this.baseline);
    }

    /** What is open is now what is on disk. */
    markSaved()
    {
        this.baseline = this.show.toBytes();
        this._changed();
    }
}

function sameBytes(a, b)
{
    if (a === b)
        return true;
    if (a.length !== b.length)
        return false;
    for (let i = 0; i < a.length; i++)
        if (a[i] !== b[i])
            return false;
    return true;
}
