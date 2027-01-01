#!/usr/bin/env node
/* Benchmark: BASIRA EDM against published results of commercial software.
   Data and source links are in test/benchmarks/*.json. Every BASIRA value is read from the running app
   (headless Chromium); "v4.0" and "v4.1" columns use the app with the later options switched off. Writes
   test/BENCHMARK-REPORT.md. It measures agreement; it does not gate on it (run-tests.js does).
   Run:  npm run benchmark */
const fs = require("fs"), path = require("path");
const { openApp } = require("./harness"), depth = require("./depth-compare");
const load = f => JSON.parse(fs.readFileSync(path.join(__dirname, "benchmarks", f), "utf8"));

const FT = 3.28084, PPG = 8.3454, DEG = Math.PI / 180;
const G_PPG = 9.80665 / 6.894757293 / FT / PPG;               // psi/ft per ppg
const f = (v, d = 0) => v == null || !Number.isFinite(v) ? "—" : Number(v).toLocaleString("en-US", { minimumFractionDigits: d, maximumFractionDigits: d });
const pct = (a, b) => 100 * (a - b) / b;
const sgn = (v, d = 1) => { const t = v.toFixed(d); return +t === 0 ? (0).toFixed(d) : (v > 0 ? "+" : "") + t; };
const stat = a => ({ n: a.length, mean: a.reduce((s, x) => s + x, 0) / a.length, max: a.reduce((m, x) => Math.abs(x) > Math.abs(m) ? x : m, 0) });
const table = (head, rows) => [`| ${head.join(" | ")} |`, `|${head.map(() => "---").join("|")}|`, ...rows.map(r => `| ${r.join(" | ")} |`)].join("\n");
const range = a => { const lo = sgn(Math.min(...a), 0), hi = sgn(Math.max(...a), 0); return lo === hi ? `${lo} %` : `${lo} to ${hi} %`; };
const summary = [];                                            // [what, compared with, points, v4.0, v4.1, v4.2]; the last value is repeated when v4.2 changed nothing
let md = "";
const SF = [["burst", "Burst"], ["collapse", "Collapse"], ["axial", "Axial"], ["triaxial", "Triaxial"]];
const V40 = { svcAx: false, tDerate: false, burstWall: false }, V41 = { caseTemp: false, floatFail: false };

