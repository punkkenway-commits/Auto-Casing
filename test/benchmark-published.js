#!/usr/bin/env node
/* Benchmark: BASIRA EDM against published results of commercial software.
   Data and source links are in test/benchmarks/*.json. Reads results from the running app
   (headless Chromium) and writes test/BENCHMARK-REPORT.md. It measures agreement; it does not
   gate on it. Exit code is non-zero only if the app throws an error.
   Run:  npm run benchmark */
const fs = require("fs"), path = require("path");
const { openApp } = require("./harness");
const load = f => JSON.parse(fs.readFileSync(path.join(__dirname, "benchmarks", f), "utf8"));

const FT = 3.28084, PPG = 8.3454, DEG = Math.PI / 180;
const G_PPG = 9.80665 / 6.894757293 / FT / PPG;               // psi/ft per ppg
const YIELD_DERATE = 0.0003, T_REF = 70;                      // StressCheck schedule implied by its own table, per °F
const f = (v, d = 0) => v == null || !Number.isFinite(v) ? "—" : Number(v).toLocaleString("en-US", { minimumFractionDigits: d, maximumFractionDigits: d });
const pct = (a, b) => 100 * (a - b) / b;
const sgn = (v, d = 1) => { const t = v.toFixed(d); return +t === 0 ? (0).toFixed(d) : (v > 0 ? "+" : "") + t; };
const stat = a => ({ n: a.length, mean: a.reduce((s, x) => s + x, 0) / a.length, max: a.reduce((m, x) => Math.abs(x) > Math.abs(m) ? x : m, 0) });
const table = (head, rows) => [`| ${head.join(" | ")} |`, `|${head.map(() => "---").join("|")}|`, ...rows.map(r => `| ${r.join(" | ")} |`)].join("\n");
const summary = [];                                            // [area, compared with, points, agreement, note]
let md = "";

/* von Mises SF at the worse of inner/outer wall and bending side; wall = fraction of nominal used for hoop stress */
function triaxialSF(p, r, wall, T) {
  const ro = p.od / 2, t = (p.od - p.id) / 2, ri = ro - t * wall, As = Math.PI * (ro * ro - (p.id / 2) ** 2);
  const y = p.yp * (1 - YIELD_DERATE * Math.max(0, T - T_REF)), d = ro * ro - ri * ri;
  let w = 0;
  for (const s of [1, -1]) {                                    // inner wall, bending at the OD fibre (as BASIRA)
    const sh = (r.pi * (ri * ri + ro * ro) - 2 * r.pe * ro * ro) / d, sr = -r.pi, sa = r.fa / As + s * r.sb;
    w = Math.max(w, Math.sqrt(0.5 * ((sa - sh) ** 2 + (sh - sr) ** 2 + (sr - sa) ** 2)));
  }
  return y / w;
}

