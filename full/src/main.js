const { app, BrowserWindow, BrowserView, dialog, ipcMain, shell } = require('electron');
const path = require('path');
const { pathToFileURL } = require('url');
let win,
  view,
  normalBounds,
  localMode = false,
  miniMode = false;
const PRODUCT = 'Citadel Music Player',
  PUBLISHER = 'GameForge Collective Studios';
app.setName(PRODUCT);
app.commandLine.appendSwitch('process-per-site');
app.commandLine.appendSwitch('autoplay-policy', 'no-user-gesture-required');
function siteBounds() {
  const [w, h] = win.getContentSize();
  return miniMode
    ? { x: 0, y: 0, width: w, height: Math.max(1, h - 82) }
    : { x: 0, y: 0, width: Math.max(1, w - 320), height: h };
}
function updateView() {
  if (view && win) view.setBounds(localMode ? { x: 0, y: 0, width: 1, height: 1 } : siteBounds());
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
  view = new BrowserView({
    webPreferences: {
      partition: 'persist:gameforge-citadel-music',
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      spellcheck: false,
      backgroundThrottling: true,
    },
  });
  win.setBrowserView(view);
  updateView();
  win.on('resize', updateView);
  const session = view.webContents.session;
  session.setUserAgent(
    session
      .getUserAgent()
      .replace(/\sElectron\/\S+/, '')
      .trim(),
  );
  session.setPermissionRequestHandler((_wc, p, cb) => cb(p === 'media'));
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
              partition: 'persist:gameforge-citadel-music',
              contextIsolation: true,
              nodeIntegration: false,
              sandbox: true,
            },
          },
        }
      : { action: 'deny' },
  );
  setInterval(async () => {
    if (!view || view.webContents.isDestroyed()) return;
    try {
      const meta = await view.webContents.executeJavaScript(
        "(()=>{const m=navigator.mediaSession&&navigator.mediaSession.metadata,e=document.querySelector('video,audio');return{title:m?.title||document.title||'Music website',artist:m?.artist||location.hostname,playing:e?!e.paused:false}})()",
        true,
      );
      win?.webContents.send('track:update', meta);
    } catch {}
  }, 1500);
}
ipcMain.handle('control', async (_e, a, v) => {
  const js = (code) => view.webContents.executeJavaScript(code, true);
  if (a === 'back' && view.webContents.navigationHistory.canGoBack())
    view.webContents.navigationHistory.goBack();
  else if (a === 'play')
    await js(
      "(()=>{const m=document.querySelector('video,audio');if(m){m.muted=false;return m.play()}})()",
    );
  else if (a === 'pause')
    await js("(()=>{const m=document.querySelector('video,audio');if(m)m.pause()})()");
  else if (a === 'next-track')
    view.webContents.sendInputEvent({ type: 'keyDown', keyCode: 'MediaNextTrack' });
  else if (a === 'previous-track')
    view.webContents.sendInputEvent({ type: 'keyDown', keyCode: 'MediaPreviousTrack' });
  else if (a === 'seek')
    await js(
      `(()=>{const m=document.querySelector('video,audio');if(m)m.currentTime=Math.max(0,Math.min(m.duration||Infinity,m.currentTime+${Number(v) || 0}))})()`,
    );
  else if (a === 'volume')
    await js(
      `(()=>{const m=document.querySelector('video,audio');if(m){m.muted=false;m.volume=${Math.max(0, Math.min(1, Number(v) || 0))}}})()`,
    );
  else if (a === 'local-mode') {
    localMode = Boolean(v);
    updateView();
  } else if (a === 'mini') {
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
  } else if (a === 'boss-mode') {
    const enabled = !win.isAlwaysOnTop();
    win.setAlwaysOnTop(enabled, 'floating');
    return enabled;
  }
});
ipcMain.handle('choose-local', async () => {
  const r = await dialog.showOpenDialog(win, {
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
  return r.canceled
    ? []
    : r.filePaths.map((filePath, i) => {
        const ext = path.extname(filePath).toLowerCase();
        return {
          id: `${filePath}-${i}`,
          name: path.basename(filePath),
          url: pathToFileURL(filePath).toString(),
          kind: ['.mp4', '.mkv', '.mov', '.avi', '.webm'].includes(ext) ? 'video' : 'audio',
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
