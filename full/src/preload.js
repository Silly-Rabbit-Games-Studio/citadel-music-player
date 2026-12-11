const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('citadel', {
  control: (action, value) => ipcRenderer.invoke('control', action, value),
  chooseLocal: () => ipcRenderer.invoke('choose-local'),
  navigate: (url) => ipcRenderer.invoke('navigate', url),
  openLicenses: () => ipcRenderer.invoke('open-licenses'),
  about: () => ipcRenderer.invoke('about'),
  onTrack: (callback) => {
    const listener = (_e, value) => callback(value);
    ipcRenderer.on('track:update', listener);
    return () => ipcRenderer.removeListener('track:update', listener);
  },
});
