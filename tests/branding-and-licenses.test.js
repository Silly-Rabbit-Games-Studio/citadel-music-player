const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const read = (p) => fs.readFileSync(p, 'utf8');
test('both editions use approved identity', () => {
  const files = [
    'full/package.json',
    'full/src/main.js',
    'full/src/renderer/music.html',
    'lite/Program.cs',
    'README.md',
  ]
    .map(read)
    .join('\n');
  assert.match(files, /Silly Rabbit Music Player/);
  assert.match(files, /GameForge Collective Studios/);
  assert.doesNotMatch(files, /Northern Realms Studios/i);
  assert.doesNotMatch(files, /Citadel of Tainted Conquerors Studios/i);
});
test('required licenses exist', () => {
  for (const p of [
    'LICENSE.md',
    'THIRD-PARTY-NOTICES.md',
    'full/legal/LICENSE.electron.txt',
    'full/legal/LICENSES.chromium.html',
    'lite/legal/LICENSE.webview2.txt',
    'lite/legal/NOTICE.webview2.txt',
  ])
    assert.equal(fs.existsSync(p), true, p);
});
test('service notice covers ownership and DRM', () => {
  const n = read('THIRD-PARTY-NOTICES.md');
  assert.match(n, /not owned.*GameForge Collective Studios/is);
  assert.match(n, /does not bypass DRM/i);
});
