/* Runs a published design that prints its safety factors depth by depth (benchmarks/stresscheck-mp4-12c.json) through the
   app, and compares at every printed depth. Shared by benchmark-published.js and run-tests.js. */
const pct = (a, b) => 100 * (a - b) / b;
const run = (page, MP, strings, over = {}) => page.evaluate(({ MP, strings, over }) => {
  ["dfBurst", "dfCollapse", "dfTension", "dfVME"].forEach(i => document.getElementById(i).value = 1);
  well.survey = MP.survey; PATH = null; RUN_T = null; well.targets = []; well.seats = null; well.interp = "psi"; well.formations = MP.formations; well.bending = true;
  well.geo = { surfC: (MP.tempF[0][1] - 32) / 1.8, gradC: 2.25, pts: MP.tempF.map(q => [q[0], (q[1] - 32) / 1.8]) };
  const sel = document.getElementById("scCollBasis"), keep = sel.value; sel.value = "api";
  well.strings = strings.map(x => ({ name: x.name, role: x.name, od: x.od, top: x.top, shoe: x.shoe, toc: x.toc, mw: x.mwPpg / 8.345, nextTD: x.nextTD, sections: [{ to: x.shoe, od: x.od, hole: x.hole, wt: x.wt, grade: x.grade }] }));
  const out = well.strings.map((st, i) => { const x = strings[i], l = x.lc; normalizeString(st); Object.assign(st.lc, MP.common, l, over); st.lc._auto = {};
    if (l.lvl != null) { st.lc.lostDepth = st.shoe; st.lc.lostPore = (tvdAt(st.shoe) - tvdAt(l.lvl)) * l.lostMW * PSI(1, 1); }
    if (l.sitp) { st.lc.leakResDepth = 0; st.lc.leakResP = l.sitp; }
    const e = evaluateString(st), q = e.res, ax = [...q.axial.filter(c => !/^Service/.test(c.name)), ...(q.service || [])];
    return { wt: st.sections[0].wt, z: e.zArr, lists: [q.burst, q.collapse, ax].map(v => v.map(c => [c.name, c.sf])).concat([[["", q.vme.sf]]]) }; });
  sel.value = keep; return out;
}, { MP, strings, over });
// value on one side of a depth; a table prints a depth twice where a factor steps
const at = (zs, a, z, side) => { const c = zs.map((v, i) => i).filter(i => side > 0 ? zs[i] >= z - 0.001 && zs[i] <= z + 0.0251 : zs[i] <= z + 0.001 && zs[i] >= z - 0.0251);
  if (c.length) return a[side > 0 ? c[c.length - 1] : c[0]]; if (z >= zs[zs.length - 1]) return a[zs.length - 1]; if (z <= zs[0]) return a[0];
  let i = 0; while (i < zs.length - 2 && zs[i + 1] <= z) i++; const t = (z - zs[i]) / (zs[i + 1] - zs[i]); return 1 / ((1 - t) / a[i] + t / a[i + 1]); };
const compare = (strings, res) => strings.map((x, i) => { const o = { d: [[], [], [], []], pub: [99, 99, 99, 99], app: [99, 99, 99, 99], comp: [], far: [] };
  x.published.forEach((w, k) => { const z = w[0], up = k && x.published[k - 1][0] === z, dn = k < x.published.length - 1 && x.published[k + 1][0] === z; if (up && dn) return;
    const side = up || !k ? 1 : -1;
    res[i].lists.forEach((L, j) => { const p = w[j + 1][0]; if (Math.abs(p) >= 20) return; const v = Math.min(...L.map(c => at(res[i].z, c[1], z, side)));
      if (p < 0) { o.comp.push(-p / v); return; }
      const d = pct(v, p); o.d[j].push(d); if (Math.abs(d) > 2) o.far.push([x, z, j, p, v, d]); o.pub[j] = Math.min(o.pub[j], p); o.app[j] = Math.min(o.app[j], v); }); });
  return o; });
module.exports = { run, compare };
