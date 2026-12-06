'use strict';
/* =====================================================================
   Well Data Manager — desktop shell (Electron main process).
   The user interface is the same Well_Data_Manager.html used in the
   browser; here its data is stored in a database folder on disk.
   ===================================================================== */
const { app, BrowserWindow, ipcMain, dialog, shell, Menu, session, screen } = require('electron');
const path = require('path');
const fs = require('fs');
const { FileStore, exists } = require('./store');

const APP_NAME = 'Well Data Manager';
app.setName(APP_NAME);
if (process.platform === 'win32') app.setAppUserModelId('com.welldatamanager.desktop');

/* ---------------- small bilingual text table for native dialogs ---------------- */
const TXT = {
  en: {
    exit: 'Exit', openAnyway: 'Open anyway', cancel: 'Cancel', ok: 'OK',
    lockTitle: 'Database already open',
    lockMsg: 'This database is open on another computer.',
    lockDetail: (j) => `Computer: ${j.host}\nUser: ${j.user || '-'}\n\nOpening the same database on two computers at the same time can overwrite changes. Close the program on the other computer first.`,
    openErrTitle: 'Cannot open the database',
    openErrMsg: (d) => `The data folder could not be opened:\n${d}`,
    useDefault: 'Use the default folder', choose: 'Choose another folder…',
    chooseData: 'Choose the data folder', save: 'Save', chooseBackup: 'Choose where to save the backup',
    chooseRestore: 'Choose a backup folder (or its database.json)',
    moveTitle: 'Change data location',
    moveMsg: 'Copy your current data to the new folder?',
    moveDetail: 'Your data (database, images and backups) will be copied to the new folder and used from now on. The old folder is kept as it is.',
    copyData: 'Copy my data there', startEmpty: 'Start an empty database there',
    existsMsg: 'This folder already contains a Well Data Manager database. Open it?', openIt: 'Open it'
  },
  ar: {
    exit: 'خروج', openAnyway: 'فتح على أي حال', cancel: 'إلغاء', ok: 'موافق',
    lockTitle: 'قاعدة البيانات مفتوحة',
    lockMsg: 'قاعدة البيانات هذه مفتوحة على حاسبة أخرى.',
    lockDetail: (j) => `الحاسبة: ${j.host}\nالمستخدم: ${j.user || '-'}\n\nفتح نفس قاعدة البيانات على حاسبتين بنفس الوقت قد يؤدي إلى فقدان التعديلات. أغلق البرنامج على الحاسبة الأخرى أولاً.`,
    openErrTitle: 'تعذر فتح قاعدة البيانات',
    openErrMsg: (d) => `تعذر فتح مجلد البيانات:\n${d}`,
    useDefault: 'استخدام المجلد الافتراضي', choose: 'اختيار مجلد آخر…',
    chooseData: 'اختر مجلد البيانات', save: 'حفظ', chooseBackup: 'اختر مكان حفظ النسخة الاحتياطية',
    chooseRestore: 'اختر مجلد النسخة الاحتياطية (أو ملف database.json)',
    moveTitle: 'تغيير مكان البيانات',
    moveMsg: 'نسخ بياناتك الحالية إلى المجلد الجديد؟',
    moveDetail: 'سيتم نسخ بياناتك (قاعدة البيانات والصور والنسخ الاحتياطية) إلى المجلد الجديد واستخدامه من الآن. المجلد القديم يبقى كما هو.',
    copyData: 'نسخ بياناتي إلى هناك', startEmpty: 'بدء قاعدة بيانات فارغة هناك',
    existsMsg: 'هذا المجلد يحتوي قاعدة بيانات للبرنامج. هل تريد فتحها؟', openIt: 'فتحها'
  }
};
const T = () => TXT[cfg.lang === 'ar' ? 'ar' : 'en'];

/* ---------------- config (window size, data folder, language) ---------------- */
const cfgFile = () => path.join(app.getPath('userData'), 'config.json');
let cfg = {};
function loadCfg() { try { cfg = JSON.parse(fs.readFileSync(cfgFile(), 'utf8')) || {}; } catch (e) { cfg = {}; } }
function saveCfg() {
  try { fs.mkdirSync(path.dirname(cfgFile()), { recursive: true }); fs.writeFileSync(cfgFile(), JSON.stringify(cfg, null, 2)); } catch (e) { console.error(e); }
}
const defaultDataDir = () => path.join(app.getPath('documents'), APP_NAME);
const dataDir = () => process.env.WDM_DATA_DIR || cfg.dataDir || defaultDataDir();

