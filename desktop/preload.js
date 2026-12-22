'use strict';
/* Bridge between the page and the desktop shell. Only these functions are exposed. */
const { contextBridge, ipcRenderer } = require('electron');
const inv = (ch, ...a) => ipcRenderer.invoke(ch, ...a);

contextBridge.exposeInMainWorld('wdmDesktop', {
  platform: process.platform,
  info: () => inv('app:info'),
  // database
  open: () => inv('db:open'),
  commit: ops => inv('db:commit', ops),
  fileWrite: (id, name, bytes) => inv('file:write', id, name, bytes),
  fileRead: id => inv('file:read', id),
  fileDelete: ids => inv('file:delete', ids),
  fileClear: () => inv('file:clear'),
  fileOpen: id => inv('file:open', id),
  fileReveal: id => inv('file:reveal', id),
  // users (the password is checked in the main process)
  authLogin: (user, pw) => inv('auth:login', user, pw),
  authRecover: (key, user) => inv('auth:recover', key, user),
  authLogout: () => inv('auth:logout'),
  authSession: () => inv('auth:session'),
  // data folder & backups
  openDataFolder: () => inv('data:open-folder'),
  openBackupsFolder: () => inv('data:open-backups'),
  stats: () => inv('data:stats'),
  backupNow: tag => inv('data:backup-now', tag),
  listBackups: () => inv('data:list-backups'),
  restoreAuto: name => inv('data:restore-auto', name),
  backupToFolder: () => inv('data:backup-folder'),
  readBackupFolder: () => inv('data:read-backup-folder'),
  importFiles: (dir, ids) => inv('data:import-files', dir, ids),
  orphans: () => inv('data:orphans'),
  cleanOrphans: () => inv('data:clean-orphans'),
  changeFolder: () => inv('data:change-folder'),
  // files & printing
  saveBegin: name => inv('save:begin', name),
  saveChunk: (id, bytes) => inv('save:chunk', id, bytes),
  saveEnd: (id, ok) => inv('save:end', id, ok),
  pdf: name => inv('dlg:pdf', name),
  showFile: p => inv('app:show-file', p),
  openPath: p => inv('app:open-path', p),
  // window
  setLang: l => ipcRenderer.send('app:lang', l),
  setTheme: c => ipcRenderer.send('win:theme', c),
  zoom: d => ipcRenderer.send('win:zoom', d),
  fullscreen: () => ipcRenderer.send('win:fullscreen'),
  edit: cmd => ipcRenderer.send('win:edit', cmd),
  quit: () => ipcRenderer.send('app:quit')
});
