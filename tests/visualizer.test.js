const test = require('node:test');
const assert = require('node:assert/strict');
const { frequencyBars } = require('../full/src/shared/visualizer');
test('maps normalized bar energy', () => {
  const v = frequencyBars(Uint8Array.from([0, 64, 128, 255]), 2);
  assert.equal(v.length, 2);
  assert.ok(v[1] > v[0]);
  assert.ok(v.every((x) => x >= 0 && x <= 1));
});
test('silence is idle', () =>
  assert.deepEqual(frequencyBars(new Uint8Array(32), 8), Array(8).fill(0)));
