'use strict';
/* =====================================================================
   Well Data Manager — desktop shell (Electron main process).
   The user interface is the same Well_Data_Manager_3.html used in the
   browser; here its data is stored in a database folder on disk.

   Version 3 is installed beside version 2 under its own name, and both
   use the same data folder (one of them open at a time).
   ===================================================================== */
const { app, BrowserWindow, ipcMain, dialog, shell, Menu, session, screen } = require('electron');
const path = require('path');
const fs = require('fs');
const os = require('os');
const crypto = require('crypto');
const { FileStore, exists, retry, writeAll } = require('./store');

const APP_NAME = 'Well Data Manager 3';
const DATA_NAME = 'Well Data Manager';   // the data folder, and the settings folder of version 2
const BAR = 34;                          // height of the title strip in the page (.wbar)
app.setName(APP_NAME);
if (process.platform === 'win32') app.setAppUserModelId('com.welldatamanager.desktop3');

/* ---------------- small bilingual text table for native dialogs ---------------- */
const TXT = {
  en: {
    exit: 'Exit', openAnyway: 'Open anyway', cancel: 'Cancel', ok: 'OK',
    lockTitle: 'Database already open',
    lockMsg: 'This database is open on another computer.',
    lockDetail: (j) => `Computer: ${j.host}\nUser: ${j.user || '-'}\n\nOpening the same database on two computers at the same time can overwrite changes. Close the program on the other computer first.`,
    otherTitle: 'The data is already open',
    otherMsg: 'The data is open in the other version of Well Data Manager on this computer.',
    otherDetail: 'Both versions use the same data, so only one of them can be open at a time. Close the other one, then press Try again.',
    tryAgain: 'Try again',
    busyMsg: 'A file is still being saved or read.', busyDetail: 'If you close now, this work is not finished.', wait: 'Keep working', closeAnyway: 'Close anyway',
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
    otherTitle: 'البيانات مفتوحة',
    otherMsg: 'البيانات مفتوحة في النسخة الأخرى من البرنامج على هذه الحاسبة.',
    otherDetail: 'النسختان تستخدمان البيانات نفسها، لذلك تُفتح واحدة فقط في كل مرة. أغلق النسخة الأخرى ثم اضغط «حاول مرة أخرى».',
    tryAgain: 'حاول مرة أخرى',
    busyMsg: 'ما زال ملف قيد الحفظ أو القراءة.', busyDetail: 'إذا أغلقت البرنامج الآن فلن يكتمل هذا العمل.', wait: 'متابعة العمل', closeAnyway: 'إغلاق على أي حال',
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
const readCfg = f => { try { const c = JSON.parse(fs.readFileSync(f, 'utf8')); return c && typeof c === 'object' ? c : null; } catch (e) { return null; } };
// the first start takes over the settings of version 2: its data folder above all
function loadCfg() { cfg = readCfg(cfgFile()) || readCfg(path.join(app.getPath('appData'), DATA_NAME, 'config.json')) || {}; }
function saveCfg() {
  try { fs.mkdirSync(path.dirname(cfgFile()), { recursive: true }); fs.writeFileSync(cfgFile(), JSON.stringify(cfg, null, 2)); } catch (e) { console.error(e); }
}
const defaultDataDir = () => path.join(app.getPath('documents'), DATA_NAME);
const dataDir = () => process.env.WDM_DATA_DIR || cfg.dataDir || defaultDataDir();

let win = null;
let store = null;
let backupTimer = null;

/* ---------------- users: who may change the data ----------------
   The page shows the sign-in dialog, but the password is checked here, and so is every write.
   With users set up, a signed-out window can only read, an Editor can change the data, and only an
   Administrator can change the users list (anyone signed in may change their own password).
   Passwords and the recovery key are stored as PBKDF2-SHA256 hashes in the database's meta store. */
const PW_IT = 600000;
let sess = null;                 // { id } of the signed-in user
let fails = 0, lockUntil = 0;
function usersV() { const r = store && store.maps.meta.get('users'); return r && r.v && Array.isArray(r.v.list) ? r.v : { list: [] }; }
const prot = () => usersV().list.length > 0;
const sessUser = () => (sess && usersV().list.find(u => u.id === sess.id)) || null;
function role() { if (!prot()) return 'admin'; const u = sessUser(); return u ? u.role : null; }
function need(r) { const have = role(); if (r === 'admin' ? have === 'admin' : !!have) return; throw new Error(have ? 'WDM_ADMIN' : 'WDM_RO'); }
const stable = o => JSON.stringify(o, (k, v) => (v && typeof v === 'object' && !Array.isArray(v) ? Object.keys(v).sort().reduce((a, x) => ((a[x] = v[x]), a), {}) : v));
function ownPasswordOnly(next) {
  const me = sessUser();
  if (!me || !next || !Array.isArray(next.list)) return false;
  const strip = v => stable({ ...(v || {}), list: ((v && v.list) || []).map(u => (u.id === me.id ? { ...u, salt: 0, hash: 0, it: 0, pwAt: 0 } : u)) });
  return strip(usersV()) === strip(next);
}
function checkCommit(ops) {
  const r = role();
  if (r === 'admin') return;
  if (!r) throw new Error('WDM_RO');
  for (const o of Array.isArray(ops) ? ops : []) {
    if (o && o.store === 'meta' && (o.clear || (o.put ? o.put.id : o.del) === 'users') && !(o.put && ownPasswordOnly(o.put.v))) throw new Error('WDM_ADMIN');
  }
}
const pbkdf2 = (pw, salt, it) => new Promise((res, rej) => crypto.pbkdf2(pw, salt, it, 32, 'sha256', (e, k) => (e ? rej(e) : res(k))));
const DUMMY = { salt: Buffer.alloc(16).toString('base64'), hash: '', it: PW_IT };
async function pwOk(pw, rec) {
  rec = rec && rec.salt ? rec : DUMMY;   // the same work for a user name that does not exist
  const got = await pbkdf2(Buffer.from(String(pw || '').normalize('NFC').trim(), 'utf8'), Buffer.from(rec.salt, 'base64'), rec.it || PW_IT);
  const want = Buffer.from(rec.hash || '', 'base64');
  return want.length === got.length && crypto.timingSafeEqual(got, want);
}
const unameKey = s => String(s || '').normalize('NFC').trim().toLowerCase();
const findUser = name => usersV().list.find(u => unameKey(u.user) === unameKey(name)) || null;
const tooSoon = () => (Date.now() < lockUntil ? { ok: false, wait: Math.ceil((lockUntil - Date.now()) / 1000) } : null);
function failed() { if (++fails >= 5) { fails = 0; lockUntil = Date.now() + 30000; } }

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
  return path.join(__dirname, '..', 'Well_Data_Manager_3.html');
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
  const dark = cfg.theme === 'dark';
  win = new BrowserWindow({
    x: vb ? b.x : undefined, y: vb ? b.y : undefined,
    width: b.width || 1400, height: b.height || 900,
    minWidth: 980, minHeight: 620,
    show: false,
    title: APP_NAME,
    backgroundColor: dark ? '#11252a' : '#ffffff',
    icon: path.join(__dirname, 'assets', 'icon.png'),
    titleBarStyle: 'hidden',
    titleBarOverlay: process.platform === 'darwin' ? true : { color: dark ? '#061f25' : '#07363f', symbolColor: '#ffffff', height: BAR },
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
  // the page asks to stay open while a large file is being saved or read
  win.webContents.on('will-prevent-unload', e => {
    const r = dialog.showMessageBoxSync(win, { type: 'question', title: APP_NAME, message: T().busyMsg, detail: T().busyDetail, buttons: [T().wait, T().closeAnyway], defaultId: 0, cancelId: 0, noLink: true });
    if (r === 1) e.preventDefault();
  });
  win.webContents.on('devtools-opened', () => { if (role() !== 'admin') win.webContents.closeDevTools(); });
  win.webContents.on('before-input-event', (e, input) => {
    if (input.type !== 'keyDown') return;
    if (input.key === 'F12' || (input.control && input.shift && input.key.toLowerCase() === 'i')) {
      e.preventDefault();
      // with users set up, only a signed-in administrator may open the developer tools
      if (role() === 'admin') win.webContents.toggleDevTools();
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
  for (const id of [...saves.keys()]) { try { endSave(id, false); } catch (e) { console.error(e); } }
  if (store) { try { store.close(); } catch (e) { console.error(e); } store = null; }
});

/* ---------------- open the database (with lock + error handling) ---------------- */
const showWin = () => { if (win && !win.isVisible()) win.show(); };   // a question needs its window behind it
function openStore() {
  for (;;) {
    const dir = dataDir();
    const s = new FileStore(dir, app.getVersion());
    try {
      fs.mkdirSync(dir, { recursive: true });
      const other = s.otherHolder();
      if (other) showWin();
      if (other && other.host === os.hostname()) {
        const r = dialog.showMessageBoxSync(win, {
          type: 'info', title: T().otherTitle, message: T().otherMsg, detail: T().otherDetail,
          buttons: [T().tryAgain, T().exit], defaultId: 0, cancelId: 1, noLink: true
        });
        if (r === 0) continue;
        app.exit(0); return null;
      }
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
      showWin();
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
H('db:commit', ops => { const s = needStore(); checkCommit(ops); return s.commit(ops); });
H('file:write', (id, name, bytes) => { const s = needStore(); need('editor'); return s.writeFile(id, name, bytes); });
H('file:read', id => needStore().readFile(id));
H('file:delete', ids => { const s = needStore(); need('editor'); return s.deleteFiles(ids); });
H('file:clear', () => { const s = needStore(); need('editor'); return s.clearFiles(); });
H('file:open', async id => { const p = needStore().filePath(id); if (!p) return 'File not found'; return shell.openPath(p); });
H('file:reveal', id => { const p = needStore().filePath(id); if (p) shell.showItemInFolder(p); return !!p; });

/* ---------------- IPC: users ---------------- */
H('auth:login', async (user, pw) => {
  needStore();
  const wait = tooSoon(); if (wait) return wait;
  const u = findUser(user);
  const ok = await pwOk(pw, u);
  if (!u || !ok) { failed(); return { ok: false }; }
  fails = 0; sess = { id: u.id };
  return { ok: true, id: u.id };
});
H('auth:recover', async (key, user) => {
  needStore();
  const wait = tooSoon(); if (wait) return wait;
  if (!(await pwOk(String(key || '').toUpperCase().replace(/[^A-Z0-9]/g, ''), usersV().rec))) { failed(); return { ok: false, bad: 'key' }; }
  const u = findUser(user);
  if (!u) return { ok: false, bad: 'user' };
  fails = 0; sess = { id: u.id };
  return { ok: true, id: u.id };
});
H('auth:logout', () => { sess = null; if (win && prot()) { try { win.webContents.closeDevTools(); } catch (e) { /* ignore */ } } return true; });
H('auth:session', () => (sessUser() ? { id: sess.id } : null));

/* ---------------- IPC: data folder & backups ---------------- */
H('data:open-folder', () => shell.openPath(needStore().dir));
H('data:open-backups', () => shell.openPath(needStore().bkDir));
H('data:stats', () => needStore().stats());
H('data:backup-now', tag => needStore().backupNow(tag || ''));
H('data:list-backups', () => needStore().listBackups());
H('data:restore-auto', name => { const s = needStore(); need('admin'); return s.restoreBackup(name); });
H('data:orphans', () => needStore().orphans());
H('data:clean-orphans', () => { const s = needStore(); need('editor'); return s.cleanOrphans(); });
const folderName = p => { try { return path.basename(fs.statSync(p).isDirectory() ? p : path.dirname(p)); } catch (e) { return ''; } };
// all files of a backup folder: admin (restore). Chosen files of the folder last opened here: editor (merge)
let lastFilesDir = null;
H('data:import-files', (dir, ids) => {
  const s = needStore();
  if (Array.isArray(ids)) {
    need('editor');
    if (!lastFilesDir || typeof dir !== 'string' || path.resolve(dir) !== path.resolve(lastFilesDir)) throw new Error('Not the folder that was opened');
    return s.importFilesFrom(dir, ids);
  }
  need('admin');
  return s.importFilesFrom(dir);
});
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
  const { snap, filesDir, fileCount, fileIds } = FileStore.readBackupFolder(r.filePaths[0]);
  lastFilesDir = filesDir;
  return { snap, filesDir, fileCount, fileIds, name: folderName(r.filePaths[0]) };
});
H('data:change-folder', async () => {
  const s = needStore();
  need('admin');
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
    if (entries.length) target = path.join(target, DATA_NAME);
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
  s.close(); store = null; sess = null;
  cfg.dataDir = target; saveCfg();
  return { changed: true, dir: target };
});

/* ---------------- IPC: files, printing, window ---------------- */
/* A file is written in pieces next to its final name and takes that name only when it is complete,
   so its size does not matter and a stopped save never replaces a good file with half of one. */
const saves = new Map();
let saveNo = 0;
function endSave(id, ok) {
  const s = saves.get(id);
  if (!s) throw new Error('No such save');
  saves.delete(id);
  try {
    try { if (ok) fs.fsyncSync(s.fd); } finally { fs.closeSync(s.fd); }
    if (ok) retry(() => fs.renameSync(s.tmp, s.path));
  } finally { if (exists(s.tmp)) { try { fs.unlinkSync(s.tmp); } catch (e) { /* ignore */ } } }
  return ok ? { saved: true, path: s.path } : { saved: false };
}
H('save:begin', async name => {
  const r = await dialog.showSaveDialog(win, { title: T().save, defaultPath: path.join(lastDir(), name || 'file'), filters: filtersFor(name) });
  if (r.canceled || !r.filePath) return null;
  const id = ++saveNo, tmp = `${r.filePath}.${process.pid}-${id}.part`;
  saves.set(id, { fd: fs.openSync(tmp, 'w'), tmp, path: r.filePath });
  rememberDir(r.filePath);
  return { id };
});
H('save:chunk', (id, bytes) => { const s = saves.get(id); if (!s) throw new Error('No such save'); writeAll(s.fd, Buffer.from(bytes.buffer, bytes.byteOffset, bytes.byteLength)); return true; });
H('save:end', (id, ok) => endSave(id, !!ok));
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
  try { if (process.platform !== 'darwin') win.setTitleBarOverlay({ color: c.color, symbolColor: c.symbolColor, height: BAR }); } catch (e) { /* ignore */ }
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
