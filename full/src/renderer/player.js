const $ = (s) => document.querySelector(s),
  local = $('#local'),
  audio = $('#audio'),
  video = $('#video'),
  tracks = $('#tracks'),
  spectrum = $('#spectrum'),
  bars = [...spectrum.children];
const controller = CitadelMedia.createMediaController();
// One spectrum per media element: the Web Audio API only lets an element be wired
// into an AudioContext once, and closing that context silences the element. Creating
// a new spectrum for every track made every local track after the first play silently.
const visualizers = new Map();
function visualizerFor(element) {
  if (!visualizers.has(element)) {
    const v = CitadelVisualizer.createSpectrum({ audioElement: element, barElements: bars });
    v.setEnabled(vizEnabled);
    if (output.value) v.setSinkId(output.value);
    visualizers.set(element, v);
  }
  return visualizers.get(element);
}
let active = audio,
  visualizer = null,
  repeat = 'off',
  vizEnabled = localStorage.getItem('visualizer') !== 'off';
function isLocal() {
  return local.classList.contains('open');
}
function setMeta(item) {
  $('#trackTitle').textContent = item?.name || 'Local media';
  $('#artist').textContent = item?.kind === 'video' ? 'Local video' : 'Local audio';
}
function rebuild() {
  tracks.replaceChildren();
  controller.snapshot().queue.forEach((item, i) => {
    const row = document.createElement('div'),
      b = document.createElement('button');
    row.className = 'track';
    b.textContent = `${i + 1}. ${item.name}`;
    b.onclick = () => playItem(controller.select(i));
    row.append(b);
    tracks.append(row);
  });
}
async function playItem(item) {
  if (!item) return;
  audio.pause();
  video.pause();
  visualizer?.stop();
  active = item.kind === 'video' ? video : audio;
  audio.hidden = active !== audio;
  video.hidden = active !== video;
  active.src = item.url;
  setMeta(item);
  markActive();
  visualizer = visualizerFor(active);
  // Don't play the website and a local file over each other.
  citadel.control('pause');
  try {
    await active.play();
    visualizer.start();
  } catch (error) {
    if (error?.name !== 'AbortError') $('#artist').textContent = 'Could not play this file';
  }
}
function markActive() {
  const i = controller.snapshot().index;
  [...tracks.children].forEach((x, n) => x.classList.toggle('active', n === i));
}
async function toggleList() {
  local.classList.toggle('open');
  // The website's idle/pulse styles would otherwise hide the real local spectrum.
  if (isLocal()) {
    spectrum.classList.remove('idle', 'fallback');
    if (!active.paused) visualizer?.start();
  } else visualizer?.stop();
  await citadel.control('local-mode', isLocal());
}
async function seek(n) {
  if (isLocal() && Number.isFinite(active.duration))
    active.currentTime = Math.max(0, Math.min(active.duration, active.currentTime + n));
  else citadel.control('seek', n);
}
$('#play').onclick = () =>
  isLocal()
    ? active.src &&
      active.play().then(
        () => visualizer?.start(),
        () => {},
      )
    : citadel.control('play');
$('#pause').onclick = () => {
  if (isLocal()) {
    active.pause();
    visualizer?.stop();
  } else citadel.control('pause');
};
$('#previous').onclick = () =>
  isLocal() ? playItem(controller.previous()) : citadel.control('previous-track');
$('#next').onclick = () =>
  isLocal() ? playItem(controller.next()) : citadel.control('next-track');
$('#minus10').onclick = () => seek(-10);
$('#plus10').onclick = () => seek(10);
$('#shuffle').onclick = (e) => {
  const on = controller.setShuffle(e.target.textContent === 'SHUFFLE');
  e.target.textContent = on ? 'SHUFFLE ON' : 'SHUFFLE';
};
$('#repeat').onclick = (e) => {
  repeat = repeat === 'off' ? 'one' : repeat === 'one' ? 'all' : 'off';
  controller.setRepeatMode(repeat);
  e.target.textContent = `REPEAT ${repeat.toUpperCase()}`;
};
$('#list').onclick = toggleList;
$('#closeList').onclick = toggleList;
$('#back').onclick = () => citadel.control('back');
$('#mini').onclick = async (e) => {
  const on = await citadel.control('mini');
  document.body.classList.toggle('mini', on);
  e.target.textContent = on ? 'RESTORE' : 'MINI';
};
$('#boss').onclick = async (e) =>
  (e.target.textContent = (await citadel.control('boss-mode')) ? 'BOSS ON' : 'BOSS MODE');
