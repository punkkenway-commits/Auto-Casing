'use strict';
/* =====================================================================
   Well Data Manager — file database used by the desktop app.

   Folder layout (default: Documents\Well Data Manager):
     database.json      full snapshot of all records
     database.journal   every change since the snapshot, one line per save
                        (written and flushed to disk before the save is
                        reported as done, then merged into the snapshot)
     database.prev.json the previous snapshot (extra safety copy)
     attachments\       images & files, one file each: <id>__<name>
     backups\           automatic daily copies of database.json
   ===================================================================== */
const fs = require('fs');
const path = require('path');
const os = require('os');

const STORES = ['companies', 'fields', 'wells', 'casing', 'npt', 'problems', 'attachments', 'meta', 'trash'];
const FORMAT = 'WellDataManager.db';
const KEEP_BACKUPS = 30;
const JOURNAL_LIMIT = 16 * 1024 * 1024;

const p2 = n => String(n).padStart(2, '0');
const dstamp = (d = new Date()) => `${d.getFullYear()}-${p2(d.getMonth() + 1)}-${p2(d.getDate())}`;
const tstamp = (d = new Date()) => `${dstamp(d)}_${p2(d.getHours())}${p2(d.getMinutes())}${p2(d.getSeconds())}`;
const sleep = ms => { try { Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms); } catch (e) { /* ignore */ } };
const safeName = s => (String(s || 'file').replace(/[\\/:*?"<>|\u0000-\u001f]+/g, '_').replace(/\s+/g, ' ').trim().slice(0, 80)) || 'file';

/* Windows can briefly lock files (antivirus, indexer, cloud sync): retry. */
function retry(fn, tries = 10) {
  for (let i = 0; ; i++) {
    try { return fn(); } catch (e) {
      if (i >= tries || !['EPERM', 'EBUSY', 'EACCES', 'ENOTEMPTY', 'EMFILE'].includes(e.code)) throw e;
      sleep(40 * (i + 1));
    }
  }
}
function writeAll(fd, buf) { let off = 0; while (off < buf.length) off += fs.writeSync(fd, buf, off, buf.length - off); }
function writeFileDurable(file, data) {
  const buf = Buffer.isBuffer(data) ? data : Buffer.from(data);
  const tmp = `${file}.tmp-${process.pid}`;
  const fd = fs.openSync(tmp, 'w');
  try { writeAll(fd, buf); fs.fsyncSync(fd); } finally { fs.closeSync(fd); }
  retry(() => fs.renameSync(tmp, file));
}
function readJSON(file) { return JSON.parse(fs.readFileSync(file, 'utf8').replace(/^﻿/, '')); }
function exists(p) { try { fs.accessSync(p); return true; } catch (e) { return false; } }
function fileSize(p) { try { return fs.statSync(p).size; } catch (e) { return 0; } }

class FileStore {
  constructor(dir, appVersion) {
    this.dir = dir;
    this.appVersion = appVersion || '';
    this.dbFile = path.join(dir, 'database.json');
    this.prevFile = path.join(dir, 'database.prev.json');
    this.jFile = path.join(dir, 'database.journal');
    this.attDir = path.join(dir, 'attachments');
    this.bkDir = path.join(dir, 'backups');
    this.lockFile = path.join(dir, '.lock');
    this.maps = {};
    for (const s of STORES) this.maps[s] = new Map();
    this.files = new Map();
    this.seq = 0;
    this.jfd = null;
    this.jSize = 0;
    this.recovered = null;
    this.since = Date.now();
    this.lockTimer = null;
  }

  /* ---------- open / load ---------- */
  open() {
    fs.mkdirSync(this.attDir, { recursive: true });
    fs.mkdirSync(this.bkDir, { recursive: true });
    this._cleanupTmp();
    this._loadSnapshot();
    this._replayJournal();
    this._indexFiles();
    this.jfd = fs.openSync(this.jFile, 'a');
    if (this.jSize > 0 || !exists(this.dbFile) || this.recovered) this.compact();
    this._writeReadme();
    return this;
  }
  _cleanupTmp() {
    for (const d of [this.dir, this.attDir]) {
      let list = [];
      try { list = fs.readdirSync(d); } catch (e) { continue; }
      for (const f of list) if (/\.tmp-\d+$/.test(f)) { try { fs.unlinkSync(path.join(d, f)); } catch (e) { /* ignore */ } }
    }
  }
  _quarantine(file, err) {
    const dst = file.replace(/\.json$/, '') + `.damaged-${tstamp()}.json`;
    try { retry(() => fs.renameSync(file, dst)); } catch (e) { /* ignore */ }
    console.error('Damaged database file moved aside:', file, err && err.message);
  }
  _validSnap(j) { return j && j.format === FORMAT && j.stores && typeof j.stores === 'object'; }
  _loadSnapshot() {
    let snap = null, from = null;
    const hadDb = exists(this.dbFile) || exists(this.prevFile);
    for (const f of [this.dbFile, this.prevFile]) {
      if (!exists(f)) continue;
      try {
        const j = readJSON(f);
        if (!this._validSnap(j)) throw new Error('Unknown file format');
        snap = j; from = f; break;
      } catch (e) { this._quarantine(f, e); }
    }
    if (!snap && hadDb) {
      for (const b of this.listBackups()) {
        try {
          const j = readJSON(path.join(this.bkDir, b.name));
          if (this._validSnap(j)) { snap = j; from = path.join(this.bkDir, b.name); break; }
        } catch (e) { /* try older */ }
      }
    }
    if (snap) {
      for (const s of STORES) {
        const arr = Array.isArray(snap.stores[s]) ? snap.stores[s] : [];
        this.maps[s] = new Map(arr.filter(r => r && r.id != null).map(r => [r.id, r]));
      }
      this.seq = Number(snap.seq) || 0;
      if (from !== this.dbFile) this.recovered = { from: path.basename(from), savedAt: snap.savedAt || null };
    }
    if (!snap && hadDb && !this.recovered) this.recovered = { from: null, savedAt: null };
  }
  _replayJournal() {
    if (!exists(this.jFile)) return;
    const text = fs.readFileSync(this.jFile, 'utf8');
    this.jSize = Buffer.byteLength(text);
    let n = 0, bad = 0;
    for (const line of text.split('\n')) {
      if (!line.trim()) continue;
      let rec;
      try { rec = JSON.parse(line); } catch (e) { bad++; continue; }
      if (!rec || typeof rec.s !== 'number' || !Array.isArray(rec.ops)) { bad++; continue; }
      if (rec.s <= this.seq) continue;
      this._apply(rec.ops);
      this.seq = rec.s; n++;
    }
    this.replayed = n;
    this.journalBadLines = bad;
  }
  _apply(ops) {
    for (const o of ops) {
      const m = o && this.maps[o.store];
      if (!m) continue;
      if (o.clear) m.clear();
      else if (o.del != null) m.delete(o.del);
      else if (o.put && o.put.id != null) m.set(o.put.id, o.put);
    }
  }
  _indexFiles() {
    this.files.clear();
    let list = [];
    try { list = fs.readdirSync(this.attDir); } catch (e) { return; }
    for (const f of list) {
      if (/\.tmp-\d+$/.test(f)) continue;
      const i = f.indexOf('__');
      const id = i > 0 ? f.slice(0, i) : f.replace(/\.[^.]*$/, '');
      if (id) this.files.set(id, f);
    }
  }
  _writeReadme() {
    const f = path.join(this.dir, 'README.txt');
    if (exists(f)) return;
    const txt = [
      'Well Data Manager - data folder',
      '================================',
      '',
      'database.json       All companies, fields, wells, casing, NPT, problems and settings.',
      'database.journal    Latest changes (merged into database.json automatically).',
      'database.prev.json  Previous copy of database.json (extra safety copy).',
      'attachments\\        Images and files uploaded to wells.',
      'backups\\            Automatic daily backups of the database (last 30 days).',
      '',
      'To move your data to another computer: close the program, copy this whole',
      'folder, then in the program use Settings > Data & Backup > Change location.',
      'Do not edit these files by hand.',
      '',
      'مجلد بيانات برنامج إدارة بيانات الآبار. لنقل البيانات إلى حاسبة أخرى انسخ هذا المجلد بالكامل.',
      'لا تعدّل هذه الملفات يدوياً.',
      ''
    ].join('\r\n');
    try { fs.writeFileSync(f, '﻿' + txt); } catch (e) { /* ignore */ }
  }

  dump() {
    const out = {};
    for (const s of STORES) out[s] = [...this.maps[s].values()];
    return out;
  }

  /* ---------- writes ---------- */
  commit(ops) {
    ops = (Array.isArray(ops) ? ops : []).filter(o => o && this.maps[o.store]);
    if (!ops.length) return this.seq;
    const rec = { s: this.seq + 1, t: Date.now(), ops };
    const buf = Buffer.from(JSON.stringify(rec) + '\n');
    writeAll(this.jfd, buf);
    fs.fsyncSync(this.jfd);           // on disk before we report success
    this.seq = rec.s;
    this.jSize += buf.length;
    this._apply(ops);
    if (this.jSize > JOURNAL_LIMIT) {
      try { this.compact(); } catch (e) { console.error('compact failed', e); }
    }
    return this.seq;
  }
  compact() {
    const snap = { format: FORMAT, version: 1, app: this.appVersion, seq: this.seq, savedAt: new Date().toISOString(), stores: this.dump() };
    const tmp = `${this.dbFile}.tmp-${process.pid}`;
    const fd = fs.openSync(tmp, 'w');
    try { writeAll(fd, Buffer.from(JSON.stringify(snap))); fs.fsyncSync(fd); } finally { fs.closeSync(fd); }
    if (exists(this.dbFile)) retry(() => fs.renameSync(this.dbFile, this.prevFile));
    retry(() => fs.renameSync(tmp, this.dbFile));
    // the journal is only emptied once the new snapshot is safely in place
    if (this.jfd != null) { try { fs.closeSync(this.jfd); } catch (e) { /* ignore */ } }
    retry(() => fs.writeFileSync(this.jFile, ''));
    this.jfd = fs.openSync(this.jFile, 'a');
    this.jSize = 0;
    this.recovered = this.recovered && Object.assign(this.recovered, { compacted: true });
  }
  close() {
    try { if (this.jSize > 0) this.compact(); } catch (e) { console.error('compact on close failed', e); }
    if (this.jfd != null) { try { fs.closeSync(this.jfd); } catch (e) { /* ignore */ } this.jfd = null; }
    this.releaseLock();
  }

  /* ---------- attachment files ---------- */
  filePath(id) { const f = this.files.get(String(id)); return f ? path.join(this.attDir, f) : null; }
  writeFile(id, name, bytes) {
    id = String(id);
    const fn = `${id}__${safeName(name)}`;
    writeFileDurable(path.join(this.attDir, fn), Buffer.from(bytes));
    const old = this.files.get(id);
    if (old && old !== fn) { try { retry(() => fs.unlinkSync(path.join(this.attDir, old))); } catch (e) { /* ignore */ } }
    this.files.set(id, fn);
    return true;
  }
  readFile(id) {
    const p = this.filePath(id);
    if (!p) return null;
    try { return fs.readFileSync(p); } catch (e) { return null; }
  }
  deleteFiles(ids) {
    let n = 0;
    for (const id of ids || []) {
      const p = this.filePath(id);
      if (!p) continue;
      try { retry(() => fs.unlinkSync(p)); n++; } catch (e) { if (e.code !== 'ENOENT') console.error(e); }
      this.files.delete(String(id));
    }
    return n;
  }
  clearFiles() { return this.deleteFiles([...this.files.keys()]); }
  /* copies the files of a backup folder that are not here yet; with ids, only those files */
  importFilesFrom(dir, ids) {
    let n = 0, list = [];
    const only = Array.isArray(ids) ? new Set(ids.map(String)) : null;
    try { list = fs.readdirSync(dir); } catch (e) { return 0; }
    for (const f of list) {
      const id = FileStore.fileId(f);
      if (!id || this.files.has(id) || /\.tmp-\d+$/.test(f) || (only && !only.has(id))) continue;
      const src = path.join(dir, f);
      try { if (!fs.statSync(src).isFile()) continue; } catch (e) { continue; }
      retry(() => fs.copyFileSync(src, path.join(this.attDir, f)));
      this.files.set(id, f); n++;
    }
    return n;
  }
  _liveFileIds() {
    const ids = new Set(this.maps.attachments.keys());
    for (const e of this.maps.trash.values()) for (const f of (e && e.fileIds) || []) ids.add(String(f));
    return ids;
  }
  orphans() {
    const live = this._liveFileIds();
    let count = 0, size = 0;
    for (const [id, f] of this.files) if (!live.has(id)) { count++; size += fileSize(path.join(this.attDir, f)); }
    return { count, size };
  }
  cleanOrphans() {
    const live = this._liveFileIds();
    return this.deleteFiles([...this.files.keys()].filter(id => !live.has(id)));
  }
  stats() {
    let filesSize = 0;
    for (const f of this.files.values()) filesSize += fileSize(path.join(this.attDir, f));
    const b = this.listBackups();
    return {
      dir: this.dir, dbSize: fileSize(this.dbFile), journalSize: this.jSize,
      files: this.files.size, filesSize, backups: b.length, lastBackup: b.length ? b[0].mtime : null
    };
  }

  /* ---------- backups ---------- */
  listBackups() {
    let list = [];
    try { list = fs.readdirSync(this.bkDir); } catch (e) { return []; }
    return list.filter(f => /\.json$/i.test(f)).map(f => {
      let st = null;
      try { st = fs.statSync(path.join(this.bkDir, f)); } catch (e) { /* ignore */ }
      return st && st.isFile() ? { name: f, size: st.size, mtime: st.mtime.toISOString() } : null;
    }).filter(Boolean).sort((a, b) => b.mtime.localeCompare(a.mtime));
  }
  _prune() {
    const list = this.listBackups();
    for (const b of list.slice(KEEP_BACKUPS)) { try { fs.unlinkSync(path.join(this.bkDir, b.name)); } catch (e) { /* ignore */ } }
  }
  _copySnapshot(name) {
    if (this.jSize > 0 || !exists(this.dbFile)) this.compact();
    const dst = path.join(this.bkDir, name);
    retry(() => fs.copyFileSync(this.dbFile, dst));
    return dst;
  }
  dailyBackup() {
    const name = `WellData_${dstamp()}.json`;
    if (exists(path.join(this.bkDir, name))) return null;
    this._copySnapshot(name);
    this._prune();
    return name;
  }
  backupNow(tag) {
    const name = `WellData_${tstamp()}${tag ? '_' + safeName(tag) : ''}.json`;
    this._copySnapshot(name);
    this._prune();
    return name;
  }
  readBackup(name) {
    const f = path.join(this.bkDir, path.basename(name));
    const j = readJSON(f);
    if (!this._validSnap(j)) throw new Error('Not a Well Data Manager database file');
    return j;
  }
  restoreBackup(name) {
    const snap = this.readBackup(name);
    this.backupNow('before-restore');
    const keep = this.maps.meta.get('settings');
    const keepUsers = this.maps.meta.get('users');   // users are never taken from a backup
    for (const s of STORES) {
      const arr = Array.isArray(snap.stores[s]) ? snap.stores[s] : [];
      this.maps[s] = new Map(arr.filter(r => r && r.id != null).map(r => [r.id, r]));
    }
    // keep this computer's language / theme
    const st = this.maps.meta.get('settings');
    if (keep && st && st.v && keep.v) { st.v.lang = keep.v.lang; st.v.theme = keep.v.theme; }
    if (keepUsers) this.maps.meta.set('users', keepUsers); else this.maps.meta.delete('users');
    this.seq += 1;
    this.compact();
    return true;
  }
  backupToFolder(target) {
    const dest = path.join(target, `Well Data Backup ${tstamp().replace('_', ' ')}`);
    fs.mkdirSync(path.join(dest, 'attachments'), { recursive: true });
    if (this.jSize > 0 || !exists(this.dbFile)) this.compact();
    retry(() => fs.copyFileSync(this.dbFile, path.join(dest, 'database.json')));
    let n = 0;
    for (const f of this.files.values()) {
      retry(() => fs.copyFileSync(path.join(this.attDir, f), path.join(dest, 'attachments', f)));
      n++;
    }
    fs.writeFileSync(path.join(dest, 'README.txt'), '﻿' + [
      'Well Data Manager backup', `Created: ${new Date().toString()}`, `Files: ${n}`, '',
      'To restore: open Well Data Manager > File > Restore > From a backup folder, and choose this folder.',
      'للاسترجاع: افتح البرنامج > ملف > استرجاع > من مجلد نسخة احتياطية، ثم اختر هذا المجلد.', ''
    ].join('\r\n'));
    return { path: dest, files: n };
  }
  static fileId(f) { const i = f.indexOf('__'); return i > 0 ? f.slice(0, i) : f.replace(/\.[^.]*$/, ''); }
  static readBackupFolder(folder) {
    let dbf = folder;
    try { if (fs.statSync(folder).isDirectory()) dbf = path.join(folder, 'database.json'); } catch (e) { /* ignore */ }
    const j = readJSON(dbf);
    if (!(j && j.format === FORMAT && j.stores)) throw new Error('Not a Well Data Manager backup');
    const att = path.join(path.dirname(dbf), 'attachments');
    let names = [];
    try { names = fs.readdirSync(att).filter(f => !/\.tmp-\d+$/.test(f)); } catch (e) { /* none */ }
    const fileCount = names.length;
    return { snap: j, filesDir: fileCount ? att : null, fileCount, fileIds: names.map(FileStore.fileId).filter(Boolean) };
  }

  /* ---------- lock (warns when the same folder is opened on two computers) ---------- */
  readLock() { try { return JSON.parse(fs.readFileSync(this.lockFile, 'utf8')); } catch (e) { return null; } }
  otherHolder() {
    const j = this.readLock();
    if (!j) return null;
    const host = os.hostname();
    if (j.host === host && j.pid === process.pid) return null;
    if (Date.now() - (Number(j.beat) || 0) > 3 * 60 * 1000) return null;   // stale
    if (j.host === host) {
      try { process.kill(j.pid, 0); } catch (e) { return null; }           // process is gone
    }
    return j;
  }
  _writeLock() {
    let user = '';
    try { user = os.userInfo().username; } catch (e) { /* ignore */ }
    try { fs.writeFileSync(this.lockFile, JSON.stringify({ app: 'Well Data Manager', host: os.hostname(), user, pid: process.pid, since: this.since, beat: Date.now() })); } catch (e) { /* ignore */ }
  }
  takeLock() {
    this._writeLock();
    this.lockTimer = setInterval(() => this._writeLock(), 60 * 1000);
    if (this.lockTimer.unref) this.lockTimer.unref();
  }
  releaseLock() {
    if (this.lockTimer) { clearInterval(this.lockTimer); this.lockTimer = null; }
    const j = this.readLock();
    if (j && j.host === os.hostname() && j.pid === process.pid) { try { fs.unlinkSync(this.lockFile); } catch (e) { /* ignore */ } }
  }
}

module.exports = { FileStore, STORES, FORMAT, dstamp, tstamp, safeName, exists, retry, writeAll };
