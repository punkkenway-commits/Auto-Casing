// usage: node fp_dump_all.js <html> <las> <out.json> [waterDepth_ft airGap_ft] [key=value ...]
// Like tests/fp_dump.js but also dumps the fracture gradient of EVERY K method (fgAll).
// Extra key=value pairs set FP inputs by element id before calculating (e.g. fpPpMethod=gradient).
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
(async () => {
  const [html, las, out, wd, ag, ...kv] = process.argv.slice(2);
  const browser = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});
  const page = await browser.newPage({ viewport: { width: 1500, height: 950 } });
  await page.goto('file://' + html); await page.waitForTimeout(400);
  await page.setInputFiles('#fpInput', las);
  // fail fast with the tool's own message when the file cannot be used (e.g. no caliper curve)
  await page.waitForFunction(() => window.FP && FP.sources && FP.sources.length > 0, null, { timeout: +(process.env.FP_TIMEOUT_MS || 300000) });
  await page.waitForTimeout(500);
  const notReady = await page.evaluate(() => (FP.ready && FP.data && FP.data.length > 0) ? null : ((document.getElementById('fpStatusHost') || {}).textContent || 'not ready'));
  if (notReady) { console.error('NOT COMPUTABLE: ' + notReady.trim()); await browser.close(); process.exit(2); }
  const r = await page.evaluate(async ([wd, ag, kv]) => {
    if (wd) { document.getElementById('fpWD').value = wd; document.getElementById('fpAG').value = ag || 0; }
    for (const s of kv) { const [k, v] = s.split('='); const e = document.getElementById(k); if (e) { if (e.type === 'checkbox') e.checked = v === '1'; else e.value = v; } }
    FP.runCalculation(); await new Promise(r => setTimeout(r, 1500));
    const keys = Object.keys(FP.kMethods || {});
    return { keys, nct: FP.nct, params: FP.params, rows: FP.data.map(d => [d.depth_m, d.depth_ft, d.rhob, d.dt, d.dtsm, d.dtn, d.sv_psi, d.ph_psi, d.pp_psi, d.fg_psi, d.kUsed, d.sv_grad_ppg, d.pp_grad_ppg, d.fg_grad_ppg, d.rhobRepaired ? 1 : 0, d.synthetic ? 1 : 0].concat(keys.map(k => d.fgAll ? d.fgAll[k] : null))) };
  }, [wd, ag, kv]);
  require('fs').writeFileSync(out, JSON.stringify(r));
  await browser.close();
})();
