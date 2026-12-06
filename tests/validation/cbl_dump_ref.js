// usage: node cbl_dump_ref.js <html> <las|dlis> <out.json> [Afree A100]
// Loads a cased-hole log into the tool headlessly and dumps the calibration, TOC and per-depth
// rows [depth, cblRaw, cbl, BI, cblClass, interpretation, vdlClass, vendor BI].
// Afree/A100 (mV) override the calibration, e.g. with the logging company's CBRA/GOBO.
const { chromium } = require(process.env.PLAYWRIGHT_MODULE || 'playwright');
(async () => {
  const [html, file, out, af, a100] = process.argv.slice(2);
  const browser = await chromium.launch(process.env.CHROME_PATH ? { executablePath: process.env.CHROME_PATH } : {});
  const page = await browser.newPage({ viewport: { width: 1500, height: 950 } });
  const errs = []; page.on('pageerror', e => errs.push(e.message));
  await page.goto('file://' + html); await page.waitForTimeout(400);
  await page.setInputFiles('#fi', file);
  await page.waitForFunction(() => typeof allData !== 'undefined' && allData.length > 0, null, { timeout: 600000 });
  await page.waitForTimeout(500);
  const auto = await page.evaluate(() => ({ CAL: JSON.parse(JSON.stringify(CAL)), toc: tocResult && tocResult.tocDepth }));
  if (af) {
    await page.evaluate(([af, a100]) => { CAL.freePipe = +af; CAL.bonded = +a100; CAL.locked = true; CAL.source = 'manual'; runAnalysis(); }, [af, a100]);
    await page.waitForTimeout(300);
  }
  const r = await page.evaluate(() => ({
    vendor: detectedVendor, CAL: JSON.parse(JSON.stringify(CAL)), notes: parseNotes, hasVDL,
    wf: curveMapping && curveMapping.wfSourceName, du: depthUnitFile,
    toc: tocResult ? { depth: tocResult.tocDepth, conf: tocResult.confidence } : null,
    casingOD: lastParsed && lastParsed.casingOD, cbl: curveMapping && curveMapping.cblCurve && curveMapping.cblCurve.name, biRef: curveMapping && curveMapping.biCurve && curveMapping.biCurve.name, nWave: allData.filter(d=>d.waveform&&d.waveform.length>=8).length, waveLen: (allData.find(d=>d.waveform)||{waveform:[]}).waveform.length,
    rows: allData.map(d => [d.depth, d.cblRaw, d.cbl, d.bondIndex, d.cblClass, d.interpretation, d.vdlClass || null, d.bi == null ? null : d.bi])
  }));
  r.auto = auto; r.errors = errs;
  require('fs').writeFileSync(out, JSON.stringify(r)); await browser.close();
  console.log(JSON.stringify({ casingOD: r.casingOD, cbl: r.cbl, biRef: r.biRef, nWave: r.nWave, waveLen: r.waveLen, vendor: r.vendor, CAL: r.CAL, autoCAL: auto.CAL, autoTOC: auto.toc, toc: r.toc, n: r.rows.length, hasVDL: r.hasVDL, wf: r.wf, du: r.du, errors: errs, notes: r.notes }, null, 1));
})();
