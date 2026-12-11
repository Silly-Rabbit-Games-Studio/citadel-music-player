const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const code = fs.readFileSync('full/src/shared/site-controls.js', 'utf8');

function page({ media = [], buttons = {} } = {}) {
  const window = {};
  const document = {
    title: 'Song - Site',
    querySelectorAll: (s) => (s === 'video,audio' ? media : []),
    querySelector: (s) => buttons[s] || null,
  };
  const context = { window, document, navigator: {}, location: { hostname: 'example.com' } };
  vm.runInNewContext(code, context);
  vm.runInNewContext(code, context); // injecting twice must be harmless
  return window.__citadelSite;
}
const fakeMedia = (o) => ({
  paused: true,
  currentTime: 0,
  duration: 100,
  currentSrc: 'x',
  play: async () => {},
  pause() {
    this.paused = true;
  },
  ...o,
});
const fakeButton = () => ({
  clicks: 0,
  disabled: false,
  getClientRects: () => [1],
  click() {
    this.clicks++;
  },
});

test('controls target the playing media, not hover previews', () => {
  const preview = fakeMedia({ currentSrc: '', duration: NaN });
  const main = fakeMedia({ paused: false, currentTime: 95 });
  const s = page({ media: [preview, main] });
  s.seek(10);
  assert.equal(main.currentTime, 100);
  s.volume(2);
  assert.equal(main.volume, 1);
  s.pause();
  assert.equal(main.paused, true);
});

test('skip presses the site button, or reports none was found', () => {
  const next = fakeButton();
  const s = page({ buttons: { '.ytp-next-button': next } });
  assert.equal(s.skip('next'), true);
  assert.equal(next.clicks, 1);
  assert.equal(s.skip('previous'), false);
});

test('now playing falls back to page title and host', () => {
  assert.deepEqual(
    { ...page().nowPlaying() },
    { title: 'Song - Site', artist: 'example.com', playing: false },
  );
});
