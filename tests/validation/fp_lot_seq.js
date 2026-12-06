// usage: node fp_lot_seq.js <html> <las> <out.json> <wd_ft> <ag_ft> <tests.json>
// Runs the PPFG module with the "Calibrated to LOT/FIT tests" method:
//  1. all tests entered -> K back-calculated at each test, every method's Fg at each test;
//  2. for every test k > 0: only the shallower tests entered -> the tool's Fg prediction at test k.
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
(async () => {
  const [html, las, out, wd, ag, tf] = process.argv.slice(2);
  const tests = JSON.parse(require('fs').readFileSync(tf, 'utf8'));
  const browser = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});
  const page = await browser.newPage({ viewport: { width: 1400, height: 900 } });
  await page.goto('file://' + html); await page.waitForTimeout(300);
  await page.setInputFiles('#fpInput', las);
  // fail fast with the tool's own message when the file cannot be used (e.g. no caliper curve)
  await page.waitForFunction(() => window.FP && FP.sources && FP.sources.length > 0, null, { timeout: +(process.env.FP_TIMEOUT_MS || 300000) });
  await page.waitForTimeout(500);
  const notReady = await page.evaluate(() => (FP.ready && FP.data && FP.data.length > 0) ? null : ((document.getElementById('fpStatusHost') || {}).textContent || 'not ready'));
  if (notReady) { console.error('NOT COMPUTABLE: ' + notReady.trim()); await browser.close(); process.exit(2); }
  const r = await page.evaluate(async ([wd, ag, tests]) => {
    document.getElementById('fpWD').value = wd; document.getElementById('fpAG').value = ag;
    document.getElementById('fpKMethod').value = 'lot';
    async function run(pts) {
      FP.opt.lotPoints = pts.map(t => Object.assign({}, t));
      FP.params = null; FP.runCalculation();
      await new Promise((res, rej) => { const t0 = Date.now(); const iv = setInterval(() => { if (FP.params) { clearInterval(iv); res(); } else if (Date.now() - t0 > 90000) { clearInterval(iv); rej(new Error('calc timeout')); } }, 25); });
    }
    const med = a => { a = a.filter(v => isFinite(v)).sort((x, y) => x - y); const n = a.length; return n ? (n % 2 ? a[(n - 1) / 2] : (a[n / 2 - 1] + a[n / 2]) / 2) : NaN; };
    const res = {};
    await run(tests);
    res.keys = Object.keys(FP.kMethods);
    res.tests = FP.lotCal.map(c => { const nr = c.ok ? FP.lotNear(c.z_m) : []; return { z: c.z_m, emw: c.emw, type: c.type, ok: c.ok, why: c.why, K: c.K, Kraw: c.Kraw, sv: c.svAt, pp: c.ppAt, fgAll: c.fgAll || null, nLev: nr.length, real: nr.filter(d => !d.synthetic).length }; });
    res.seq = [];
    for (let k = 1; k < tests.length; k++) {
      await run(tests.slice(0, k));
      const nr = FP.lotNear(tests[k].z);
      res.seq.push({ k, z: tests[k].z, emw: FP.lotEmwPpg(tests[k].emw), type: tests[k].type, fg: nr.length ? med(nr.map(d => d.fg_grad_ppg)) : null, K: nr.length ? med(nr.map(d => d.kUsed)) : null, nCal: (FP.lotK || []).length, label: FP.params.kLabel });
    }
    return res;
  }, [wd, ag, tests]);
  require('fs').writeFileSync(out, JSON.stringify(r));
  await browser.close();
})();