(async () => {
  const { browser, page, errors } = await openApp();
  const E = (fn, a) => page.evaluate(fn, a);

  /* ================= 1. COMPASS surveys ================= */
  const compass = async file => {
    const S = load(file);
    const got = await E(({ rows, vs }) => {
      const k = 3.28084;
      well.strings = []; seedDefaultStrings(); well.targets = []; well.vsAzi = vs;
      setSurvey(rows.map(r => [r[0] / k, r[1], r[2]]));          // the same path a pasted survey takes
      const st = getPath().st, q = 30.48 / 30;
      return rows.map(r => { const md = Math.round(r[0] / k * 100) / 100, i = st.findIndex(s => Math.abs(s.md - md) < 0.006), s = st[i], g = i ? st[i - 1] : null;
        return { tvd: s.tvd * k, n: s.n * k, e: s.e * k, vs: vsOf(s.n, s.e) * k, dls: g ? g.dls * q : 0, build: g ? g.build * q : 0, turn: g ? g.turn * q : 0 }; });
    }, { rows: S.rows, vs: S.vsAzimuth });
    const o = S.rows[0], g0 = got[0], off = S.tieIn > 0;          // BASIRA always ties in at surface → compare from the tie-in point
    const d = { tvd: [], n: [], e: [], vs: [], dls: [], build: [], turn: [] };
    S.rows.forEach((r, i) => {
      const g = got[i], z = off ? [o[3] - g0.tvd, o[4] - g0.n, o[5] - g0.e, o[6] - g0.vs] : [0, 0, 0, 0];
      d.tvd.push(g.tvd + z[0] - r[3]); d.n.push(g.n + z[1] - r[4]); d.e.push(g.e + z[2] - r[5]); d.vs.push(g.vs + z[3] - r[6]);
      const L = i ? r[0] - S.rows[i - 1][0] : 0;
      if (L >= 20) { d.dls.push(g.dls - r[7]); d.build.push(g.build - r[8]); if (r[1] > 5) d.turn.push(g.turn - r[9]); }
    });
    const last = S.rows[S.rows.length - 1], L = got[got.length - 1];
    let targets = [];
    if (S.targets) targets = await E(T => { const k = 3.28084; return T.map(t => { const m = targetMiss({ tvd: t.tvd / k, n: t.n / k, e: t.e / k, radius: 0 }); return { miss: m.miss * k, md: m.md * k }; }); }, S.targets);
    return { S, d, last, L, targets };
  };
  md += `## 1. Well path — Landmark COMPASS\n\n`;
  let nSt = 0, worst = 0;
  for (const file of ["compass-remuda-103h.json", "compass-sterling-6h.json"]) {
    const c = await compass(file), n = c.S.rows.length; nSt += n;
    const row = (name, k, u, dp) => { const a = stat(c.d[k]); if (["tvd", "n", "e", "vs"].includes(k)) worst = Math.max(worst, Math.abs(a.max)); return [name, a.n, (c.d[k].reduce((s, x) => s + Math.abs(x), 0) / a.n).toFixed(dp) + u, Math.abs(a.max).toFixed(dp) + u]; };
    md += `**${c.S.well}** — ${c.S.software}. ${n} stations to ${f(c.last[0])} ft MD. [Source](${c.S.source})\n\n` +
      table(["Quantity", "Points", "Mean difference", "Largest difference"], [row("TVD", "tvd", " ft", 3), row("North", "n", " ft", 3), row("East", "e", " ft", 3), row("Vertical section", "vs", " ft", 3),
        row("Dogleg severity", "dls", " °/100 ft", 3), row("Build rate", "build", " °/100 ft", 3), row("Turn rate (inc > 5°)", "turn", " °/100 ft", 3)]) + "\n\n";
    if (!c.S.tieIn) md += `At TD: COMPASS TVD ${f(c.last[3], 2)} · N ${f(c.last[4], 2)} · E ${f(c.last[5], 2)} ft; BASIRA TVD ${f(c.L.tvd, 2)} · N ${f(c.L.n, 2)} · E ${f(c.L.e, 2)} ft.\n\n`;
    else md += `The report starts at a ${f(c.S.tieIn)} ft sidetrack tie-in. BASIRA has no tie-in input, so positions are compared from that point.\n\n`;
    if (c.targets.length) {
      md += table(["Target", "COMPASS miss ft (3-D closest approach)", "BASIRA miss ft (horizontal, at target TVD)"], c.S.targets.map((t, i) => [t.name, t.compassMiss.toFixed(2), f(c.targets[i].miss, 2)])) +
        `\n\nThe target check does not agree on this horizontal well: BASIRA looks for the depth where the path reaches the target TVD, which a horizontal hole reaches at the heel, or never. COMPASS uses the closest point of the path.\n\n`;
      summary.push(["Target miss, horizontal well", "COMPASS", c.targets.length, "**does not match**", "different definition; not usable for horizontal targets"]);
    }
  }
  summary.unshift(["Well path: TVD, N, E, VS", "COMPASS", `${nSt} stations`, `within ${worst.toFixed(2)} ft`, "18,370 ft well"]);
  md += `Dogleg, build and turn are compared on intervals of 20 ft or more. COMPASS also prints interpolated target points a few feet apart with angles rounded to 0.01°, which cannot reproduce a rate.\n\n`;

  /* ================= 2. StressCheck: ratings and safety factors for identical loads ================= */
  const O = load("stresscheck-oxy-blanket.json"), I = O.inputs;
  const rat = await E(L => L.map(p => { const q = pipeOf(p[0], p[1]), y = GRADES[p[2]].yp; return { b: burstRating(q.od, q.id, y), c: collapseRating(q.od, q.id, y, 0).p, y: bodyYield(q.od, q.id, y) }; }), O.designLimitPlots.map(p => p.pipe));
  md += `## 2. Pipe ratings and safety factors — Landmark StressCheck\n\n**${O.well}** — ${O.software}. ${O.note} [Source](${O.source})\n\n### Ratings read from the StressCheck design-limit plots\n\n`;
  const rd = [];
  md += table(["Pipe", "Burst SC", "BASIRA", "Collapse SC", "BASIRA", "Body yield klbf SC", "BASIRA"], O.designLimitPlots.map((p, i) => {
    const r = rat[i]; rd.push(pct(r.b, p.burst), pct(r.y, p.yield)); if (p.collapse) rd.push(pct(r.c, p.collapse));
    return [`${p.pipe[0]}" ${p.pipe[1]}# ${p.pipe[2]}`, f(p.burst), f(r.b), p.collapse ? f(p.collapse) : "HC (proprietary)", p.collapse ? f(r.c) : "—", f(p.yield / 1000), f(r.y / 1000)]; })) + `\n\n${O.designLimitNote}\n\n`;
  summary.push(["Pipe ratings: burst, collapse, yield", "StressCheck", rd.length, `within ${Math.abs(stat(rd).max).toFixed(1)} %`, "plot reading accuracy"]);

  const app = await E(({ I }) => {
    const k = 3.28084, s = p => p / 8.3454; well.targets = []; well.vsAzi = null;
    // path: small constant angle to the KOP so that 12,211 ft MD is 12,202 ft TVD, then 10°/100 ft to the shoe
    let lo = 0, hi = 5; const rows = a => { const r = [[0, 0, 0], [200, a, 0], [I.kopMD - 200, a, 0], [I.kopMD, 0, 0]]; for (let m = I.kopMD + 100; m <= I.shoeMD; m += 100) r.push([m, (m - I.kopMD) / 10, 0]); return r.map(x => [x[0] / k, x[1], x[2]]); };
    for (let j = 0; j < 50; j++) { const m = (lo + hi) / 2; well.survey = rows(m); if (tvdAt(I.kopMD / k) * k > I.kopTVD) lo = m; else hi = m; }
    well.strings = [{ name: "Intermediate", role: "Intermediate", od: I.od, top: 0, shoe: I.shoeMD / k, toc: I.tocFt / k, mw: s(I.mudAtShoePpg), nextTD: I.shoeMD / k, sections: [{ to: I.shoeMD / k, od: I.od, wt: I.wt, grade: I.grade, hole: 9.875 }] }];
    const st = normalizeString(well.strings[0]);
    Object.assign(st.lc, { kick: false, evac: false, lost: false, leak: false, svc: false, rih: false, test: true, testP: I.testPsi, testMW: s(I.testMudPpg), cmtW: s(I.leadSlurryPpg), cmtDispl: s(I.displacementPpg) });
    const p = pipeOf(I.od, I.wt);
    return { pipe: { ...p, yp: GRADES[I.grade].yp } };
  }, { I });
  const depths = [...new Set(O.rows.map(r => r[1]))];
  const prof = await E(z => { const st = well.strings[0], b = buildProfiles(st), c = b.cases.burst.find(x => x.name === "Pressure test"), k = 3.28084;
    return z.map(d => ({ tvd: tvdAt(d / k) * k, pi: c.pi(d / k), sb: bendingStress(7.625, Math.min(d - 1, 13110) / k), ax: b.axPost(d / k) })); }, depths);
  const P = app.pipe, Ai = 0.7854 * P.id ** 2, Ao = 0.7854 * P.od ** 2;
  const eng = await E(({ rows, od, wt, g }) => { const p = pipeOf(od, wt), y = GRADES[g].yp, As = Math.PI / 4 * (p.od * p.od - p.id * p.id);
    return rows.map(r => { const Fb = r.sb * As, F = r.fa; return { B: burstRating(p.od, p.id, y) / (r.pi - r.pe), A: bodyYield(p.od, p.id, y) / (Math.abs(F) + Fb),
      T: y / Math.max(vmeStress(p.od, p.id, r.pi, r.pe, F + Fb), vmeStress(p.od, p.id, r.pi, r.pe, F - Fb)) }; }); },
    { rows: O.rows.map(r => ({ fa: r[2], sb: r[3], pi: r[8], pe: r[9] })), od: I.od, wt: I.wt, g: I.grade });
  const cols = { B: [], A: [], T: [] }, derB = [], derA = [], derT = [];
  const body = O.rows.map((r, i) => {
    const e = eng[i], [des, z, fa, sb, sT, sB, sA, T, pi, pe] = r, k = 1 - YIELD_DERATE * (T - T_REF);
    cols.B.push(pct(e.B, sB)); cols.A.push(pct(e.A, sA)); cols.T.push(pct(e.T, sT));
    const t2 = triaxialSF(P, { pi, pe, fa, sb }, 0.875, T);
    derB.push(pct(e.B * k, sB)); derA.push(pct(e.A * k, sA)); derT.push(pct(t2, sT));
    return [des, f(z), f(pi), f(pe), f(fa), sB.toFixed(2), e.B.toFixed(2), sgn(pct(e.B, sB)), sA.toFixed(2), e.A.toFixed(2), sgn(pct(e.A, sA)), sT.toFixed(2), e.T.toFixed(2), sgn(pct(e.T, sT)), t2.toFixed(2)];
  });
  const sB = stat(cols.B), sA = stat(cols.A), sT = stat(cols.T), xB = stat(derB), xA = stat(derA), xT = stat(derT);
  md += `### Safety factors for the same pressures, axial force and bending\n\nStressCheck's printed pressures, axial force and bending stress are given to BASIRA's rating and von Mises functions, so only the strength side is compared.\n\n` +
    table(["Design", "MD ft", "pi psi", "pe psi", "Axial lbf", "Burst SC", "BASIRA", "Δ %", "Axial SC", "BASIRA", "Δ %", "Triaxial SC", "BASIRA", "Δ %", "Triaxial, SC options*"], body) + "\n\n" +
    table(["", "BASIRA v4.0 vs StressCheck", "With StressCheck's options*"], [["Burst", `mean ${sgn(sB.mean)} %, largest ${sgn(sB.max)} %`, `mean ${sgn(xB.mean, 2)} %, largest ${sgn(xB.max, 2)} %`], ["Axial", `mean ${sgn(sA.mean)} %, largest ${sgn(sA.max)} %`, `mean ${sgn(xA.mean, 2)} %, largest ${sgn(xA.max, 2)} %`], ["Triaxial", `mean ${sgn(sT.mean)} %, largest ${sgn(sT.max)} %`, `mean ${sgn(xT.mean, 2)} %, largest ${sgn(xT.max, 2)} %`]]) +
    `\n\n\\* Calculated in this script, not a BASIRA feature: yield reduced 0.03 % per °F above 70 °F ("Temperature Deration") and hoop stress on 87.5 % wall ("Use Burst Wall Thickness in Triaxial"). Both are StressCheck analysis options. With them the published numbers are reproduced, so they explain the gap.\n\n`;
  summary.push(["Burst SF, same loads", "StressCheck", sB.n, `${sgn(sB.mean)} %`, `${sgn(xB.mean, 1)} % with temperature deration`]);
  summary.push(["Axial SF, same loads", "StressCheck", sA.n, `${sgn(sA.mean)} %`, `${sgn(xA.mean, 1)} % with temperature deration`]);
  summary.push(["Triaxial SF, same loads", "StressCheck", sT.n, `**${sgn(sT.mean)} %** (BASIRA too high)`, `${sgn(xT.mean, 1)} % with temperature deration + burst wall`]);

  // loads built by the app itself for the same string
  const A = O.rows.filter(r => r[0] === "A"), dPi = [], dAx = [], dAxB = [], dSb = [];
  const loadRows = A.map(r => { const q = prof[depths.indexOf(r[1])], z = q.tvd, pe0 = G_PPG * (I.mudAtShoePpg * I.tocFt + I.leadSlurryPpg * (z - I.tocFt));
    const ball = q.ax + 0.6 * (I.testPsi * Ai - (r[9] - pe0) * Ao);          // restrained ballooning, 2ν = 0.6 — the term BASIRA's buckling check uses
    dPi.push(q.pi - r[8]); dAx.push(q.ax - r[2]); dAxB.push(ball - r[2]); if (r[1] > 12250) dSb.push(pct(q.sb, r[3]));
    return [f(r[1]), f(r[8]), f(q.pi), f(r[2]), f(q.ax), f(ball)]; });
  md += `### Loads BASIRA builds itself for design A\n\nWell path entered as KOP 12,211 ft MD (12,202 ft TVD) and 10°/100 ft to 13,111 ft.\n\n` +
    table(["MD ft", "Internal psi SC", "BASIRA", "Axial lbf SC", "BASIRA post-cement static", "+ restrained ballooning"], loadRows) +
    `\n\nInternal pressure agrees within ${Math.abs(stat(dPi).max).toFixed(1)} psi and dogleg bending within ${Math.abs(stat(dSb).max).toFixed(1)} %. StressCheck's axial force is BASIRA's post-cement static force plus restrained ballooning, 2ν(Δpi·Ai − Δpo·Ao), within ${f(Math.abs(stat(dAxB).max))} lbf. BASIRA uses that ballooning term in its buckling check but not in its triaxial check, which keeps the post-cement force. The external profile "Fluid Gradients (w/ Pore Pressure)" is not available for burst in BASIRA, so the external pressure is not compared.\n\n`;
  summary.push(["Internal pressure, pressure test", "StressCheck", dPi.length, `within ${Math.abs(stat(dPi).max).toFixed(1)} psi`, "10° / 100 ft build section"]);
  summary.push(["Installed axial force + ballooning", "StressCheck", dAxB.length, `within ${f(Math.abs(stat(dAxB).max))} lbf`, "of a 602,000 lbf pipe"]);

  /* ================= 3. Whole well: Eshqurbon-2 ================= */
  const W = load("landmark-eshqurbon-2.json"), wp = W.wellpath, R = 98.4 / 3 / DEG;
  let lo = 60 * DEG, hi = 89 * DEG; for (let j = 0; j < 100; j++) { const t = (lo + hi) / 2; if (wp.kopMD + R * Math.sin(t) + (wp.tdMD - wp.kopMD - t * R) * Math.cos(t) > wp.tdTVD) lo = t; else hi = t; }
  const hold = lo / DEG, sv = [[0, 0]]; for (let a = 0; a < hold; a += 3) sv.push([wp.kopMD + a / 3 * 98.4, a]); sv.push([wp.kopMD + hold / 3 * 98.4, hold], [wp.tdMD, hold]);
  const survey = sv.map(r => [r[0] / FT, r[1], wp.azimuth]);
  const emw = (z, p) => p / G_PPG / z / PPG;
  const typed = W.poreFracPsi.map(r => [r[0] / FT, emw(r[0], r[1]), emw(r[0], r[2])]);
  const dense = []; for (let z = W.poreFracPsi[0][0]; z < 5118; z += 25) { const i = Math.max(1, W.poreFracPsi.findIndex(r => r[0] >= z)), a = W.poreFracPsi[i - 1], b = W.poreFracPsi[i], q = (z - a[0]) / (b[0] - a[0]); dense.push([z / FT, emw(z, a[1] + q * (b[1] - a[1])), emw(z, a[2] + q * (b[2] - a[2]))]); } dense.push(typed[typed.length - 1]);

  const seats = await E(({ survey, typed, dense, I, wpRows, tdTVD }) => {
    const k = 3.28084, set = (id, v) => { const e = document.getElementById(id); if (e.type === "checkbox") e.checked = v; else e.value = v; };
    well.survey = survey; well.targets = []; well.manualShoes = null; well.strings = []; seedDefaultStrings();
    set("csTD", tdTVD / k); set("csMinSurf", I.firstShoeFt / k); set("csTrip", I.overbalanceMarginPpg / 8.3454); set("csKickMargin", I.fracMarginPpg / 8.3454); set("csDiffLimit", I.stickingLimitPsi);
    set("csEnforceDS", true); set("csGasGrad", 0.1); set("csProdOD", "7"); set("csNstr", "0"); set("csMethod", "bottomup"); set("csKickBasis", "volume"); set("csMinKT", I.influxBbl);
    const run = (fm, ki) => { well.formations = fm.map(r => r.slice()); set("csKI", ki / 8.3454); runCasingSeat(); return well.seats.list.map((s, i, a) => ({ md: mdAt(s.shoe) * k, tvd: s.shoe * k, mud: s.mud * 8.3454, gov: s.gov })); };
    return { typed: run(typed, I.kickIntensityPpg), same: run(dense, 0), path: wpRows.map(r => { const p = pathAt(r[0] / k); return [p.tvd * k, Math.hypot(p.n, p.e) * k]; }), dls: getPath().st[3].dls * 30.48 / 30 };
  }, { survey, typed, dense, I: W.casingSeat.inputs, wpRows: wp.rows, tdTVD: wp.tdTVD });
  const cs = W.casingSeat, same = seats.same, sd = same.length === cs.shoesMD.length ? cs.shoesMD.map((z, i) => pct(same[i].md, z)) : null;
  md += `## 3. Casing seats — Landmark CasingSeat\n\n**${W.well}** — ${W.software}, option ${cs.option}. [Source](${W.source})\n\nInputs: overbalance margin 0.5 ppg, fracture margin 0.5 ppg, kick intensity 0.5 ppg, 20 bbl influx, sticking limit 2,000 psi, first shoe 574 ft. ${wp.note} The CasingSeat well-path rows agree within ${Math.max(...wp.rows.map((r, i) => Math.max(Math.abs(r[2] - seats.path[i][0]), Math.abs(r[3] - seats.path[i][1])))).toFixed(2)} ft.\n\n` +
    table(["String", "CasingSeat shoe ft MD", "BASIRA", "Δ %", "Mud ppg CasingSeat", "BASIRA"], cs.shoesMD.map((z, i) => [["24\"", "20\"", "13-3/8\"", "9-5/8\"", "7\""][i], f(z, 1), f(same[i] && same[i].md, 0), sd ? sgn(sd[i]) : "—", cs.mudAtShoePpg[i].toFixed(2), i ? same[i - 1].mud.toFixed(2) : "—"])) +
    `\n\nThis agreement needs two adjustments, because BASIRA reads two inputs differently:\n\n` +
    `1. **Kick intensity.** Here CasingSeat's result fits a kick 0.5 ppg above *pore pressure*, which the overbalance margin already covers. BASIRA adds kick intensity to the *mud weight*. The table uses 0 in BASIRA.\n` +
    `2. **Interpolation.** CasingSeat interpolates pore and fracture *pressure* between table rows, BASIRA interpolates *EMW*. With rows 2,000 ft apart the fracture EMW at 747 ft is ${(seats && (() => { const a = W.poreFracPsi[0], b = W.poreFracPsi[1], q = (747 - a[0]) / (b[0] - a[0]); return `${((a[2] + q * (b[2] - a[2])) / G_PPG / 747).toFixed(2)} ppg against ${(9.5 + q * (11.11 - 9.5)).toFixed(2)} ppg`; })())}. The table uses the same data entered every 25 ft.\n\n` +
    `The 20" shoe depends on the drill string and gas gradient behind the 20 bbl kick, which the report does not print.\n\n` +
    `**Typing the inputs exactly as in CasingSeat does not match:** BASIRA then sets ${seats.typed.length} strings instead of ${cs.shoesMD.length}, at ${seats.typed.map(s => f(s.md)).join(", ")} ft MD.\n\n`;
  if (sd) summary.push(["Casing seats, same definitions", "CasingSeat", 3, `13-3/8" and 9-5/8" within ${Math.max(Math.abs(sd[2]), Math.abs(sd[3])).toFixed(1)} %, 20" ${sgn(sd[1], 0)} %`, "mud weights within 0.07 ppg"]);
  summary.push(["Casing seats, inputs typed as-is", "CasingSeat", 1, `**${seats.typed.length} strings against ${cs.shoesMD.length}**`, "kick intensity and interpolation differ"]);

  const sc = W.stressCheck;
  const des = await E(({ survey, dense, S }) => {
    const k = 3.28084, m = v => v / k, s = p => p / 8.3454; document.getElementById("csGasGrad").value = 0.1; well.survey = survey; well.formations = dense; well.seats = null; well.manualShoes = null;
    document.getElementById("csTD").value = 5404 / k;
    well.strings = S.map(x => ({ name: x.name, role: x.name, od: x.od, top: m(x.top), shoe: m(x.shoe), toc: m(x.toc), mw: s(x.mw), nextTD: m(x.nextTD), sections: [{ to: m(x.shoe), od: x.od, wt: x.wt, grade: x.grade, hole: x.hole }] }));
    well.strings.forEach(normalizeString); renumberRoles(); syncChain();
    well.strings.forEach((st, i) => { const x = S[i], lc = st.lc, drill = x.name !== "Production"; lc._auto = {}; fillLCDefaults(st);
      Object.assign(lc, { disp: drill, dispFracMOE: 0, dispGasGrad: 0.1, dispInterface: 0, kick: false, fracGas: false, lostH2O: drill, lostH2OMOE: 0, lostH2OInterface: 0, bop: false, test: true, testP: 1000, greenCmt: i > 0, greenP: 1000, greenLead: s(x.lead),
        gasMud: false, leak: !drill, daB: drill, daMW: s(x.nextMud), daECD: 0, stim: false, inj: false, evac: true, lost: false, cmt: true, cmtW: s(x.lead), drillAhead: drill, abPkr: false, fluidGrad: false, rih: true, rihSpeed: x.rih, op: x.overpull, opF: 100000,
        preCmt: false, postCmt: true, greenAx: i > 0, greenAxP: 1000, svc: true, svcDT: 0, extProfile: "mud_mix", extMixW: s(8.33) });
      if (x.tail) { lc.cmtTailW = s(x.tail); lc.cmtTailLen = m(x.tailLen); }
      if (!drill) { lc.leakResDepth = m(14890); lc.leakGasGrad = 0.1; lc.leakPkrMW = s(8.6); const v = tvdAt(m(14890)); lc.leakResP = PSI(pore(v), v); ["leakResDepth", "leakGasGrad", "leakPkrMW", "leakResP"].forEach(q => delete lc._auto[q]); }
      ["testP", "greenP", "greenAxP", "daMW", "lostH2OInterface", "rihSpeed", "svcDT"].forEach(q => delete lc._auto[q]); });
    const run = () => well.strings.map(st => { const e = evaluateString(st), r = e.res; const gov = key => { const g = governing(e, key); return g.name + " @ " + Math.round(g.z * k).toLocaleString("en-US") + " ft"; };
      return { burst: r.mins.burst, collapse: r.mins.collapse, axial: r.mins.axial, triaxial: r.mins.vme, gB: gov("burst"), gC: gov("collapse"), gA: gov("axial"), top: Object.fromEntries(r.burst.map(c => [c.name, c.load[0]])), shoe: Object.fromEntries(r.burst.map(c => [c.name, c.load[c.load.length - 1]])) }; });
    const dflt = run();
    well.strings.forEach((st, i) => { const x = S[i], lc = st.lc, T = tvdAt(st.toc), Z = tvdAt(st.shoe), q = x.tail ? tvdAt(st.shoe - lc.cmtTailLen) : Z; lc.collExtMW = (PSI(st.mw, T) + PSI(lc.cmtW, q - T) + (x.tail ? PSI(lc.cmtTailW, Z - q) : 0)) / PSI(1, Z); delete lc._auto.collExtMW; });
    const same = run();
    /* What StressCheck's triaxial check has and BASIRA's has not: restrained ballooning in the axial force of
       the load case, the axial load cases themselves, yield deration with temperature, burst wall for hoop stress.
       Temperature: straight line from 70 °F at the mudline to the report's 275 °F at TD. */
    const temp = v => 70 + 205 * Math.max(0, v * k - 339) / (5404 - 339);
    const variant = (wall, der) => well.strings.map(st => {
      const b = buildProfiles(st), inst = b.cases.collapse.find(c => c.name === "Cementing"); let best = 99;
      b.zArr.forEach(z => {
        const p = pipeAt(st, z), ro = p.od / 2, rn = p.id / 2, As = Math.PI * (ro * ro - rn * rn), Ai = Math.PI * rn * rn, Ao = Math.PI * ro * ro, sb = b.sb(z), p0 = inst.pi(z), e0 = inst.pe(z);
        const y = p.yp * (der ? 1 - 0.0003 * Math.max(0, temp(tvdAt(z)) - 70) : 1);
        const chk = (pi, pe, Fa, w) => { const ri = ro - (ro - rn) * w, sh = (pi * (ri * ri + ro * ro) - 2 * pe * ro * ro) / (ro * ro - ri * ri);
          for (const q of [1, -1]) { const sa = Fa / As + q * sb; best = Math.min(best, y / Math.sqrt(0.5 * ((sa - sh) ** 2 + (sh + pi) ** 2 + (pi + sa) ** 2))); } };
        [...b.cases.burst, ...b.cases.collapse].forEach(c => { const pi = c.pi(z), pe = c.pe(z), job = /^Cementing|^Green/.test(c.name); chk(pi, pe, b.axPost(z) + (job ? 0 : 0.6 * ((pi - p0) * Ai - (pe - e0) * Ao)), wall); });
        b.cases.axial.forEach(a => { if (a.name !== "Service loads") chk(p0, p0, a.f(z), 1); });
      }); return best; });
    return { dflt, same, ball: variant(1, false), all: variant(0.875, true) };
  }, { survey, dense, S: sc.strings });
  const SFk = [["burst", "Burst"], ["collapse", "Collapse"], ["axial", "Axial"], ["triaxial", "Triaxial"]], acc = { burst: [], collapse: [], axial: [], triaxial: [] };
  const wrows = sc.strings.map((x, i) => [`${x.od}" ${x.wt}# ${x.grade}`, ...SFk.flatMap(([k]) => { const b = des.same[i][k], v = x.SF[k]; acc[k].push(pct(b, v)); return [v.toFixed(2), b.toFixed(2), sgn(pct(b, v), 0)]; })]);
  md += `## 4. Complete string design — Landmark StressCheck well summary\n\nSame well, ${sc.option}. Each string is entered in BASIRA with the load cases, muds, slurries, tops of cement, running speeds, 1,000 psi tests and 100,000 lbf overpull given in the report. ${sc.assumed}\n\n` +
    table(["String", ...SFk.flatMap(([, n]) => [n + " SC", "BASIRA", "Δ %"])], wrows) + "\n\n" +
    `Mean difference: ${SFk.map(([k, n]) => `${n.toLowerCase()} ${sgn(stat(acc[k]).mean)} %`).join(", ")}. A plus sign means BASIRA shows more margin than StressCheck.\n\n` +
    `- **Collapse external pressure.** StressCheck used "Mud and Cement Slurry". BASIRA has only a single external fluid gradient for evacuation, so the table uses the equivalent gradient that gives the slurry-column pressure at the shoe. With BASIRA's default (mud gradient) the collapse factors are ${des.dflt.map(d => d.collapse.toFixed(2)).join(", ")}, up to ${sgn(Math.max(...sc.strings.map((x, i) => pct(des.dflt[i].collapse, x.SF.collapse))), 0)} % too high.\n` +
    `- **Liner axial.** StressCheck's 4.30 is a compression case. BASIRA's lowest is ${des.same[3].gA}.\n- **Temperature.** The liner burst factor drops from ${des.same[3].burst.toFixed(2)} to ${(des.same[3].burst * (1 - YIELD_DERATE * 205)).toFixed(2)} with the yield deration at the report's 275 °F; StressCheck gives 4.10.\n\n### Why the triaxial factors differ\n\n` +
    table(["String", "StressCheck", "BASIRA v4.0", "+ ballooning and axial cases*", "+ temperature and burst wall*"], sc.strings.map((x, i) => [`${x.od}"`, x.SF.triaxial.toFixed(2), des.same[i].triaxial.toFixed(2), des.ball[i].toFixed(2), des.all[i].toFixed(2)])) +
    `\n\n\\* Calculated in this script, not BASIRA features. The report's StressCheck options for the 20" string have temperature deration and burst wall off, and ballooning alone gives ${des.ball[0].toFixed(2)}, the published value. The 7" liner reaches ${des.all[3].toFixed(2)}, also the published value, with everything on. The report gives no wall option for the other strings; 13-3/8" and 9-5/8" stay ${sgn(pct(des.all[1], sc.strings[1].SF.triaxial), 0)} % and ${sgn(pct(des.all[2], sc.strings[2].SF.triaxial), 0)} % above StressCheck, and that remainder is not explained.\n\n### Burst load lines\n\n`;
  const lr = sc.plottedBurstLoads.map(p => [`${sc.strings[p.string].od}"`, p.case, p.at, f(p.psi), f(des.same[p.string][p.at][p.case])]);
  const ld = sc.plottedBurstLoads.map(p => des.same[p.string][p.at][p.case] - p.psi);
  md += table(["String", "Case", "At", "StressCheck plot psi", "BASIRA psi"], lr) + `\n\n${sc.plotNote}\n\n`;
  SFk.forEach(([k, n]) => { const s = stat(acc[k]); summary.push([`${n} SF, complete strings`, "StressCheck", s.n, k === "triaxial" ? `**${sgn(Math.min(...acc[k]), 0)} to ${sgn(Math.max(...acc[k]), 0)} %**` : `${sgn(Math.min(...acc[k]), 0)} to ${sgn(Math.max(...acc[k]), 0)} %`, k === "collapse" ? "with the slurry-equivalent external gradient" : k === "triaxial" ? "2 of 4 strings match exactly once ballooning, temperature and burst wall are added" : k === "axial" ? "largest gap is the liner (compression case)" : "largest gap is the 275 °F liner"]); });
  summary.push(["Burst load lines", "StressCheck", ld.length, `within ${f(Math.abs(stat(ld).max))} psi`, "plot reading 10–15 psi"]);

  /* ================= 5. Casing2 ================= */
  const C = load("casing2-ocs-g-3800.json");
  const c2 = await E(({ C }) => {
    const k = 3.28084, s = p => p / 8.3454, I = C.inputs, shoe = I.shoeTVD / k; well.survey = []; well.targets = [];
    well.strings = [{ name: "Production", role: "Production", od: "7", top: 0, shoe, toc: shoe, mw: s(I.mudPpg), nextTD: shoe, sections: C.rows.map(r => ({ to: r[1] / k, od: "7", wt: r[0], grade: "T-95", hole: 8.5 })) }];
    const st = normalizeString(well.strings[0]); Object.assign(st.lc, { kick: false, test: false, lost: false, cmt: false, svc: false, postCmt: false, rih: true, rihSpeed: 0, evac: true, evacLevel: shoe, collExtMW: s(I.mudPpg), leak: true, leakPkrMW: s(I.packerFluidPpg), leakGasGrad: I.gasGradient, leakResDepth: shoe, leakResP: I.maspPsi + I.gasGradient * I.shoeTVD, extProfile: "fixed", backup: PSI(s(I.annulusPpg), 1) / k, _auto: {} });
    const e = evaluateString(st), at = z => e.zArr.reduce((b, v, i) => Math.abs(v - z) < Math.abs(e.zArr[b] - z) ? i : b, 0);
    let from = 0; return C.rows.map(r => { const i = at(r[1] / k - 0.01), j = at(from / k + 0.01); from = r[1]; return { coll: e.res.collapse[0].load[i], burst: e.res.burst[0].load[i], rate: e.brate[i], ten: e.res.axial[0].load[j] / 1000 }; });
  }, { C });
  const cd = [], ct = [];
  md += `## 5. Another vendor — Casing2 (Maurer Engineering)\n\n**${C.well}** — ${C.software}, ${C.page}. 7" 26/29/32# S-95 production string, 15.9 ppg mud, evacuated, 8,527 psi surface pressure. [Source](${C.source})\n\n` +
    table(["Run", "Collapse load psi", "BASIRA", "Burst load psi", "BASIRA", "Burst strength psi", "BASIRA", "Tension kips", "BASIRA"], C.rows.map((r, i) => { const b = c2[i]; cd.push(pct(b.coll, r[2]), pct(b.rate, r[4])); if (r[3]) cd.push(pct(b.burst, r[3])); ct.push(b.ten - r[5]);
      return [`${r[0]}#`, f(r[2]), f(b.coll), r[3] ? f(r[3]) : "—", r[3] ? f(b.burst) : "—", f(r[4]), f(b.rate), r[5].toFixed(1), b.ten.toFixed(1)]; })) +
    `\n\nPressures and strengths agree within ${Math.abs(stat(cd).max).toFixed(2)} %. Tension at surface agrees within ${Math.abs(pct(c2[0].ten, C.rows[0][5])).toFixed(1)} %; lower down they differ. Casing2's figures fit a string whose whole buoyancy acts at the shoe, while BASIRA's running case spreads it as a buoyancy factor. ${C.note}\n\n`;
  summary.push(["Loads and burst strength, 3-weight string", "Casing2 (Maurer)", cd.length, `within ${Math.abs(stat(cd).max).toFixed(2)} %`, `surface tension within ${Math.abs(pct(c2[0].ten, C.rows[0][5])).toFixed(1)} %`]);

  await browser.close();
  const out = `# BASIRA EDM v4.0 against published software results\n\nGenerated by \`npm run benchmark\` on ${new Date().toISOString().slice(0, 10)}. BASIRA values come from the running app; published values and their sources are in \`test/benchmarks/\`. The app was not changed for this comparison.\n\n` +
    `## Summary\n\n${table(["What", "Compared with", "Points", "Agreement", "Note"], summary)}\n\n${md}`;
  fs.writeFileSync(path.join(__dirname, "BENCHMARK-REPORT.md"), out);
  summary.forEach(r => console.log(r.map(x => String(x).replace(/\*\*/g, "")).join("  |  ")));
  console.log("\npage errors:", errors.length ? errors : "none", "\nReport: test/BENCHMARK-REPORT.md");
  process.exit(errors.length ? 1 : 0);
})().catch(e => { console.error(e); process.exit(2); });
