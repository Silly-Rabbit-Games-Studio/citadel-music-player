const $ = (s) => document.querySelector(s),
  local = $('#local'),
  audio = $('#audio'),
  video = $('#video'),
  tracks = $('#tracks'),
  spectrum = $('#spectrum'),
  bars = [...spectrum.children];
const controller = CitadelMedia.createMediaController();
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
  active = item.kind === 'video' ? video : audio;
  audio.hidden = active !== audio;
  video.hidden = active !== video;
  active.src = item.url;
  setMeta(item);
  visualizer?.destroy();
  visualizer = CitadelVisualizer.createSpectrum({ audioElement: active, barElements: bars });
  visualizer.setEnabled(vizEnabled);
  await active.play();
  visualizer.start();
  markActive();
}
function markActive() {
  const i = controller.snapshot().index;
  [...tracks.children].forEach((x, n) => x.classList.toggle('active', n === i));
}
async function toggleList() {
  local.classList.toggle('open');
  await citadel.control('local-mode', isLocal());
}
async function seek(n) {
  if (isLocal() && Number.isFinite(active.duration))
    active.currentTime = Math.max(0, Math.min(active.duration, active.currentTime + n));
  else citadel.control('seek', n);
}
$('#play').onclick = () =>
  isLocal() ? active.play().then(() => visualizer?.start()) : citadel.control('play');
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
  visualizer?.setEnabled(vizEnabled);
  e.target.textContent = vizEnabled ? 'VISUALIZER ON' : 'VISUALIZER OFF';
};
$('#licenses').onclick = () => citadel.openLicenses();
$('#go').onclick = () => navigate($('#siteUrl').value);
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
  if (!/^https:\/\//i.test(value)) value = 'https://' + value;
  const result = await citadel.navigate(value);
  if (!result.ok) alert(result.error);
}
$('#addMedia').onclick = async () => {
  const items = await citadel.chooseLocal();
  controller.add(items);
  rebuild();
  if (items.length) await playItem(controller.current());
};
for (const m of [audio, video]) {
  m.onended = () => playItem(controller.next({ ended: true }));
  m.onerror = () => {
    $('#artist').textContent = 'Unsupported file or codec';
    visualizer?.stop();
  };
  m.onpause = () => visualizer?.stop();
  m.onplay = () => visualizer?.start();
}
citadel.onTrack((meta) => {
  if (!isLocal()) {
    $('#trackTitle').textContent = meta.title || 'Music website';
    $('#artist').textContent = meta.artist || '';
    spectrum.classList.toggle('fallback', Boolean(meta.playing) && vizEnabled);
    spectrum.classList.toggle('idle', !meta.playing || !vizEnabled);
  }
});
