// Lengths follow the Units setting, feet and inches by default.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { formatLength, parseLength, preferredUnit } from '../src/units.js';

test('the default unit is feet and inches', () => {
    assert.equal(preferredUnit(), 'ft-in');       // no localStorage under node
    assert.equal(formatLength(1676.4), `5' 6"`);
    assert.equal(formatLength(304.8), `1'`);
    assert.equal(formatLength(152.4), '6"');
});

const near = (a, b) => assert.ok(a !== null && Math.abs(a - b) < 1e-6, `${a} is not ${b}`);

test('every unit formats and parses back', () => {
    assert.equal(formatLength(1700, 'm'), '1.7 m');
    assert.equal(formatLength(1700, 'cm'), '170 cm');
    assert.equal(formatLength(1700, 'mm'), '1700 mm');
    near(parseLength(`5' 6"`), 1676.4);
    near(parseLength(`5'6"`), 1676.4);
    near(parseLength('66"'), 1676.4);
    near(parseLength('1.7 m'), 1700);
    near(parseLength('170 cm'), 1700);
    near(parseLength('2', 'm'), 2000);
    assert.equal(parseLength('nonsense'), null);
});