let win = null;
let store = null;
let backupTimer = null;

/* ---------------- single instance ---------------- */
if (!app.requestSingleInstanceLock()) {
  app.quit();
} else {
  app.on('second-instance', () => {
    if (!win) return;
    if (win.isMinimized()) win.restore();
    win.show(); win.focus();
  });
  app.whenReady().then(start);
}

function rendererFile() {
  const packaged = path.join(__dirname, 'renderer', 'index.html');
  if (exists(packaged)) return packaged;
  return path.join(__dirname, '..', 'Well_Data_Manager.html');
}

function visibleBounds(b) {
  if (!b || !Number.isFinite(b.x) || !Number.isFinite(b.y)) return null;
  const ok = screen.getAllDisplays().some(d => {
    const a = d.workArea;
    return b.x + 120 > a.x && b.x < a.x + a.width - 120 && b.y >= a.y - 10 && b.y < a.y + a.height - 80;
  });
  return ok ? b : null;
}

function createWindow() {
  const wa = screen.getPrimaryDisplay().workAreaSize;
  const vb = visibleBounds(cfg.bounds);
  const b = vb || { width: Math.min(1480, wa.width), height: Math.min(920, wa.height) };
  const dark = cfg.theme !== 'light';
  win = new BrowserWindow({
    x: vb ? b.x : undefined, y: vb ? b.y : undefined,
    width: b.width || 1400, height: b.height || 900,
    minWidth: 980, minHeight: 620,
    show: false,
    title: APP_NAME,
    backgroundColor: dark ? '#13171c' : '#f2f4f7',
    icon: path.join(__dirname, 'assets', 'icon.png'),
    titleBarStyle: 'hidden',
    titleBarOverlay: process.platform === 'darwin' ? true : { color: dark ? '#0a0d11' : '#17212c', symbolColor: '#c5ced8', height: 36 },
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      spellcheck: false,
      backgroundThrottling: false
    }
  });
  if (cfg.maximized || !vb) win.maximize();

  const appUrl = require('url').pathToFileURL(rendererFile()).href;
  win.webContents.on('will-navigate', (e, url) => { if (url.split('#')[0] !== appUrl) e.preventDefault(); });
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:/i.test(url)) shell.openExternal(url);
    return { action: 'deny' };
  });
  win.webContents.on('before-input-event', (e, input) => {
    if (input.type !== 'keyDown') return;
    if (input.key === 'F12' || (input.control && input.shift && input.key.toLowerCase() === 'i')) {
      win.webContents.toggleDevTools(); e.preventDefault();
    }
  });
  win.webContents.on('did-finish-load', () => { if (cfg.zoom) win.webContents.setZoomLevel(cfg.zoom); });
  win.once('ready-to-show', () => win.show());
  win.on('close', () => {
    try { cfg.maximized = win.isMaximized(); cfg.bounds = win.getNormalBounds(); saveCfg(); } catch (e) { /* ignore */ }
  });
  win.on('closed', () => { win = null; });
  win.loadURL(appUrl);
}

function start() {
  loadCfg();
  Menu.setApplicationMenu(null);
  session.defaultSession.setPermissionRequestHandler((wc, perm, cb) => cb(perm === 'fullscreen' || perm === 'clipboard-sanitized-write'));
  createWindow();
  backupTimer = setInterval(() => { try { if (store) store.dailyBackup(); } catch (e) { console.error(e); } }, 60 * 60 * 1000);
}

app.on('window-all-closed', () => app.quit());
app.on('will-quit', () => {
  if (backupTimer) clearInterval(backupTimer);
  if (store) { try { store.close(); } catch (e) { console.error(e); } store = null; }
});

