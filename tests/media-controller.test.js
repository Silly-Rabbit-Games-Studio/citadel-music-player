const test = require('node:test');
const assert = require('node:assert/strict');
const { createMediaController } = require('../full/src/shared/media-controller');
const tracks = [
  { id: 'a', name: 'A.mp3', url: 'file:///A.mp3', kind: 'audio' },
  { id: 'b', name: 'B.mp4', url: 'file:///B.mp4', kind: 'video' },
  { id: 'c', name: 'C.flac', url: 'file:///C.flac', kind: 'audio' },
];
test('next and previous wrap only in repeat all', () => {
  const p = createMediaController();
  p.add(tracks);
  p.next();
  p.next();
  assert.equal(p.next(), null);
  p.setRepeatMode('all');
  assert.equal(p.next().id, 'a');
  assert.equal(p.previous().id, 'c');
});
test('repeat one repeats ended item', () => {
  const p = createMediaController();
  p.add(tracks);
  p.setRepeatMode('one');
  assert.equal(p.next({ ended: true }).id, 'a');
});
test('shuffle changes item', () => {
  const p = createMediaController({ random: () => 0.8 });
  p.add(tracks);
  p.setShuffle(true);
  assert.notEqual(p.next().id, 'a');
});
