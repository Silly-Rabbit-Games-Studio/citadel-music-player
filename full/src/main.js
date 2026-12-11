const {
  app,
  BrowserWindow,
  WebContentsView,
  dialog,
  ipcMain,
  session: electronSession,
  shell,
} = require('electron');
const fs = require('fs');
const path = require('path');
const { pathToFileURL } = require('url');

const PRODUCT = 'Silly Rabbit Music Player';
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
// Keep settings and website sign-ins from builds released under the old name.
{
  const appData = app.getPath('appData');
  const legacy = ['Citadel Music Player', 'citadel-music-player']
    .map((name) => path.join(appData, name))
    .find((dir) => fs.existsSync(dir));
  app.setPath('userData', legacy || path.join(appData, PRODUCT));
}
app.commandLine.appendSwitch('process-per-site');
app.commandLine.appendSwitch('autoplay-policy', 'no-user-gesture-required');
// Play audio from the app's own process instead of a separate audio-service process, so
// Discord "stream with sound" and OBS Application Audio Capture can pick up the player.
app.commandLine.appendSwitch('disable-features', 'AudioServiceOutOfProcess');

// Website controls shared with the Lite edition (see shared/site-controls.js).
const SITE_WORLD_ID = 1999;
const SITE_CONTROLS = fs.readFileSync(path.join(__dirname, 'shared', 'site-controls.js'), 'utf8');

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

// Runs a window.__citadelSite command in the website, e.g. site('seek', 10).
function site(command, ...args) {
  if (!view || view.webContents.isDestroyed()) return Promise.resolve();
  const call = `window.__citadelSite.${command}(${args.map((a) => JSON.stringify(a)).join(',')})`;
  // An isolated world shares the page's DOM but not its JavaScript, so the site can't
  // tamper with these helpers.
  return view.webContents.executeJavaScriptInIsolatedWorld(
    SITE_WORLD_ID,
    [{ code: `${SITE_CONTROLS}\n;${call}` }],
    true,
  );
}

async function skipTrack(direction) {
  if (await site('skip', direction).catch(() => false)) return;
  // No known button on this page: fall back to a full media-key press.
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
    if (outputLabel) site('output', outputLabel).catch(() => {});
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
      const meta = await site('nowPlaying');
      if (win && !win.isDestroyed()) win.webContents.send('track:update', meta);
      // Sites swap media elements between tracks, so keep the chosen output applied.
      if (outputLabel) await site('output', outputLabel);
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
      await site('play');
      return;
    case 'pause':
      await site('pause');
      return;
    case 'next-track':
      await skipTrack('next');
      return;
    case 'previous-track':
      await skipTrack('previous');
      return;
    case 'seek':
      await site('seek', Number(value) || 0);
      return;
    case 'volume':
      await site('volume', Number(value) || 0);
      return;
    case 'output':
      outputLabel = typeof value === 'string' ? value : '';
      await site('output', outputLabel).catch(() => {});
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