/* ---------------- open the database (with lock + error handling) ---------------- */
function openStore() {
  for (;;) {
    const dir = dataDir();
    const s = new FileStore(dir, app.getVersion());
    try {
      fs.mkdirSync(dir, { recursive: true });
      const other = s.otherHolder();
      if (other) {
        const r = dialog.showMessageBoxSync(win, {
          type: 'warning', title: T().lockTitle, message: T().lockMsg, detail: T().lockDetail(other),
          buttons: [T().openAnyway, T().exit], defaultId: 1, cancelId: 1, noLink: true
        });
        if (r !== 0) { app.exit(0); return null; }
      }
      s.open();
      s.takeLock();
      try { s.dailyBackup(); } catch (e) { console.error('daily backup failed', e); }
      return s;
    } catch (err) {
      console.error(err);
      try { s.close(); } catch (e) { /* ignore */ }
      if (process.env.WDM_DATA_DIR) throw err;
      const r = dialog.showMessageBoxSync(win, {
        type: 'error', title: T().openErrTitle, message: T().openErrMsg(dir), detail: String(err && err.message || err),
        buttons: [T().useDefault, T().choose, T().exit], defaultId: 0, cancelId: 2, noLink: true
      });
      if (r === 0) { delete cfg.dataDir; saveCfg(); if (dir === defaultDataDir()) { app.exit(1); return null; } continue; }
      if (r === 1) {
        const p = dialog.showOpenDialogSync(win, { title: T().chooseData, properties: ['openDirectory', 'createDirectory'] });
        if (p && p[0]) { cfg.dataDir = p[0]; saveCfg(); }
        continue;
      }
      app.exit(1); return null;
    }
  }
}
function needStore() {
  if (!store) store = openStore();
  if (!store) throw new Error('Database is not open');
  return store;
}

/* ---------------- helpers ---------------- */
function lastDir() { return cfg.lastDir && exists(cfg.lastDir) ? cfg.lastDir : app.getPath('documents'); }
function rememberDir(p) { cfg.lastDir = path.dirname(p); saveCfg(); }
function filtersFor(name) {
  const ext = (path.extname(name || '').slice(1) || '').toLowerCase();
  const map = { csv: 'CSV', json: 'JSON', svg: 'SVG', pdf: 'PDF', png: 'PNG', jpg: 'JPEG', jpeg: 'JPEG', txt: 'Text' };
  return ext ? [{ name: map[ext] || ext.toUpperCase(), extensions: [ext] }, { name: 'All files', extensions: ['*'] }] : [{ name: 'All files', extensions: ['*'] }];
}
const H = (ch, fn) => ipcMain.handle(ch, async (e, ...a) => fn(...a));

/* ---------------- IPC: database ---------------- */
H('app:info', () => {
  const s = store;
  return {
    version: app.getVersion(), platform: process.platform, electron: process.versions.electron,
    dataDir: s ? s.dir : dataDir(), defaultDataDir: defaultDataDir(),
    recovered: s ? s.recovered : null, lastBackup: s ? (s.listBackups()[0] || {}).mtime || null : null
  };
});
H('db:open', () => needStore().dump());
H('db:commit', ops => needStore().commit(ops));
H('file:write', (id, name, bytes) => needStore().writeFile(id, name, bytes));
H('file:read', id => needStore().readFile(id));
H('file:delete', ids => needStore().deleteFiles(ids));
H('file:clear', () => needStore().clearFiles());
H('file:open', async id => { const p = needStore().filePath(id); if (!p) return 'File not found'; return shell.openPath(p); });
H('file:reveal', id => { const p = needStore().filePath(id); if (p) shell.showItemInFolder(p); return !!p; });

