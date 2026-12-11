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

test('spectrum wires a media element into Web Audio only once', () => {
  const { createSpectrum } = require('../full/src/shared/visualizer');
  let sources = 0;
  const node = { connect() {}, disconnect() {} };
  globalThis.AudioContext = class {
    createMediaElementSource() {
      sources++;
      return node;
    }
    createAnalyser() {
      return { ...node, frequencyBinCount: 8, getByteFrequencyData() {} };
    }
    resume() {}
    close() {}
  };
  try {
    const bars = Array.from({ length: 4 }, () => ({ style: {} }));
    const element = { paused: false };
    const spectrum = createSpectrum({
      audioElement: element,
      barElements: bars,
      requestFrame: () => 0,
      cancelFrame: () => {},
    });
    spectrum.start();
    spectrum.stop();
    spectrum.start();
    assert.equal(sources, 1);
  } finally {
    delete globalThis.AudioContext;
  }
});