(async () => {
  const { browser, page, errors } = await openApp();
  const E = (fn, a) => page.evaluate(fn, a);

  /* ================= 1. COMPASS ================= */
  md += `## 1. Well path — Landmark COMPASS\n\n`;
  let nSt = 0, worst = 0;
  for (const file of ["compass-remuda-103h.json", "compass-sterling-6h.json"]) {
    const S = load(file);
    const got = await E(({ rows, vs }) => {
      const k = 3.28084; well.strings = []; seedDefaultStrings(); well.targets = []; well.vsAzi = vs;
      setSurvey(rows.map(r => [r[0] / k, r[1], r[2]]));          // the same path a pasted survey takes
      const st = getPath().st, q = 30.48 / 30;
      return rows.map(r => { const m = Math.round(r[0] / k * 100) / 100, i = st.findIndex(s => Math.abs(s.md - m) < 0.006), s = st[i], g = i ? st[i - 1] : null;
        return { tvd: s.tvd * k, n: s.n * k, e: s.e * k, vs: vsOf(s.n, s.e) * k, dls: g ? g.dls * q : 0, build: g ? g.build * q : 0, turn: g ? g.turn * q : 0 }; });
    }, { rows: S.rows, vs: S.vsAzimuth });
    const o = S.rows[0], g0 = got[0], z = S.tieIn ? [o[3] - g0.tvd, o[4] - g0.n, o[5] - g0.e, o[6] - g0.vs] : [0, 0, 0, 0];
    const d = { tvd: [], n: [], e: [], vs: [], dls: [], build: [], turn: [] };
    S.rows.forEach((r, i) => { const g = got[i];
      d.tvd.push(g.tvd + z[0] - r[3]); d.n.push(g.n + z[1] - r[4]); d.e.push(g.e + z[2] - r[5]); d.vs.push(g.vs + z[3] - r[6]);
      if (i && r[0] - S.rows[i - 1][0] >= 20) { d.dls.push(g.dls - r[7]); d.build.push(g.build - r[8]); if (r[1] > 5) d.turn.push(g.turn - r[9]); } });
    nSt += S.rows.length; ["tvd", "n", "e", "vs"].forEach(k => worst = Math.max(worst, Math.abs(stat(d[k]).max)));
    const row = (name, k, u) => [name, d[k].length, (d[k].reduce((s, x) => s + Math.abs(x), 0) / d[k].length).toFixed(3) + u, Math.abs(stat(d[k]).max).toFixed(3) + u];
    md += `**${S.well}** — ${S.software}. ${S.rows.length} stations to ${f(S.rows[S.rows.length - 1][0])} ft MD. [Source](${S.source})\n\n` +
      table(["Quantity", "Points", "Mean difference", "Largest difference"], [row("TVD", "tvd", " ft"), row("North", "n", " ft"), row("East", "e", " ft"), row("Vertical section", "vs", " ft"), row("Dogleg severity", "dls", " °/100 ft"), row("Build rate", "build", " °/100 ft"), row("Turn rate (inc > 5°)", "turn", " °/100 ft")]) + "\n\n";
    if (S.tieIn) md += `The report starts at a ${f(S.tieIn)} ft sidetrack tie-in. BASIRA has no tie-in input, so positions are compared from that point.\n\n`;
    if (S.targets) {
      const t = await E(T => { const k = 3.28084; return T.map(t => { const m = targetMiss({ tvd: t.tvd / k, n: t.n / k, e: t.e / k, radius: 0 }); return { miss: m.miss * k, md: m.md * k }; }); }, S.targets);
      md += table(["Target", "COMPASS miss ft", "at MD ft", "BASIRA miss ft", "at MD ft"], S.targets.map((q, i) => [q.name, q.compassMiss.toFixed(2), f(q.compassMD, 1), t[i].miss.toFixed(2), f(t[i].md, 1)])) + "\n\n";
      summary.push(["Target miss, horizontal well", "COMPASS", t.length, "thousands of ft off (v4.0 report)", `within ${Math.max(...t.map((q, i) => Math.abs(q.miss - S.targets[i].compassMiss))).toFixed(2)} ft`]);
    }
  }
  summary.unshift(["Well path: TVD, N, E, vertical section", "COMPASS", `${nSt} stations`, `within ${worst.toFixed(2)} ft`, `within ${worst.toFixed(2)} ft`]);
  md += `Rates are compared on intervals of 20 ft or more: COMPASS also prints interpolated target points a few feet apart with angles rounded to 0.01°.\n\n`;

  /* ================= 2. StressCheck, depth by depth ================= */
  const O = load("stresscheck-oxy-blanket.json"), I = O.inputs;
  const rat = await E(L => L.map(p => { const q = pipeOf(p[0], p[1]), y = GRADES[p[2]].yp; return { b: burstRating(q.od, q.id, y), c: collapseRating(q.od, q.id, y, 0).p, y: bodyYield(q.od, q.id, y) }; }), O.designLimitPlots.map(p => p.pipe));
  const rd = [];
  md += `## 2. Depth by depth — Landmark StressCheck\n\n**${O.well}** — ${O.software}. ${O.note} [Source](${O.source})\n\n### Pipe ratings\n\n` +
    table(["Pipe", "Burst StressCheck", "BASIRA", "Collapse StressCheck", "BASIRA", "Body yield klbf StressCheck", "BASIRA"], O.designLimitPlots.map((p, i) => { const r = rat[i]; rd.push(pct(r.b, p.burst), pct(r.y, p.yield)); if (p.collapse) rd.push(pct(r.c, p.collapse));
      return [`${p.pipe[0]}" ${p.pipe[1]}# ${p.pipe[2]}`, f(p.burst), f(r.b), p.collapse ? f(p.collapse) : "HC (proprietary)", p.collapse ? f(r.c) : "—", f(p.yield / 1000), f(r.y / 1000)]; })) + `\n\n${O.designLimitNote}\n\n`;
  summary.push(["Pipe ratings: burst, collapse, yield", "StressCheck", rd.length, `within ${Math.abs(stat(rd).max).toFixed(1)} %`, `within ${Math.abs(stat(rd).max).toFixed(1)} % (plot reading)`]);

  /* The whole string is run in the app: well path, muds, slurry, test pressure and options as printed. The report does
     not print the pore-pressure table, so the pore pressure entered is the external-pressure column itself. */
  const oxy = await E(({ rows, I, V40 }) => {
    const k = 3.28084, s = p => p / 8.3454, out = [];
    let lo = 0, hi = 5; const path = a => { const r = [[0, 0, 0], [200, a, 0], [I.kopMD - 200, a, 0], [I.kopMD, 0, 0]]; for (let m = I.kopMD + 100; m <= I.shoeMD; m += 100) r.push([m, (m - I.kopMD) / 10, 0]); return r.map(x => [x[0] / k, x[1], x[2]]); };
    for (let j = 0; j < 50; j++) { const m = (lo + hi) / 2; well.survey = path(m); if (tvdAt(I.kopMD / k) * k > I.kopTVD) lo = m; else hi = m; }
    well.targets = []; well.seats = null; well.interp = "psi"; well.geo = { surfC: (80 - 32) / 1.8, gradC: 0.8 / 1.8 * k };          // 80 °F + 0.8 °F/100 ft → the printed 178–182 °F
    for (const des of ["A", "B"]) {
      const R = rows.filter(r => r[0] === des), pp = new Map();
      R.forEach(r => { const v = tvdAt(r[1] / k); pp.set(Math.round(v * 100) / 100, [v, r[9] / PSI(1, v), 1.6]); });
      const t = [...pp.values()].sort((a, b) => a[0] - b[0]); well.formations = [[0, t[0][1], 1.6], [1000, t[0][1], 1.6], ...t];
      well.strings = [{ name: "Intermediate", role: "Intermediate", od: I.od, top: 0, shoe: I.shoeMD / k, toc: I.tocFt / k, mw: s(I.mudAtShoePpg), nextTD: I.shoeMD / k, sections: [{ to: I.shoeMD / k, od: I.od, wt: I.wt, grade: I.grade, hole: 9.875 }] }];
      const st = normalizeString(well.strings[0]);
      Object.assign(st.lc, { kick: false, evac: false, lost: false, leak: false, cmt: false, rih: false, svc: true, test: true, testP: I.testPsi, testMW: s(I.testMudPpg), cmtW: s(I.leadSlurryPpg), cmtDispl: s(I.displacementPpg), extProfile: "fluid_pp", extMixW: s(8.33) });
      if (des === "B") Object.assign(st.lc, { cmtTailW: s(13.2), cmtTailLen: 5909 / k });
      ["testP", "testMW", "cmtDispl"].forEach(q => delete (st.lc._auto || {})[q]);
      const run = opt => { Object.assign(st.lc, opt); const e = evaluateString(st), c = e.res.burst.find(x => x.name === "Pressure test");
        // the first printed depth is the top of the entered pore data, so read it from the two stations below it
        const lin = (arr, m) => { let j = Math.max(1, e.zArr.findIndex(z => z >= m - 1e-6)); if (e.zArr[j - 1] < R[0][1] / k - 1e-6) j++; const a = e.zArr[j - 1], b = e.zArr[j], q = (m - a) / (b - a || 1); return arr[j - 1] + q * (arr[j] - arr[j - 1]); };
        return R.map(r => { const m = r[1] / k, p = pipeOf(I.od, I.wt), y = GRADES[I.grade].yp * yieldFactor(st, m), pi = c.c.pi(m), pe = c.c.pe(m), sb = bendingStress(+I.od, Math.min(m, I.shoeMD / k - 0.3)), As = Math.PI / 4 * (p.od * p.od - p.id * p.id), F = lin(c.c.ax, m);
          const vm = st.lc.svcAx ? triaxialParts(p.od, p.id, pi, pe, F, sb, st.lc.burstWall).vme : Math.max(vmeStress(p.od, p.id, pi, pe, F + sb * As), vmeStress(p.od, p.id, pi, pe, F - sb * As));
          return { pi, pe, F, T: tempCAt(tvdAt(m)) * 1.8 + 32, B: burstRating(p.od, p.id, y) / (pi - pe), A: bodyYield(p.od, p.id, y) / (Math.abs(F) + sb * As), X: y / vm }; }); };
      const old = run(V40), now = run({ svcAx: true, tDerate: true, burstWall: true });
      R.forEach((r, i) => out.push({ r, old: old[i], now: now[i] }));
    }
    return out;
  }, { rows: O.rows, I, V40 });
  const cmp = { B: [5, "Burst"], A: [6, "Axial"], X: [4, "Triaxial"] }, dOld = { B: [], A: [], X: [] }, dNow = { B: [], A: [], X: [] }, dF = [], dP = []; let exact = 0;
  const rowsO = oxy.map(({ r, old, now }) => { dF.push(now.F - r[2]); dP.push(now.pi - r[8]);
    for (const k in cmp) { dOld[k].push(pct(old[k], r[cmp[k][0]])); dNow[k].push(pct(now[k], r[cmp[k][0]])); if (Math.abs(now[k] - r[cmp[k][0]]) <= 0.0101) exact++; }
    return [r[0], f(r[1]), f(r[2]), f(now.F), r[5].toFixed(2), old.B.toFixed(2), now.B.toFixed(2), r[6].toFixed(2), old.A.toFixed(2), now.A.toFixed(2), r[4].toFixed(2), old.X.toFixed(2), now.X.toFixed(2)]; });
  md += `### Pressure test of the 7-5/8" string\n\nThe string is run in the app with the printed path, muds, slurry and test pressure. The v4.1 formulas for yield deration, triaxial stress and load-case axial force were worked out from this same table, so it shows how well they reproduce StressCheck, not how well they predict it. The numbers fit only with Temperature Deration and Use Burst Wall Thickness in Triaxial both on; the report does not print those settings. The report does not print the pore-pressure table, so the external-pressure column was entered as pore pressure. SC = StressCheck.\n\n` +
    table(["Design", "MD ft", "Axial lbf SC", "v4.1", "Burst SC", "v4.0", "v4.1", "Axial SF SC", "v4.0", "v4.1", "Triaxial SC", "v4.0", "v4.1"], rowsO) + "\n\n" +
    table(["", "v4.0 against StressCheck", "v4.1 against StressCheck"], Object.keys(cmp).map(k => { const a = stat(dOld[k]), b = stat(dNow[k]); return [cmp[k][1], `mean ${sgn(a.mean)} %, largest ${sgn(a.max)} %`, `mean ${sgn(b.mean, 2)} %, largest ${sgn(b.max, 2)} %`]; })) +
    `\n\n${exact} of ${oxy.length * 3} safety factors agree with the printed value to ±0.01. Axial force agrees within ${f(Math.abs(stat(dF).max))} lbf and internal pressure within ${Math.abs(stat(dP).max).toFixed(1)} psi.\n\n`;
  for (const k in cmp) summary.push([`${cmp[k][1]} SF, 7-5/8" string (used to derive the formulas)`, "StressCheck", oxy.length, `mean ${sgn(stat(dOld[k]).mean)} %`, `mean ${sgn(stat(dNow[k]).mean, 2)} %, largest ${sgn(stat(dNow[k]).max, 2)} %`]);
  summary.push(["Axial force of the load case", "StressCheck", dF.length, `${f(stat(oxy.map(x => x.old.F - x.r[2])).mean)} lbf off`, `within ${f(Math.abs(stat(dF).max))} lbf`]);

  /* ================= 3. CasingSeat ================= */
  const W = load("landmark-eshqurbon-2.json"), wp = W.wellpath, Rb = 98.4 / 3 / DEG, cs = W.casingSeat;
  let lo = 60 * DEG, hi = 89 * DEG; for (let j = 0; j < 100; j++) { const t = (lo + hi) / 2; if (wp.kopMD + Rb * Math.sin(t) + (wp.tdMD - wp.kopMD - t * Rb) * Math.cos(t) > wp.tdTVD) lo = t; else hi = t; }
  const hold = lo / DEG, sv = [[0, 0]]; for (let a = 0; a < hold; a += 3) sv.push([wp.kopMD + a / 3 * 98.4, a]); sv.push([wp.kopMD + hold / 3 * 98.4, hold], [wp.tdMD, hold]);
  const survey = sv.map(r => [r[0] / FT, r[1], wp.azimuth]), typed = W.poreFracPsi.map(r => [r[0] / FT, r[1] / G_PPG / r[0] / PPG, r[2] / G_PPG / r[0] / PPG]);
  const seats = await E(({ survey, typed, I, wpRows, tdTVD, topdown }) => {
    const k = 3.28084, set = (id, v) => { const e = document.getElementById(id); if (e.type === "checkbox") e.checked = v; else e.value = v; };
    well.survey = survey; well.targets = []; well.manualShoes = null; well.formations = typed; well.strings = []; seedDefaultStrings();
    set("csTD", tdTVD / k); set("csMinSurf", I.firstShoeFt / k); set("csTrip", I.overbalanceMarginPpg / 8.3454); set("csKickMargin", I.fracMarginPpg / 8.3454); set("csKI", I.kickIntensityPpg / 8.3454); set("csDiffLimit", I.stickingLimitPsi);
    set("csEnforceDS", true); set("csGasGrad", 0.1); set("csProdOD", "7"); set("csNstr", "0"); set("csMethod", "bottomup"); set("csKickBasis", "volume"); set("csMinKT", I.influxBbl);
    const run = (interp, base) => { well.interp = interp; set("csKIBase", base); runCasingSeat(); return well.seats.list.map(s => ({ md: mdAt(s.shoe) * k, mud: s.mud * 8.3454, gov: s.gov })); };
    const old = run("emw", "mud"), now = run("psi", "pore");
    // CasingSeat's own top-down programme, one hole at a time: from its shoe, with its bit, how deep does BASIRA allow?
    const p = { ...seatParams(), minKT: topdown.influxBbl };
    const step = topdown.shoesMD.slice(0, -2).map((m, i) => { const S = tvdAt(m / k); let z = S + 5; while (z < tdTVD / k && (c => c.kick && c.ds)(seatOK(S, z, p, topdown.holes[i]))) z += 0.5; return mdAt(z) * k; });
    return { old, now, step, path: wpRows.map(r => { const q = pathAt(r[0] / k); return [q.tvd * k, Math.hypot(q.n, q.e) * k]; }) };
  }, { survey, typed, I: cs.inputs, wpRows: wp.rows, tdTVD: wp.tdTVD, topdown: cs.topDown });
  const sd = cs.shoesMD.map((z, i) => seats.now[i] ? pct(seats.now[i].md, z) : NaN), same = seats.now.length === cs.shoesMD.length;
  const stepD = seats.step.map((z, i) => pct(z, cs.topDown.shoesMD[i + 1]));
  md += `## 3. Casing seats — Landmark CasingSeat\n\n**${W.well}** — ${W.software}, option ${cs.option}. [Source](${W.source})\n\nInputs typed as in CasingSeat: overbalance margin 0.5 ppg, fracture margin 0.5 ppg, kick intensity 0.5 ppg, 20 bbl influx, sticking limit 2,000 psi, first shoe 574 ft. ${wp.note} Its rows agree within ${Math.max(...wp.rows.map((r, i) => Math.max(Math.abs(r[2] - seats.path[i][0]), Math.abs(r[3] - seats.path[i][1])))).toFixed(2)} ft.\n\n` +
    table(["String", "CasingSeat shoe ft MD", "v4.1", "Δ %", "Mud ppg CasingSeat", "v4.1"], cs.shoesMD.map((z, i) => [["24\"", "20\"", "13-3/8\"", "9-5/8\"", "7\""][i], f(z, 1), f(seats.now[i] && seats.now[i].md), sgn(sd[i]), cs.mudAtShoePpg[i].toFixed(2), i ? seats.now[i - 1].mud.toFixed(2) : "—"])) +
    `\n\nv4.0 gave ${seats.old.length} strings for the same inputs, at ${seats.old.map(s => f(s.md)).join(", ")} ft. Two definitions were behind it and are now CasingSeat's: kick intensity is added to pore pressure, not to the mud weight, and pressure, not EMW, is interpolated between table rows. The 20" shoe depends on the drill string and gas properties behind the 20 bbl kick, which the report does not print.\n\n` +
    `**Top-down, one hole at a time.** ${cs.topDown.note}\n\n` + table(["From shoe ft MD", "Bit", "CasingSeat next shoe ft MD", "v4.1", "Δ %"], seats.step.map((z, i) => [f(cs.topDown.shoesMD[i], 1), `${cs.topDown.holes[i]}"`, f(cs.topDown.shoesMD[i + 1], 1), f(z), sgn(stepD[i])])) + "\n\n";
  summary.push(["Casing programme, same inputs typed", "CasingSeat", 1, `${seats.old.length} strings against ${cs.shoesMD.length}`, same ? `${cs.shoesMD.length} strings; 13-3/8" and 9-5/8" within ${Math.max(Math.abs(sd[2]), Math.abs(sd[3])).toFixed(1)} %, 20" ${sgn(sd[1], 0)} %` : `${seats.now.length} strings`]);
  summary.push(["Top-down hole lengths", "CasingSeat", stepD.length, "—", `${range(stepD)} in depth`]);

  /* ================= 4 and 5. Whole strings ================= */
  const designs = async (S, cfg) => E(({ S, cfg, V40, V41 }) => {
    const k = 3.28084, m = v => v / k, s = p => p / 8.3454; well.survey = cfg.survey; well.formations = cfg.formations; well.interp = "psi"; well.seats = null; well.manualShoes = null; well.targets = []; well.geo = cfg.geo;
    document.getElementById("csGasGrad").value = 0.1;
    well.strings = S.map(x => ({ name: x.name, role: x.name, od: x.od, top: m(x.top), shoe: m(x.shoe), toc: m(x.toc), mw: s(x.mw), nextTD: m(x.nextTD), sections: [{ to: m(x.shoe), od: x.od, wt: x.wt, grade: x.grade, hole: x.hole }] }));
    well.strings.forEach(normalizeString); renumberRoles(); syncChain();
    well.strings.forEach((st, i) => { const x = S[i], lc = st.lc; fillLCDefaults(st); lc._auto = {}; fillLCDefaults(st);
      Object.assign(lc, { kick: false, disp: false, lost: false, leak: false, cmt: false, greenAx: false, op: false, evac: true, svc: true, svcDT: 0, cmtW: s(x.lead) });
      if (x.tail) { lc.cmtTailW = s(x.tail); lc.cmtTailLen = m(x.tailLen); }
      const c = x.lc; for (const q in c) { lc[q] = c[q]; delete lc._auto[q]; } });
    const run = opt => well.strings.map((st, i) => { Object.assign(st.lc, S[i].opt, opt); const e = evaluateString(st), r = e.res; const g = q => { const w = governing(e, q); return `${w.name} @ ${Math.round(w.z * k).toLocaleString("en-US")} ft`; };
      return { burst: r.mins.burst, collapse: r.mins.collapse, axial: r.mins.axial, triaxial: r.mins.vme, g: { burst: g("burst"), collapse: g("collapse"), axial: g("axial"), triaxial: g("vme") }, top: Object.fromEntries(r.burst.map(c => [c.name, c.load[0]])), shoe: Object.fromEntries(r.burst.map(c => [c.name, c.load[c.load.length - 1]])) }; });
    const old = run({ ...V40, collProfile: "fluid" }), v41 = run({ ...V41 }), now = run({}), nw = run({ burstWall: false });
    // axial force of single load cases at given depths, bending added on the plotted side, klbf
    const force = opt => (cfg.plotted || []).map(([i, name, md, free, bend]) => { const st = well.strings[i]; Object.assign(st.lc, S[i].opt, opt); const e = force.c[i + JSON.stringify(opt)] ||= evaluateString(st);
      const toc = Math.min(st.toc, st.shoe), z = e.zArr, ok = z.map((v, j) => j).filter(j => (z[j] < toc - 1e-6) === free), j = ok.reduce((b, q) => Math.abs(z[q] - md / k) < Math.abs(z[b] - md / k) ? q : b, ok[0]);
      const c = [...e.res.burst, ...e.res.collapse, ...e.res.axial].find(x => x.name === name).c, p = pipeAt(st, z[j]), As = Math.PI / 4 * (p.od * p.od - p.id * p.id), dz = (z[j] - md / k) * k;
      const F = (c.ax ? c.ax[j] : c.f(z[j])) + p.wt * (tvdAt(z[j]) - tvdAt(Math.min(md / k, st.shoe))) * k;      // to the exact depth along the weight line
      return (F + bend * bendingStress(p.od, Math.min(z[j], well.survey[well.survey.length - 2][0] - 0.3)) * As) / 1000; }); force.c = {};
    const ax = { v41: force({ ...V41 }), now: force({}) };
    return { old, v41, now, nw, ax };
  }, { S, cfg, V40, V41 });

  const sc = W.stressCheck, sg = p => p / PPG;
  const esh = sc.strings.map((x, i) => { const drill = x.name !== "Production"; return { ...x,
    lc: { disp: drill, dispFracMOE: 0, dispGasGrad: 0.1, dispInterface: 0, lostH2O: drill, lostH2OMOE: 0, lostH2OInterface: x.shoe / FT, test: true, testP: 1000, greenCmt: i > 0, greenP: 1000, greenLead: sg(x.lead), leak: !drill, daB: drill, daMW: sg(x.nextMud), daECD: sg(0.3), drillAhead: drill, cmt: true,
      rih: true, rihSpeed: x.rih, op: x.overpull, opF: x.overpullLbf, postCmt: true, greenAx: i > 0, greenAxP: 1000, extProfile: "mud_mix", extMixW: sg(8.33),
      ...(drill ? {} : { leakResDepth: 14890 / FT, leakGasGrad: 0.1, leakPkrMW: sg(8.6), leakResP: 10.51 * G_PPG * 5239.6 }) },
    opt: { svcAx: true, caseTemp: true, floatFail: sc.floatFailed[i], tDerate: sc.tDerate[i], burstWall: sc.burstWall[i], collProfile: "mud_slurry" } }; });
  const ed = await designs(esh, { survey, formations: typed, geo: { surfC: (sc.temperature.surfaceF - 32) / 1.8, mudZ: sc.temperature.mudlineFt / FT, mudC: (sc.temperature.mudlineF - 32) / 1.8, gradC: (sc.temperature.tdF - sc.temperature.mudlineF) / (wp.tdTVD - sc.temperature.mudlineFt) / 1.8 * 100 * FT }, plotted: sc.plottedAxial.rows });
  const acc = { old: {}, v41: {}, now: {} }; SF.forEach(([k]) => { for (const v in acc) acc[v][k] = []; });
  const tblE = sc.strings.map((x, i) => [`${x.od}" ${x.wt}# ${x.grade}`, ...SF.flatMap(([k]) => { for (const v in acc) acc[v][k].push(pct(ed[v][i][k], x.SF[k])); return [x.SF[k].toFixed(2), ed.v41[i][k].toFixed(2), ed.now[i][k].toFixed(2)]; })]);
  md += `## 4. Complete strings — Landmark StressCheck well summary\n\n**${W.well}**, ${sc.option}. Load cases, muds, slurries, tops of cement, running speeds, 1,000 psi tests and overpull as given in the report. External profiles: mud and cement mix-water for burst, mud and cement slurry for collapse.\n\n**This is a fit, not a prediction.** The v4.2 rules for load-case temperature, running in hole and the failed float were worked out from the load plots of these same four strings, so the table shows how well they reproduce StressCheck here. The checks on data that played no part are the Marathon string below and sections 5 and 6.\n\nNot printed in the report:\n\n${sc.assumed.map(x => "- " + x).join("\n")}\n\nThe v4.1 and v4.2 columns use the same inputs. SC = StressCheck.\n\n` +
    table(["String", ...SF.flatMap(([, n]) => [n + " SC", "v4.1", "v4.2"])], tblE) + "\n\n" +
    table(["Triaxial", ...sc.strings.map(x => x.od + '"')], [["StressCheck", ...sc.strings.map(x => x.SF.triaxial.toFixed(2))], ["Burst wall in StressCheck", ...sc.burstWall.map(b => b ? "on" : "off")], ["v4.2, same setting", ...ed.now.map(r => r.triaxial.toFixed(2))], ["v4.2, nominal wall", ...ed.nw.map(r => r.triaxial.toFixed(2))]]) +
    `\n\n${sc.burstWallNote}\n\n**What still differs.** ${sc.residualNote}\n\nGoverning triaxial cases in v4.2: ${sc.strings.map((x, i) => `${x.od}" ${ed.now[i].g.triaxial}`).join("; ")}.\n\n`;
  const pa = sc.plottedAxial, dA = v => pa.rows.map((r, i) => ed.ax[v][i] - r[5]), rms = a => Math.sqrt(a.reduce((q, x) => q + x * x, 0) / a.length), near = (a, t) => a.filter(x => Math.abs(x) <= t).length;
  md += `### Axial force of each load case\n\n${pa.note}\n\n` + table(["String", "Case", "MD ft", "Pipe", "StressCheck plot klbf", "v4.1", "v4.2"], pa.rows.map((r, i) => [`${sc.strings[r[0]].od}"`, r[1], f(r[2]), r[3] ? "free" : "cemented", r[5].toFixed(0), ed.ax.v41[i].toFixed(0), ed.ax.now[i].toFixed(0)])) +
    `\n\nRoot-mean-square difference ${rms(dA("v41")).toFixed(0)} klbf in v4.1 and ${rms(dA("now")).toFixed(0)} klbf in v4.2; ${near(dA("now"), 10)} of ${pa.rows.length} points are within 10 klbf, the largest difference is ${sgn(stat(dA("now")).max, 0)} klbf. ${pa.remark}\n\n`;
  summary.push(["Axial force of single load cases, Eshqurbon-2 (used to derive the rules)", "StressCheck", pa.rows.length, "—", `RMS ${rms(dA("v41")).toFixed(0)} klbf`, `RMS ${rms(dA("now")).toFixed(0)} klbf`]);
  const lr = sc.plottedBurstLoads.map(p => [`${sc.strings[p.string].od}"`, p.case, p.at, f(p.psi), f(ed.now[p.string][p.at][p.case])]), ld = sc.plottedBurstLoads.map(p => ed.now[p.string][p.at][p.case] - p.psi);
  md += `### Burst load lines\n\n` + table(["String", "Case", "At", "StressCheck plot psi", "BASIRA psi"], lr) + `\n\n${sc.plotNote}\n\n`;
  SF.forEach(([k, n]) => summary.push([`${n} SF, Eshqurbon-2 strings (used to derive the v4.2 rules)`, "StressCheck", 4, range(acc.old[k]), range(acc.v41[k]), range(acc.now[k])]));
  summary.push(["Burst load lines", "StressCheck", ld.length, `within ${f(Math.abs(stat(ld).max))} psi`, `within ${f(Math.abs(stat(ld).max))} psi`]);

  /* ---- the same rules on another operator's plots: one fitted temperature, the rest predicted ---- */
  const M = load("stresscheck-marathon.json"), ms = M.string, mt = M.temperature;
  const mar = await E(({ M, ms, mt }) => { const k = 3.28084, s = p => p / 8.3454, sv = [[0, 0, 0], [ms.kopFt / k, 0, 0]]; for (let a = 10; a <= 90; a += 10) sv.push([(ms.kopFt + a * 10) / k, a, 0]); sv.push([ms.tdMD / k, 90, 0]);
    well.survey = sv; well.targets = []; well.seats = null; well.manualShoes = null; well.interp = "psi"; const pf = (M.topPsi["Displacement to gas"] + 0.1 * ms.tdTVD) / PSI(1, ms.tdTVD / k); well.formations = [[0, pf, pf + 1], [4000, pf, pf + 1]]; well.geo = { surfC: (mt.surfaceF - 32) / 1.8, gradC: (mt.tdF - mt.surfaceF) / 1.8 / (ms.tdTVD / k) * 100 };
    const P = M.topPsi, shoe = ms.shoeFt / k;
    well.strings = [{ name: "Production", role: "Production", od: ms.od, top: 0, shoe, toc: ms.tocFt / k, mw: s(ms.mudPpg), nextTD: ms.tdMD / k, sections: [{ to: shoe, od: ms.od, wt: ms.wt, grade: ms.grade, hole: ms.hole }] }];
    const st = normalizeString(well.strings[0]), W = 1.0; fillLCDefaults(st);
    Object.assign(st.lc, { kick: false, lost: false, leak: false, svc: true, svcDT: 0, svcAx: true, caseTemp: true, floatFail: false, tDerate: false, burstWall: false, extProfile: "mud_mix", extMixW: s(8.33), collProfile: "fluid", collExtMW: s(ms.mudPpg), cmtW: s(ms.slurryPpg), cmtDispl: s(ms.mudPpg), postCmt: true,
      test: true, testP: P["Pressure test"], testMW: W, stim: true, stimP: P["Stimulation surface leak"], stimFluid: W, inj: true, injP: P["Injection down casing"], injFluid: W, evac: true, evacLevel: ms.mudLevelFt / k, evacMW: s(ms.mudPpg), disp: true, dispGasGrad: 0.1, dispInterface: 0, dispFracMOE: 9 });
    st.lc.dispInflux = ms.tdMD / k; st.lc._auto = {};
    const run = o => { Object.assign(st.lc, o); const e = evaluateString(st), all = [...e.res.burst, ...e.res.collapse, ...e.res.axial]; return M.rows.map(([n, z]) => { const c = (all.find(x => x.name === n) || { c: {} }).c, j = e.zArr.reduce((b, v, i) => Math.abs(v - z / k) < Math.abs(e.zArr[b] - z / k) ? i : b, 0); return c.pi ? { F: (c.ax ? c.ax[j] : c.f(e.zArr[j])) / 1000, p: c.pi(e.zArr[j]) } : null; }); };
    return { now: run({}), v41: run({ caseTemp: false }) }; }, { M, ms, mt });
  const mTest = M.rows.map((r, i) => i).filter(i => i > 1 && !/fit/.test(M.rows[i][3])), mD = v => mTest.map(i => mar[v][i].F - M.rows[i][2]);
  md += `### The temperature rules on another operator's plots\n\n**${M.well}** — ${M.software}. [Source](${M.source})\n\n${M.fromPlot} ${mt.note}\n\n` + table(["Case", "MD ft", "Temperature class", "StressCheck plot klbf", "v4.1 (no case temperature)", "v4.2"], M.rows.map((r, i) => [r[0], f(r[1]), r[3] || "—", r[2].toFixed(0), mar.v41[i].F.toFixed(0), mar.now[i].F.toFixed(0)])) +
    `\n\nApart from the fitted point, the largest difference is ${sgn(stat(mD("now")).max, 0)} klbf in v4.2 and ${sgn(stat(mD("v41")).max, 0)} klbf without load-case temperatures. Pressure test, injection and displacement to gas are predictions. Two assignments were changed after seeing this plot, so those rows are not: stimulation surface leak is at bottom-hole temperature, and evacuation of a production string with a liner below it is a drilling load.\n\n` +
    `Two 9-5/8" strings in the same file are cemented to surface, so their lines show the temperature at every depth. Gas-kick temperature change at surface and shoe: ` + M.others.map(o => { const g = (o.topF - o.shoeF) / o.shoeFt / 0.75; return `${o.name} ${sgn(o.topF)} and ${sgn(o.shoeF)} °F`; }).join("; ") + `. Both lines are straight. With the quarter-gradient rule they correspond to a next hole ending at ${M.others.map(o => f(Math.round(o.topF / 0.375 / ((o.topF - o.shoeF) / o.shoeFt / 0.75) / 100) * 100)).join(" and ")} ft TVD; the permit puts the Bone Spring and Wolfcamp targets between 10,548 and 12,213 ft. Lost returns with mud drop is 3 to 5 °F cooler than the other drilling loads on both, which BASIRA does not model.\n\n`;
  summary.push(["Axial force of single load cases, Marathon 7\" string (one temperature fitted)", "StressCheck", mTest.length, "—", `largest ${sgn(stat(mD("v41")).max, 0)} klbf`, `largest ${sgn(stat(mD("now")).max, 0)} klbf`]);

  /* ================= 5. Landmark well not used in development ================= */
  const X = load("landmark-x01.json"), xp = X.path, xL = xp.rows[0][1] / xp.buildTable * 100;
  const xs = [[0, 0, 0], ...Array.from({ length: 17 }, (_, i) => [xp.kopFt + xL * i / 16, xp.rows[0][1] * i / 16, xp.rows[0][2]]), ...xp.rows].map(r => [r[0] / FT, r[1], r[2]]);
  const xrun = (slurry, opt) => designs(X.strings.map((x, i) => ({ ...x, mw: x.sg * PPG, lead: slurry[i] * PPG,
    lc: { test: true, testP: x.test, testMW: x.sg, evac: !!x.mudLevel, ...(x.mudLevel ? { evacLevel: x.mudLevel / FT, evacMW: x.sg } : {}), cmt: true, kick: !!x.kickBbl, ...(x.kickBbl ? { kickVol: x.kickBbl, kickInt: sg(0.5) } : {}),
      greenCmt: true, greenP: x.test, greenLead: slurry[i], greenAx: true, greenAxP: x.test, rih: true, rihSpeed: 1, op: true, opF: 100000, postCmt: true, extProfile: "mud_mix", extMixW: sg(8.33) },
    opt: { svcAx: true, caseTemp: true, floatFail: false, burstWall: false, ...opt } })), { survey: xs, formations: X.poreFracPpg.map(r => [r[0] / FT, sg(r[1]), sg(r[2])]), geo: { surfC: (80 - 32) / 1.8, gradC: 1.5 / 1.8 * FT } });
  const x1 = await xrun(X.strings.map(() => sg(15.8)), { tDerate: true, collProfile: "mud_slurry" }), x2 = await xrun(X.slurrySg, { tDerate: false, collProfile: "fluid" });
  const xq = (k, a) => X.strings.map((x, i) => k === "collapse" && X.solvedCollapse.includes(i) ? null : pct(a[i][k], x.SF[k])).filter(v => v != null), xAll = SF.flatMap(([k]) => xq(k, x2.now));
  md += `## 5. A Landmark well not used in development — ${X.well}\n\n${X.software}. No rule in BASIRA was fitted to it. [Source](${X.source})\n\n${X.printed}\n\n${X.firstRun}\n\n${X.adjusted}\n\n` +
    table(["String", ...SF.flatMap(([, n]) => [n + " published", "first run", "adjusted"])], X.strings.map((x, i) => [`${x.od}" ${x.wt}# ${x.grade}`, ...SF.flatMap(([k]) => [x.SF[k].toFixed(2), x1.now[i][k].toFixed(2), x2.now[i][k].toFixed(2) + (k === "collapse" && X.solvedCollapse.includes(i) ? " (input)" : "")])])) +
    `\n\n${xAll.filter(v => Math.abs(v) < 1.5).length} of the ${xAll.length} factors that were not used as inputs agree within 1.5 %. ${X.residual} v4.1 gives ${x2.v41[4].axial.toFixed(2)} and ${x2.v41[4].triaxial.toFixed(2)} for the liner's axial and triaxial factors with the same inputs, and v4.0 triaxial factors are ${range(xq("triaxial", x2.old))} from the published ones.\n\nGoverning cases: ${X.strings.map((x, i) => `${x.od}" axial ${x2.now[i].g.axial}, triaxial ${x2.now[i].g.triaxial}`).join("; ")}.\n\n`;
  for (const [k, n] of SF) for (const [d, l] of [[x1, "first run"], [x2, "inputs adjusted afterwards"]]) summary.push([`${n} SF, X-01 well (not used in development), ${l}`, "Landmark", xq(k, d.now).length, range(xq(k, d.old)), range(xq(k, d.v41)), range(xq(k, d.now))]);

  const DJ = load("djr-508h.json");
  const dj = DJ.strings.map((x, i) => ({ ...x, lc: { test: i < 2, testP: x.test, testMW: sg(8.33), inj: i === 2, injP: 8000, injFluid: sg(8.3), rih: true, rihSpeed: 2, postCmt: true, op: true, opF: i ? 100000 : 20000, extProfile: i < 2 ? "pore" : "fixed", backup: 9.2 * G_PPG, extMixW: sg(8.33) }, opt: { svcAx: true, tDerate: false, burstWall: false, collProfile: "pore" } }));
  const dd = await designs(dj, { survey: DJ.plan.map(r => [r[0] / FT, r[1], r[2]]), formations: [[0, sg(8.3), sg(12.5)], [2000, sg(8.3), sg(12.5)]], geo: null });
  const first = await designs(dj.map(x => ({ ...x, opt: { ...x.opt, tDerate: true } })), { survey: DJ.plan.map(r => [r[0] / FT, r[1], r[2]]), formations: DJ.printedPore.map(r => [r[0] / FT, sg(r[1]), sg(12.5)]), geo: { surfC: 15.6, gradC: (57.2 - 15.6) / (4851 / FT) * 100 } });
  const cell = (i, k) => [DJ.strings[i].SF[k].toFixed(2), first.now[i][k].toFixed(2), dd.now[i][k].toFixed(2)];
  md += `## 6. A plan from an unnamed program, not used in development — ${DJ.well}\n\n${DJ.role} ${DJ.software}. [Source](${DJ.source})\n\n${DJ.assumed}\n\n` +
    table(["String", "Burst published", "first run", "adjusted", "Triaxial published", "first run", "adjusted", "Collapse published", "first run", "adjusted"], DJ.strings.map((x, i) => [`${x.od}" ${x.wt}# ${x.grade}`, ...cell(i, "burst"), ...cell(i, "triaxial"), ...cell(i, "collapse")])) + `\n\n${DJ.notCompared}\n\n`;
  for (const [k, n] of [["triaxial", "Triaxial"], ["burst", "Burst"], ["collapse", "Collapse"]]) { const q = a => range(DJ.strings.map((x, i) => pct(a[i][k], x.SF[k])));
    summary.push([`${n} SF, DJR well (new data), first run`, "published plan", 3, q(first.old), q(first.v41), q(first.now)], [`${n} SF, DJR well, inputs adjusted afterwards`, "published plan", 3, q(dd.old), q(dd.v41), q(dd.now)]); }

  /* ================= 7. Casing2 ================= */
  const C = load("casing2-ocs-g-3800.json");
  const c2 = await E(({ C }) => {
    const k = 3.28084, s = p => p / 8.3454, I = C.inputs, shoe = I.shoeTVD / k; well.survey = []; well.targets = [];
    well.strings = [{ name: "Production", role: "Production", od: "7", top: 0, shoe, toc: shoe, mw: s(I.mudPpg), nextTD: shoe, sections: C.rows.map(r => ({ to: r[1] / k, od: "7", wt: r[0], grade: "T-95", hole: 8.5 })) }];
    const st = normalizeString(well.strings[0]); Object.assign(st.lc, { tDerate: false, kick: false, test: false, lost: false, cmt: false, svc: false, postCmt: false, rih: true, rihSpeed: 0, evac: true, evacLevel: shoe, collExtMW: s(I.mudPpg), leak: true, leakPkrMW: s(I.packerFluidPpg), leakGasGrad: I.gasGradient, leakResDepth: shoe, leakResP: I.maspPsi + I.gasGradient * I.shoeTVD, extProfile: "fixed", backup: PSI(s(I.annulusPpg), 1) / k, _auto: {} });
    const e = evaluateString(st), at = z => e.zArr.reduce((b, v, i) => Math.abs(v - z) < Math.abs(e.zArr[b] - z) ? i : b, 0);
    let from = 0; return C.rows.map(r => { const i = at(r[1] / k - 0.01), j = at(from / k + 0.01); from = r[1]; return { coll: e.res.collapse[0].load[i], burst: e.res.burst[0].load[i], rate: e.brate[i], ten: e.res.axial[0].load[j] / 1000 }; });
  }, { C });
  const cd = [];
  md += `## 7. Another vendor — Casing2 (Maurer Engineering)\n\n**${C.well}** — ${C.software}, ${C.page}. 7" 26/29/32# S-95 production string, 15.9 ppg mud, evacuated, 8,527 psi surface pressure. [Source](${C.source})\n\n` +
    table(["Run", "Collapse load psi", "BASIRA", "Burst load psi", "BASIRA", "Burst strength psi", "BASIRA", "Tension kips", "BASIRA"], C.rows.map((r, i) => { const b = c2[i]; cd.push(pct(b.coll, r[2]), pct(b.rate, r[4])); if (r[3]) cd.push(pct(b.burst, r[3]));
      return [`${r[0]}#`, f(r[2]), f(b.coll), r[3] ? f(r[3]) : "—", r[3] ? f(b.burst) : "—", f(r[4]), f(b.rate), r[5].toFixed(1), b.ten.toFixed(1)]; })) +
    `\n\nPressures and strengths agree within ${Math.abs(stat(cd).max).toFixed(2)} %. Tension at surface agrees within ${Math.abs(pct(c2[0].ten, C.rows[0][5])).toFixed(1)} %; lower down they differ. Casing2's figures fit a string whose whole buoyancy acts at the shoe, while BASIRA's running case spreads it as a buoyancy factor. ${C.note}\n\n`;
  summary.push(["Loads and burst strength, 3-weight string", "Casing2 (Maurer)", cd.length, `within ${Math.abs(stat(cd).max).toFixed(2)} %`, `within ${Math.abs(stat(cd).max).toFixed(2)} %`]);

  /* ================= 8. MP4-12C, depth by depth ================= */
  const MP = load("stresscheck-mp4-12c.json");
  const V43 = { greenHold: false, pickF: 0, kickGas: "boyle", kickLimit: true, fineSta: false, runP: false };
  const mpN = depth.compare(MP.normal, await depth.run(page, MP, MP.normal)), mpO = depth.compare(MP.normal, await depth.run(page, MP, MP.normal, V43)), mpC = depth.compare(MP.contingency, await depth.run(page, MP, MP.contingency));
  const join = (a, j) => [].concat(...a.map(o => o.d[j])), within = (a, q) => a.filter(v => Math.abs(v) <= q).length, big = a => sgn(stat(a).max) + " %";
  const mpRows = (S, R) => S.map((x, i) => [`${x.od}" ${x.wt}# ${x.grade}`, ...[0, 1, 2, 3].flatMap(j => R[i].pub[j] > 90 ? ["—", "—"] : [R[i].pub[j].toFixed(2), R[i].app[j].toFixed(2)])]);
  const mpHead = ["String", "Burst published", "BASIRA", "Collapse published", "BASIRA", "Axial (tension) published", "BASIRA", "Triaxial published", "BASIRA"];
  const names = ["Burst", "Collapse", "Axial, tension", "Triaxial"], mpAll = a => [].concat(...[0, 1, 2, 3].map(j => join(a, j)));
  const farText = R => { const q = [].concat(...R.map(o => o.far)); return q.length ? table(["String", "Depth m", "Factor", "Published", "BASIRA", "Difference"], q.map(([x, z, j, p, v, d]) => [`${x.od}"`, f(z), names[j], p.toFixed(2), v.toFixed(2), sgn(d) + " %"])) : "None."; };
  const nA = mpAll(mpN), cA = mpAll(mpC);
  md += `## 8. Depth by depth, with pore and fracture data — ${MP.well}\n\n${MP.software}. [Source](${MP.source})\n\n${MP.printed}\n\n${MP.plots}\n\n${MP.inferred}\n\n${MP.rules}\n\n` +
    `**Main design, lowest factor of each string**\n\n${table(mpHead, mpRows(MP.normal, mpN))}\n\n` +
    `**Every printed depth** (factors of 20 and above left out)\n\n` + table(["Factor", "Values", "within 1 %", "within 2 %", "largest", "largest with the v4.3 method"], names.map((n, j) => { const a = join(mpN, j); return [n, a.length, within(a, 1), within(a, 2), big(a), big(join(mpO, j))]; })) +
    `\n\n${within(nA, 1)} of ${nA.length} values are within 1 % and ${within(nA, 2)} within 2 %. Since rules and some inputs came from this design, this shows that the method can reproduce StressCheck, not that it will do so unaided. Differences above 2 %:\n\n${farText(mpN)}\n\n` +
    `Compression is not counted. StressCheck flags the connection as critical there, and its rating is not printed: the published factors need ${Math.min(...mpN[4].comp).toFixed(2)} to ${Math.max(...mpN[4].comp).toFixed(2)} of the pipe body on the 9-5/8" (0.65 at most depths).\n\n` +
    `**Fall-back design**\n\n${MP.contingencyNote}\n\n${table(mpHead, mpRows(MP.contingency, mpC))}\n\n${within(cA, 1)} of ${cA.length} values are within 1 % and ${within(cA, 2)} within 2 %. Differences above 2 %:\n\n${farText(mpC)}\n\n` +
    `The 11-3/4" axial factors differ by a constant ratio: StressCheck checks its flush connection (flagged critical), whose rating is not printed, and BASIRA checks the pipe body until a rating is typed.\n\n`;
  for (const [R, l] of [[mpN, "MP4-12C main design, every depth (rules and some inputs from this design)"], [mpC, "MP4-12C fall-back design (one rule found with its help)"]]) [0, 1, 2, 3].forEach(j => { const a = join(R, j); summary.push([`${names[j]} SF, ${l}`, "StressCheck", a.length, "—", "—", `${within(a, 1)} within 1 %, ${within(a, 2)} within 2 %, largest ${big(a)}`]); });
  if (process.env.MP_JSON) console.log(JSON.stringify(mpRows(MP.normal, mpN).concat(mpRows(MP.contingency, mpC))));

  const version = await E(() => APP_VERSION); await browser.close();
  const out = `# BASIRA EDM v${version} against published software results\n\nGenerated by \`npm run benchmark\` on ${new Date().toISOString().slice(0, 10)}. All BASIRA values come from the running app. The v4.0 and v4.1 columns are the same app with the later options switched off, on the same inputs. Published values and sources are in \`test/benchmarks/\`. A plus sign means BASIRA shows more margin than the published result.\n\n` +
    `## Summary\n\n${table(["What", "Compared with", "Points", "v4.0", "v4.1", "v4.2 to v4.4"], summary.map(x => x.length < 6 ? [...x, x[4]] : x))}\n\n${md}`;
  fs.writeFileSync(path.join(__dirname, "BENCHMARK-REPORT.md"), out);
  summary.forEach(r => console.log(r.map(x => String(x).replace(/\*\*/g, "")).join("  |  ")));
  console.log("\npage errors:", errors.length ? errors : "none", "\nReport: test/BENCHMARK-REPORT.md");
  process.exit(errors.length ? 1 : 0);
})().catch(e => { console.error(e); process.exit(2); });