/* ---------------- IPC: data folder & backups ---------------- */
H('data:open-folder', () => shell.openPath(needStore().dir));
H('data:open-backups', () => shell.openPath(needStore().bkDir));
H('data:stats', () => needStore().stats());
H('data:backup-now', tag => needStore().backupNow(tag || ''));
H('data:list-backups', () => needStore().listBackups());
H('data:restore-auto', name => needStore().restoreBackup(name));
H('data:orphans', () => needStore().orphans());
H('data:clean-orphans', () => needStore().cleanOrphans());
H('data:import-files', dir => needStore().importFilesFrom(dir));
H('data:backup-folder', async () => {
  const r = await dialog.showOpenDialog(win, { title: T().chooseBackup, defaultPath: lastDir(), properties: ['openDirectory', 'createDirectory'] });
  if (r.canceled || !r.filePaths[0]) return null;
  cfg.lastDir = r.filePaths[0]; saveCfg();
  return needStore().backupToFolder(r.filePaths[0]);
});
H('data:read-backup-folder', async () => {
  const r = await dialog.showOpenDialog(win, {
    title: T().chooseRestore, defaultPath: lastDir(), properties: ['openDirectory', 'openFile'],
    filters: [{ name: 'database.json', extensions: ['json'] }]
  });
  if (r.canceled || !r.filePaths[0]) return null;
  cfg.lastDir = path.dirname(r.filePaths[0]); saveCfg();
  const { snap, filesDir, fileCount } = FileStore.readBackupFolder(r.filePaths[0]);
  return { snap, filesDir, fileCount };
});
H('data:change-folder', async () => {
  const s = needStore();
  const r = await dialog.showOpenDialog(win, { title: T().chooseData, defaultPath: s.dir, properties: ['openDirectory', 'createDirectory'] });
  if (r.canceled || !r.filePaths[0]) return { changed: false };
  let target = r.filePaths[0];
  if (path.resolve(target) === path.resolve(s.dir)) return { changed: false };
  if (exists(path.join(target, 'database.json'))) {
    const a = dialog.showMessageBoxSync(win, { type: 'question', title: T().moveTitle, message: T().existsMsg, buttons: [T().openIt, T().cancel], defaultId: 0, cancelId: 1, noLink: true });
    if (a !== 0) return { changed: false };
  } else {
    let entries = [];
    try { entries = fs.readdirSync(target).filter(f => !f.startsWith('.')); } catch (e) { /* ignore */ }
    if (entries.length) target = path.join(target, APP_NAME);
    const a = dialog.showMessageBoxSync(win, {
      type: 'question', title: T().moveTitle, message: T().moveMsg, detail: `${T().moveDetail}\n\n${target}`,
      buttons: [T().copyData, T().startEmpty, T().cancel], defaultId: 0, cancelId: 2, noLink: true
    });
    if (a === 2) return { changed: false };
    fs.mkdirSync(target, { recursive: true });
    if (a === 0) {
      if (s.jSize > 0) s.compact();
      fs.copyFileSync(s.dbFile, path.join(target, 'database.json'));
      fs.cpSync(s.attDir, path.join(target, 'attachments'), { recursive: true });
      fs.cpSync(s.bkDir, path.join(target, 'backups'), { recursive: true });
    }
  }
  s.close(); store = null;
  cfg.dataDir = target; saveCfg();
  return { changed: true, dir: target };
});

/* ---------------- IPC: files, printing, window ---------------- */
H('dlg:save', async (name, bytes) => {
  const r = await dialog.showSaveDialog(win, { title: T().save, defaultPath: path.join(lastDir(), name || 'file'), filters: filtersFor(name) });
  if (r.canceled || !r.filePath) return { saved: false };
  fs.writeFileSync(r.filePath, Buffer.from(bytes));
  rememberDir(r.filePath);
  return { saved: true, path: r.filePath };
});
H('dlg:pdf', async name => {
  const r = await dialog.showSaveDialog(win, { title: T().save, defaultPath: path.join(lastDir(), name || 'report.pdf'), filters: filtersFor('x.pdf') });
  if (r.canceled || !r.filePath) return { saved: false };
  const data = await win.webContents.printToPDF({ printBackground: true, pageSize: 'A4', margins: { top: 0.4, bottom: 0.4, left: 0.4, right: 0.4 } });
  fs.writeFileSync(r.filePath, data);
  rememberDir(r.filePath);
  return { saved: true, path: r.filePath };
});
H('app:show-file', p => { if (p && exists(p)) shell.showItemInFolder(p); return true; });
H('app:open-path', p => (p && exists(p) ? shell.openPath(p) : 'File not found'));
ipcMain.on('app:lang', (e, l) => { if (cfg.lang !== l) { cfg.lang = l; saveCfg(); } });
ipcMain.on('win:theme', (e, c) => {
  if (!win || !c) return;
  if (c.theme && cfg.theme !== c.theme) { cfg.theme = c.theme; saveCfg(); }
  try { if (process.platform !== 'darwin') win.setTitleBarOverlay({ color: c.color, symbolColor: c.symbolColor, height: 36 }); } catch (e) { /* ignore */ }
  try { if (c.bg) win.setBackgroundColor(c.bg); } catch (e) { /* ignore */ }
});
ipcMain.on('win:zoom', (e, d) => {
  if (!win) return;
  const wc = win.webContents;
  const z = d === 0 ? 0 : Math.max(-3, Math.min(4, wc.getZoomLevel() + (d > 0 ? 0.5 : -0.5)));
  wc.setZoomLevel(z); cfg.zoom = z; saveCfg();
});
ipcMain.on('win:fullscreen', () => { if (win) win.setFullScreen(!win.isFullScreen()); });
ipcMain.on('win:edit', (e, cmd) => { if (['cut', 'copy', 'paste', 'selectAll', 'undo', 'redo'].includes(cmd)) e.sender[cmd](); });
ipcMain.on('app:quit', () => app.quit());
