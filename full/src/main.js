const {
  app,
  BrowserWindow,
  WebContentsView,
  dialog,
  ipcMain,
  session: electronSession,
  shell,
} = require('electron');
const path = require('path');
const { pathToFileURL } = require('url');

const PRODUCT = 'Citadel Music Player';
const PUBLISHER = 'GameForge Collective Studios';
const SITE_PARTITION = 'persist:gameforge-citadel-music';
const DECK_WIDTH = 320; // matches .deck width in music.html
const MINI_DECK_HEIGHT = 92; // matches body.mini .deck height in music.html
const VIDEO_EXTENSIONS = ['.mp4', '.mkv', '.mov', '.avi', '.webm'];

let win = null;
let view = null;
let normalBounds = null;
let metadataTimer = null;
let lastMediaFolder = null;
let localMode = false;
let miniMode = false;
let outputLabel = ''; // name of the chosen audio output device ('' = system default)

app.setName(PRODUCT);
app.commandLine.appendSwitch('process-per-site');
app.commandLine.appendSwitch('autoplay-policy', 'no-user-gesture-required');
// Play audio from the app's own process instead of a separate audio-service process, so
// Discord "stream with sound" and OBS Application Audio Capture can pick up the player.
app.commandLine.appendSwitch('disable-features', 'AudioServiceOutOfProcess');

// Picks the media element the site is actually using (sites such as YouTube keep
// extra hover-preview <video> elements around, so the first match is not enough).
const FIND_MEDIA = `const all=[...document.querySelectorAll('video,audio')];
const m=all.find(x=>!x.paused)||all.find(x=>x.currentSrc&&x.duration)||all[0];`;

// Buttons the common music sites use for next/previous. A synthetic media key is
// only used when none of these exist on the page.
const TRACK_BUTTONS = {
  next: [
    'ytmusic-player-bar .next-button',
    '.ytp-next-button',
    '[data-testid="control-button-skip-forward"]',
    '.skipControl__next',
    'button[aria-label^="Next" i]',
    'button[title^="Next" i]',
  ],
  previous: [
    'ytmusic-player-bar .previous-button',
    '.ytp-prev-button',
    '[data-testid="control-button-skip-back"]',
    '.skipControl__previous',
    'button[aria-label^="Previous" i]',
    'button[title^="Previous" i]',
  ],
};

// Routes every media element on the site to the output device with this name.
function sinkJs(label) {
  return `(async()=>{const want=${JSON.stringify(label)};let id='';if(want){const d=(await navigator.mediaDevices.enumerateDevices()).find(x=>x.kind==='audiooutput'&&x.label===want);if(!d)return;id=d.deviceId}for(const m of document.querySelectorAll('video,audio'))if(m.setSinkId&&m.sinkId!==id)await m.setSinkId(id).catch(()=>{})})()`;
}

// Device names (needed to match the chosen output) and output switching are only
// available when these permission checks pass.
function allowAudioDeviceChecks(ses) {
  ses.setPermissionCheckHandler((_wc, permission) =>
    ['media', 'speaker-selection'].includes(permission),
  );
}

function siteBounds() {
  const [w, h] = win.getContentSize();
  return miniMode
    ? { x: 0, y: 0, width: w, height: Math.max(1, h - MINI_DECK_HEIGHT) }
    : { x: 0, y: 0, width: Math.max(1, w - DECK_WIDTH), height: h };
}

function updateView() {
  if (!view || !win || win.isDestroyed()) return;
  view.setVisible(!localMode);
  view.setBounds(siteBounds());
}

function siteJs(code) {
  if (!view || view.webContents.isDestroyed()) return Promise.resolve();
  return view.webContents.executeJavaScript(code, true);
}

async function skipTrack(direction) {
  const selectors = JSON.stringify(TRACK_BUTTONS[direction]);
  const clicked = await siteJs(
    `(()=>{for(const s of ${selectors}){const b=document.querySelector(s);if(b&&!b.disabled&&b.offsetParent!==null){b.click();return true}}return false})()`,
  ).catch(() => false);
  if (clicked) return;
  const keyCode = direction === 'next' ? 'MediaNextTrack' : 'MediaPreviousTrack';
  view.webContents.sendInputEvent({ type: 'keyDown', keyCode });
  view.webContents.sendInputEvent({ type: 'keyUp', keyCode });
}