$('#viz').onclick = (e) => {
  vizEnabled = !vizEnabled;
  localStorage.setItem('visualizer', vizEnabled ? 'on' : 'off');
  visualizers.forEach((v) => v.setEnabled(vizEnabled));
  if (vizEnabled && isLocal() && !active.paused) visualizer?.start();
  e.target.textContent = vizEnabled ? 'VISUALIZER ON' : 'VISUALIZER OFF';
};
$('#licenses').onclick = () => citadel.openLicenses();
$('#go').onclick = () => navigate($('#siteUrl').value);
$('#siteUrl').onkeydown = (e) => {
  if (e.key === 'Enter') navigate(e.target.value);
};
$('#services').onchange = (e) => {
  if (e.target.value) {
    $('#siteUrl').value = e.target.value;
    navigate(e.target.value);
  }
};
$('#volume').oninput = (e) => {
  audio.volume = video.volume = +e.target.value;
  citadel.control('volume', +e.target.value);
};
async function navigate(value) {
  value = value.trim();
  if (!value) return;
  if (!/^https:\/\//i.test(value)) value = 'https://' + value.replace(/^http:\/\//i, '');
  if (isLocal()) await toggleList();
  const result = await citadel.navigate(value);
  if (!result.ok) alert(result.error);
}
$('#addMedia').onclick = async () => {
  const items = await citadel.chooseLocal();
  if (!items.length) return;
  const wasEmpty = controller.snapshot().queue.length === 0;
  controller.add(items);
  rebuild();
  markActive();
  // Only start playing on the first add; adding more songs must not restart the current one.
  if (wasEmpty || !active.src) await playItem(controller.current());
};
for (const m of [audio, video]) {
  m.onended = () => playItem(controller.next({ ended: true }));
  m.onerror = () => {
    $('#artist').textContent = 'Unsupported file or codec';
    visualizer?.stop();
  };
  m.onpause = () => visualizers.get(m)?.stop();
  m.onplay = () => visualizers.get(m)?.start();
}
citadel.onTrack((meta) => {
  if (!isLocal()) {
    $('#trackTitle').textContent = meta.title || 'Music website';
    $('#artist').textContent = meta.artist || '';
    spectrum.classList.toggle('fallback', Boolean(meta.playing) && vizEnabled);
    spectrum.classList.toggle('idle', !meta.playing || !vizEnabled);
  }
});

// Audio output device. Sending the music to a virtual cable (VB-CABLE, Voicemeeter, ...)
// lets Discord, OBS and other streaming apps pick it up as an input.
const output = $('#output');
async function listOutputs() {
  const saved = localStorage.getItem('outputLabel') || '';
  let devices = [];
  try {
    devices = (await navigator.mediaDevices.enumerateDevices()).filter(
      (d) =>
        d.kind === 'audiooutput' && d.deviceId !== 'default' && d.deviceId !== 'communications',
    );
  } catch {}
  output.replaceChildren(new Option('Default speakers', ''));
  for (const d of devices) output.append(new Option(d.label || 'Audio output', d.deviceId));
  const match = devices.find((d) => d.label && d.label === saved);
  output.value = match ? match.deviceId : '';
  await applyOutput();
}
async function applyOutput() {
  const id = output.value;
  const label = id ? output.selectedOptions[0].textContent : '';
  for (const m of [audio, video]) await m.setSinkId?.(id).catch(() => {});
  for (const v of visualizers.values()) await v.setSinkId(id);
  // Device ids differ per site, so the website side matches the device by its name.
  citadel.control('output', label);
}
output.onchange = () => {
  localStorage.setItem('outputLabel', output.value ? output.selectedOptions[0].textContent : '');
  applyOutput();
};
navigator.mediaDevices?.addEventListener('devicechange', listOutputs);
listOutputs();