function create() {
  win = new BrowserWindow({
    width: 1180,
    height: 780,
    minWidth: 600,
    minHeight: 440,
    show: false,
    title: PRODUCT,
    backgroundColor: '#080d12',
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
    },
  });
  win.removeMenu();
  win.once('ready-to-show', () => win.show());
  win.loadFile(path.join(__dirname, 'renderer', 'music.html'));

  // WebContentsView replaces the deprecated BrowserView API.
  view = new WebContentsView({
    webPreferences: {
      partition: SITE_PARTITION,
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      spellcheck: false,
      backgroundThrottling: true,
    },
  });
  view.setBackgroundColor('#080d12');
  win.contentView.addChildView(view);
  updateView();
  for (const event of [
    'resize',
    'maximize',
    'unmaximize',
    'enter-full-screen',
    'leave-full-screen',
  ])
    win.on(event, updateView);

  const session = view.webContents.session;
  session.setUserAgent(
    session
      .getUserAgent()
      .replace(/\sElectron\/\S+/, '')
      .trim(),
  );
  // Only camera/microphone requests are granted (e.g. for sites with voice search).
  session.setPermissionRequestHandler((_wc, permission, cb) =>
    cb(permission === 'media' || permission === 'speaker-selection'),
  );
  allowAudioDeviceChecks(session);
  allowAudioDeviceChecks(electronSession.defaultSession);
  // Re-apply the chosen output after every page load.
  view.webContents.on('did-finish-load', () => {
    if (outputLabel) siteJs(sinkJs(outputLabel)).catch(() => {});
  });
  view.webContents.loadURL('https://music.youtube.com');
  view.webContents.setWindowOpenHandler(({ url }) =>
    url.startsWith('https://')
      ? {
          action: 'allow',
          overrideBrowserWindowOptions: {
            width: 700,
            height: 760,
            parent: win,
            autoHideMenuBar: true,
            title: PRODUCT,
            webPreferences: {
              partition: SITE_PARTITION,
              contextIsolation: true,
              nodeIntegration: false,
              sandbox: true,
            },
          },
        }
      : { action: 'deny' },
  );

  metadataTimer = setInterval(async () => {
    if (!win || win.isDestroyed() || !view || view.webContents.isDestroyed()) return;
    try {
      const meta = await siteJs(
        `(()=>{${FIND_MEDIA}const md=navigator.mediaSession&&navigator.mediaSession.metadata;return{title:md?.title||document.title||'Music website',artist:md?.artist||location.hostname,playing:m?!m.paused:false}})()`,
      );
      if (win && !win.isDestroyed()) win.webContents.send('track:update', meta);
      // Sites swap media elements between tracks, so keep the chosen output applied.
      if (outputLabel) await siteJs(sinkJs(outputLabel));
    } catch {}
  }, 1500);

  win.on('closed', () => {
    clearInterval(metadataTimer);
    metadataTimer = null;
    if (view && !view.webContents.isDestroyed()) view.webContents.close();
    view = null;
    win = null;
  });
}

ipcMain.handle('control', async (_e, action, value) => {
  if (!win || !view) return;
  switch (action) {
    case 'back':
      if (view.webContents.navigationHistory.canGoBack())
        view.webContents.navigationHistory.goBack();
      return;
    case 'play':
      await siteJs(`(()=>{${FIND_MEDIA}if(m){m.muted=false;return m.play().catch(()=>{})}})()`);
      return;
    case 'pause':
      await siteJs(`(()=>{${FIND_MEDIA}if(m)m.pause()})()`);
      return;
    case 'next-track':
      await skipTrack('next');
      return;
    case 'previous-track':
      await skipTrack('previous');
      return;
    case 'seek': {
      const seconds = Number(value) || 0;
      await siteJs(
        `(()=>{${FIND_MEDIA}if(m)m.currentTime=Math.max(0,Math.min(m.duration||Infinity,m.currentTime+${seconds}))})()`,
      );
      return;
    }
    case 'volume': {
      const volume = Math.max(0, Math.min(1, Number(value) || 0));
      await siteJs(`(()=>{${FIND_MEDIA}if(m){m.muted=false;m.volume=${volume}}})()`);
      return;
    }
    case 'output':
      outputLabel = typeof value === 'string' ? value : '';
      await siteJs(sinkJs(outputLabel)).catch(() => {});
      return;
    case 'local-mode':
      localMode = Boolean(value);
      updateView();
      return localMode;
    case 'mini':
      if (!miniMode) {
        normalBounds = win.getBounds();
        miniMode = true;
        win.setBounds({ x: normalBounds.x, y: normalBounds.y, width: 640, height: 440 });
      } else {
        miniMode = false;
        if (normalBounds) win.setBounds(normalBounds);
      }
      updateView();
      return miniMode;
    case 'boss-mode': {
      const enabled = !win.isAlwaysOnTop();
      win.setAlwaysOnTop(enabled, 'floating');
      return enabled;
    }
  }
});

ipcMain.handle('choose-local', async () => {
  const result = await dialog.showOpenDialog(win, {
    // Electron 43+ opens in Downloads by default, so remember the last folder used.
    ...(lastMediaFolder ? { defaultPath: lastMediaFolder } : {}),
    properties: ['openFile', 'multiSelections'],
    filters: [
      {
        name: 'Media',
        extensions: [
          'mp3',
          'wav',
          'ogg',
          'm4a',
          'aac',
          'flac',
          'opus',
          'webm',
          'mp4',
          'mkv',
          'mov',
          'avi',
        ],
      },
    ],
  });
  if (result.canceled || !result.filePaths.length) return [];
  lastMediaFolder = path.dirname(result.filePaths[0]);
  return result.filePaths.map((filePath) => {
    const ext = path.extname(filePath).toLowerCase();
    return {
      // The file path is the id, so adding the same file twice does not duplicate it.
      id: filePath,
      name: path.basename(filePath),
      url: pathToFileURL(filePath).toString(),
      kind: VIDEO_EXTENSIONS.includes(ext) ? 'video' : 'audio',
    };
  });
});

ipcMain.handle('navigate', async (_e, value) => {
  try {
    const url = new URL(value);
    if (url.protocol !== 'https:') throw new Error('Only secure HTTPS websites can be opened.');
    await view.webContents.loadURL(url.toString());
    return { ok: true };
  } catch (error) {
    return { ok: false, error: error.message };
  }
});

ipcMain.handle('open-licenses', () =>
  shell.openPath(path.join(__dirname, '..', 'legal', 'ABOUT-LICENSES.html')),
);
ipcMain.handle('about', () => ({
  product: PRODUCT,
  publisher: PUBLISHER,
  version: app.getVersion(),
}));

app.whenReady().then(create);
app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
