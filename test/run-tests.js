#!/usr/bin/env node
/* BASIRA EDM verification suite.
   Loads BASIRA-EDM.html in headless Chromium, reads engine results, and compares them with
   (a) published API casing performance data and API 5C3 factor tables, and
   (b) reference calculations written independently here, in Node, from the textbook formulas.
   Writes test/TEST-REPORT.md and exits non-zero on any failure.

   Run:  node test/run-tests.js            (needs Playwright + Chromium; see test/README.md) */
const fs = require("fs");
const path = require("path");
const { openApp } = require("./harness");
const { API_PIPES, API_FACTORS, BASRAH_FORMATIONS } = require("./reference-data");

const FT = 3.28084, DEG = Math.PI / 180;
const G_REF = 9.80665 / 6.894757293 / FT;          // psi/ft per sg, from SI definitions
const results = [];                                 // {group, name, pass, detail}
const tables = {};                                  // markdown tables for the report
const check = (group, name, pass, detail) => results.push({ group, name, pass: !!pass, detail: detail || "" });
const near = (a, b, tol) => Math.abs(a - b) <= tol;
const rel = (a, b) => Math.abs(a - b) / Math.max(1e-12, Math.abs(b));
const fmt = (v, d = 0) => Number(v).toLocaleString("en-US", { minimumFractionDigits: d, maximumFractionDigits: d });
const round10 = v => Math.round(v / 10) * 10;

/* ---------- independent reference implementations ---------- */
// minimum-curvature arc between two unit tangents, integrated numerically (no ratio factor used)
function tangent(inc, azi) { const i = inc * DEG, a = azi * DEG; return [Math.sin(i) * Math.cos(a), Math.sin(i) * Math.sin(a), Math.cos(i)]; }
function integrateArc(t1, t2, L, steps = 20000) {
  const beta = Math.acos(Math.max(-1, Math.min(1, t1[0] * t2[0] + t1[1] * t2[1] + t1[2] * t2[2])));
  const pos = [0, 0, 0];
  for (let k = 0; k < steps; k++) {
    const f = (k + 0.5) / steps;
    let t;
    if (beta < 1e-12) t = t1;
    else { const a = Math.sin((1 - f) * beta) / Math.sin(beta), b = Math.sin(f * beta) / Math.sin(beta); t = [a * t1[0] + b * t2[0], a * t1[1] + b * t2[1], a * t1[2] + b * t2[2]]; }
    for (let j = 0; j < 3; j++) pos[j] += t[j] * L / steps;
  }
  return { n: pos[0], e: pos[1], tvd: pos[2], beta };
}
// volumetric kick tolerance, textbook form (all in sg / ft / psi)
function ktRef({ S, D, mud, ki, frac, gasGrad, hole, dp, bha, bhaLenFt }) {
  const Sft = S * FT, Dft = D * FT, Gm = G_REF * mud;
  const Pf = G_REF * (mud + ki) * Dft, Pfr = G_REF * frac * Sft;
  const h = Math.min(Math.max(0, (Pfr - Pf + Gm * (Dft - Sft)) / (Gm - gasGrad)), Dft - Sft);
  const cap = d => (hole * hole - d * d) / 1029.4;
  const V1 = Math.min(h, bhaLenFt) * cap(bha) + Math.max(0, h - bhaLenFt) * cap(dp);
  const V2 = h * cap(dp) * Pfr / Pf;
  return { h, V1, V2, kt: Math.min(V1, V2) };
}
// API 5C3 collapse (written out again here, independently of the page)
function apiCollapseRef(D, d, yp, sa = 0) {
  let Y = yp;
  if (sa > 0) { const r = sa / yp; Y = yp * (Math.sqrt(1 - 0.75 * r * r) - 0.5 * r); }
  const A = 2.8762 + 0.10679e-5 * Y + 0.21301e-10 * Y * Y - 0.53132e-16 * Y ** 3;
  const B = 0.026233 + 0.50609e-6 * Y;
  const C = -465.93 + 0.030867 * Y - 0.10483e-7 * Y * Y + 0.36989e-13 * Y ** 3;
  const ba = B / A, x = 3 * ba / (2 + ba);
  const F = 46.95e6 * x ** 3 / (Y * (x - ba) * (1 - x) ** 2), G = F * B / A;
  const t = (D - d) / 2, dt = D / t;
  const dtyp = (Math.sqrt((A - 2) ** 2 + 8 * (B + C / Y)) + (A - 2)) / (2 * (B + C / Y));
  const dtpt = Y * (A - F) / (C + Y * (B - G)), dtte = (2 + ba) / (3 * ba);
  if (dt <= dtyp) return 2 * Y * (dt - 1) / dt ** 2;
  if (dt <= dtpt) return Y * (A / dt - B) - C;
  if (dt <= dtte) return Y * (F / dt - G);
  return 46.95e6 / (dt * (dt - 1) ** 2);
}

(async () => {
  const { browser, page, errors } = await openApp();
  const E = (fn, arg) => page.evaluate(fn, arg);

  /* ================= A. Published API ratings ================= */
  const eng = await E(list => list.map(([od, wt, g]) => {
    const p = pipeOf(od, wt), yp = GRADES[g].yp, c = collapseRating(p.od, p.id, yp, 0);
    return { id: p.id, coll: c.p, regime: c.regime, dt: c.dt, burst: burstRating(p.od, p.id, yp), py: bodyYield(p.od, p.id, yp) };
  }), API_PIPES);
  let rows = ["| Pipe | D/t | Regime | Collapse pub. | Collapse BASIRA | Δ % | Burst pub. | Burst BASIRA | Δ % | Yield pub. klbf | Yield BASIRA | Δ % |",
              "|---|---|---|---|---|---|---|---|---|---|---|---|"];
  API_PIPES.forEach(([od, wt, g, pc, pb, py], i) => {
    const e = eng[i], name = `${od}" ${wt}# ${g}`;
    const dc = rel(round10(e.coll), pc), db = rel(round10(e.burst), pb), dy = rel(Math.round(e.py / 1000), py);
    check("A. API ratings vs published tables", `${name} collapse`, dc <= 0.005, `${round10(e.coll)} vs ${pc} psi`);
    check("A. API ratings vs published tables", `${name} internal yield`, db <= 0.002, `${round10(e.burst)} vs ${pb} psi`);
    check("A. API ratings vs published tables", `${name} body yield`, Math.abs(Math.round(e.py / 1000) - py) <= 1, `${Math.round(e.py / 1000)} vs ${py} klbf`);
    rows.push(`| ${name} | ${e.dt.toFixed(2)} | ${e.regime} | ${fmt(pc)} | ${fmt(round10(e.coll))} | ${(100 * (round10(e.coll) - pc) / pc).toFixed(2)} | ${fmt(pb)} | ${fmt(round10(e.burst))} | ${(100 * (round10(e.burst) - pb) / pb).toFixed(2)} | ${fmt(py)} | ${fmt(Math.round(e.py / 1000))} | ${(100 * (Math.round(e.py / 1000) - py) / py).toFixed(2)} |`);
  });
  tables.api = rows.join("\n");

  /* ================= B. API 5C3 factors, regimes, combined loading ================= */
  const fac = await E(list => list.map(r => apiCollapseFactors(r[0])), API_FACTORS);
  rows = ["| Yield psi | A | B | C | F | G | (D/t)yp | (D/t)pt | (D/t)te |", "|---|---|---|---|---|---|---|---|---|"];
  API_FACTORS.forEach((r, i) => {
    const f = fac[i];
    const ok = near(f.A, r[1], 0.0015) && near(f.B, r[2], 0.00015) && near(f.C, r[3], 2) && near(f.F, r[4], 0.0015) &&
               near(f.G, r[5], 0.00015) && near(f.DTyp, r[6], 0.02) && near(f.DTpt, r[7], 0.02) && near(f.DTte, r[8], 0.03);
    check("B. API 5C3 formula internals", `Table 1 factors & D/t limits @ ${r[0]} psi`, ok,
          `A ${f.A.toFixed(3)} B ${f.B.toFixed(4)} C ${f.C.toFixed(0)} F ${f.F.toFixed(3)} G ${f.G.toFixed(4)} · ${f.DTyp.toFixed(2)} / ${f.DTpt.toFixed(2)} / ${f.DTte.toFixed(2)}`);
    rows.push(`| ${fmt(r[0])} | ${f.A.toFixed(3)} (${r[1]}) | ${f.B.toFixed(4)} (${r[2]}) | ${f.C.toFixed(0)} (${r[3]}) | ${f.F.toFixed(3)} (${r[4]}) | ${f.G.toFixed(4)} (${r[5]}) | ${f.DTyp.toFixed(2)} (${r[6]}) | ${f.DTpt.toFixed(2)} (${r[7]}) | ${f.DTte.toFixed(2)} (${r[8]}) |`);
  });
  tables.factors = rows.join("\n");
  // continuity of the four collapse equations at the regime boundaries (the API limits are where they intersect)
  const cont = await E(() => [55000, 80000, 110000].map(yp => {
    const k = apiCollapseFactors(yp), out = [];
    for (const dt of [k.DTyp, k.DTpt, k.DTte]) {
      const t = 1, D = dt, a = collapseRating(D, D - 2 * t * (1 - 1e-7), yp).p, b = collapseRating(D, D - 2 * t * (1 + 1e-7), yp).p;
      out.push(Math.abs(a - b) / b);
    }
    return out;
  }));
  check("B. API 5C3 formula internals", "Collapse continuous across yield/plastic/transition/elastic limits", cont.flat().every(x => x < 0.002),
        `max jump ${(100 * Math.max(...cont.flat())).toFixed(3)} %`);
  const ypa = await E(() => { const r = 0.3; return collapseRating(10, 9, 80000, 0.3 * 80000); });
  const ypaRef = apiCollapseRef(10, 9, 80000, 0.3 * 80000);
  check("B. API 5C3 formula internals", "Combined loading: Ypa = Yp[√(1−0.75r²) − 0.5r] at σa = 0.3 Yp", rel(ypa.p, ypaRef) < 1e-9,
        `${ypa.p.toFixed(1)} vs reference ${ypaRef.toFixed(1)} psi`);
  const vme = await E(() => {
    // envelope points must sit exactly on σVME = Y
    const od = 9.625, id = 8.681, Y = 80000, env = vmeEnvelope(od, id, Y), As = Math.PI / 4 * (od * od - id * id);
    const errB = env.burst.map(p => Math.abs(vmeStress(od, id, p.y, 0, p.x * 1000) - Y) / Y);
    const errC = env.collapse.map(p => Math.abs(vmeStress(od, id, 0, -p.y, p.x * 1000) - Y) / Y);
    return Math.max(...errB, ...errC);
  });
  check("B. API 5C3 formula internals", "von Mises envelope points satisfy σVME = Yp", vme < 1e-9, `max error ${vme.toExponential(2)}`);
  // Lamé inner-wall stresses against the closed form for one load state
  const lame = await E(() => stressParts(7, 6.094, 9000, 3000, 250000));
  {
    const ro = 3.5, ri = 3.047, As = Math.PI * (ro * ro - ri * ri);
    const sh = (9000 * (ri * ri + ro * ro) - 2 * 3000 * ro * ro) / (ro * ro - ri * ri), sr = -9000, sz = 250000 / As;
    const v = Math.sqrt(0.5 * ((sz - sh) ** 2 + (sh - sr) ** 2 + (sr - sz) ** 2));
    check("B. API 5C3 formula internals", "Lamé hoop / radial / axial and von Mises at the inner wall", rel(lame.vme, v) < 1e-12 && rel(lame.sh, sh) < 1e-12,
          `σh ${fmt(lame.sh)} σr ${fmt(lame.sr)} σa ${fmt(lame.sz)} → σVME ${fmt(lame.vme)} psi`);
  }

  /* ================= C. Units & hydrostatics ================= */
  const hyd = await E(() => ({ p: PSI(1, 1000), g: G_SG, sg10: toSG(10), bf: 1 - 1.2 / 7.84 }));
  check("C. Units & hydrostatics", "1 sg over 1,000 m = 1,422.33 psi (9.80665 kPa/m)", near(hyd.p, 1000 * FT * G_REF, 0.01), `${hyd.p.toFixed(3)} psi`);
  check("C. Units & hydrostatics", "ppg auto-conversion 10 ppg → 1.198 sg", near(hyd.sg10, 10 / 8.3454, 0.001), `${hyd.sg10} sg`);

  /* ================= D. Directional — minimum curvature ================= */
  const dirJ = await E(() => {
    well.survey = []; PATH = null;
    const rows = [[0, 0, 45], [500, 0, 45]];
    for (let md = 530; md <= 800; md += 30) rows.push([md, 3 * (md - 500) / 30, 45]);
    rows.push([3000, 30, 45]);
    well.survey = rows;
    const a = pathAt(3000), b = pathAt(615), c = pathAt(800);
    return { a, b, c, dls: getPath().st[3].dls, build: getPath().st[3].build, tf: getPath().st[3].tf, sb: bendingStress(9.625, 650) };
  });
  {
    const R = 30 * 180 / (Math.PI * 3);
    const tvdEOB = 500 + R * Math.sin(30 * DEG), hdEOB = R * (1 - Math.cos(30 * DEG));
    const tvdTD = tvdEOB + 2200 * Math.cos(30 * DEG), hdTD = hdEOB + 2200 * Math.sin(30 * DEG);
    const hd = p => Math.hypot(p.n, p.e);
    check("D. Directional (minimum curvature)", "Build section end: TVD = KOP + R·sinθ, departure = R(1 − cosθ)",
          near(dirJ.c.tvd, tvdEOB, 1e-6) && near(hd(dirJ.c), hdEOB, 1e-6), `TVD ${dirJ.c.tvd.toFixed(4)} (${tvdEOB.toFixed(4)}) · HD ${hd(dirJ.c).toFixed(4)} (${hdEOB.toFixed(4)}) m`);
    check("D. Directional (minimum curvature)", "J-profile at TD (3,000 m MD)", near(dirJ.a.tvd, tvdTD, 1e-6) && near(hd(dirJ.a), hdTD, 1e-6) && near(dirJ.a.n, dirJ.a.e, 1e-9),
          `TVD ${dirJ.a.tvd.toFixed(4)} (${tvdTD.toFixed(4)}) · HD ${hd(dirJ.a).toFixed(4)} (${hdTD.toFixed(4)}) m`);
    const i615 = 3 * 115 / 30, t615 = 500 + R * Math.sin(i615 * DEG), h615 = R * (1 - Math.cos(i615 * DEG));
    check("D. Directional (minimum curvature)", "Interpolation inside a survey interval lies on the arc (615 m MD)",
          near(dirJ.b.tvd, t615, 1e-6) && near(hd(dirJ.b), h615, 1e-6) && near(dirJ.b.inc, i615, 1e-9), `inc ${dirJ.b.inc.toFixed(4)}° TVD ${dirJ.b.tvd.toFixed(4)} HD ${hd(dirJ.b).toFixed(4)}`);
    check("D. Directional (minimum curvature)", "DLS and build rate of a 3°/30 m build", near(dirJ.dls, 3, 1e-9) && near(dirJ.build, 3, 1e-9) && dirJ.tf && near(dirJ.tf.deg, 0, 1e-6),
          `DLS ${dirJ.dls.toFixed(4)} · build ${dirJ.build.toFixed(4)} °/30 m · toolface ${dirJ.tf && dirJ.tf.deg.toFixed(3)}°`);
    const kappa = 3 * DEG / (30 * 39.3701), sb = 30e6 * (9.625 / 2) * kappa;
    check("D. Directional (minimum curvature)", "Dogleg bending σb = E·(OD/2)·κ (9-5/8\" at 3°/30 m)", rel(dirJ.sb, sb) < 1e-4, `${dirJ.sb.toFixed(1)} vs ${sb.toFixed(1)} psi`);
  }
  // 3-D (turning) arc against numerical integration
  const dir3 = await E(() => {
    well.survey = [[0, 0, 0], [1000, 20, 30], [1100, 35, 70]]; PATH = null;
    const s = getPath().st; return { a: s[1], b: s[2], dls: s[1].dls, turn: s[1].turn, build: s[1].build, tf: s[1].tf };
  });
  {
    const r = integrateArc(tangent(20, 30), tangent(35, 70), 100);
    const dn = dir3.b.n - dir3.a.n, de = dir3.b.e - dir3.a.e, dv = dir3.b.tvd - dir3.a.tvd;
    const cosb = Math.cos(15 * DEG) - Math.sin(20 * DEG) * Math.sin(35 * DEG) * (1 - Math.cos(40 * DEG));
    const dlsRef = Math.acos(cosb) / DEG / 100 * 30;
    check("D. Directional (minimum curvature)", "3-D turning arc (20°/30° → 35°/70° over 100 m) vs numerical integration",
          near(dn, r.n, 1e-4) && near(de, r.e, 1e-4) && near(dv, r.tvd, 1e-4), `ΔN ${dn.toFixed(4)} (${r.n.toFixed(4)}) ΔE ${de.toFixed(4)} (${r.e.toFixed(4)}) ΔTVD ${dv.toFixed(4)} (${r.tvd.toFixed(4)})`);
    check("D. Directional (minimum curvature)", "Dogleg: cosβ = cosΔI − sinI₁sinI₂(1 − cosΔA)", near(dir3.dls, dlsRef, 1e-9), `${dir3.dls.toFixed(4)} vs ${dlsRef.toFixed(4)} °/30 m`);
    check("D. Directional (minimum curvature)", "Build / turn rates of the 3-D interval", near(dir3.build, 4.5, 1e-9) && near(dir3.turn, 12, 1e-9),
          `build ${dir3.build.toFixed(3)} turn ${dir3.turn.toFixed(3)} °/30 m`);
    check("D. Directional (minimum curvature)", "Toolface of a build-and-turn-right arc lies between 0° and 90°", dir3.tf && dir3.tf.deg > 0 && dir3.tf.deg < 90 && !dir3.tf.mag,
          `${dir3.tf && dir3.tf.deg.toFixed(2)}°`);
  }
  // kick-off from vertical and straight sections: published COMPASS rows (ft, °/100 ft). XTO Remuda North 103H survey
  // (benchmarks/compass-remuda-103h.json) and the plan sections of OXY Regal Lager 31_19 Fed Com 13H (COMPASS 5000.17)
  // https://ocdimage.emnrd.nm.gov/imaging/filestore/SantaFe/WF/20250731/30025548970000_07_31_2025_11_21_15.pdf
  const ko = await E(() => { const k = 3.28084, q = 100 / (30 * k), run = rows => { well.survey = rows.map(r => [r[0] / k, r[1], r[2]]); PATH = null; return getPath().st.map(s => ({ tvd: s.tvd * k, n: s.n * k, e: s.e * k, dls: s.dls * q, build: s.build * q, turn: s.turn * q, tf: s.tf })); };
    return { rem: run([[0, 0, 0], [172, 0.6, 137], [259, 0.9, 220]]), oxy: run([[0, 0, 0], [2770, 0, 0], [4570, 18, 42.75], [8905.64, 18, 42.75], [9678.84, 90.36, 359.63]]), tan: run([[0, 0, 0], [984, 10, 37.3], [2953, 10, 37.3], [4921, 10, 37.3]]), s: run([[0, 0, 0], [1000, 20, 120], [2000, 0, 0]]) }; });
  check("D. Directional (minimum curvature)", "COMPASS rows that start from vertical: build and turn rate (turn 0.00, not the azimuth change)", near(ko.rem[0].build, 0.35, 0.005) && near(ko.rem[0].turn, 0, 1e-9) && near(ko.rem[1].turn, 95.4, 0.01) && near(ko.oxy[1].build, 1, 0.005) && near(ko.oxy[1].turn, 0, 1e-9) && near(ko.oxy[3].build, 9.36, 0.005) && near(ko.oxy[3].turn, -5.58, 0.005) && near(ko.s[1].turn, 0, 1e-9),
        `turn ${ko.rem[0].turn.toFixed(2)} / ${ko.rem[1].turn.toFixed(2)} / ${ko.oxy[1].turn.toFixed(2)} / ${ko.oxy[3].turn.toFixed(2)} °/100 ft`);
  check("D. Directional (minimum curvature)", "COMPASS toolface: 42.75° at kick-off, −44.48° into the curve, none on a straight section", ko.oxy[1].tf.mag && near(ko.oxy[1].tf.deg, 42.75, 0.005) && near(ko.oxy[3].tf.deg, 360 - 44.48, 0.02) && !ko.oxy[2].tf && !ko.tan[1].tf && !ko.tan[2].tf,
        `${ko.oxy[1].tf.deg.toFixed(2)}° / ${(ko.oxy[3].tf.deg - 360).toFixed(2)}° / ${ko.tan[1].tf ? ko.tan[1].tf.deg.toFixed(1) : "—"}`);
  const tfs = await E(() => {
    const seg = rows => { well.survey = rows; PATH = null; return getPath().st[1].tf; };
    return { drop: seg([[0, 0, 0], [1000, 30, 90], [1100, 20, 90]]), right: seg([[0, 0, 0], [1000, 30, 90], [1100, 30, 110]]),
             left: seg([[0, 0, 0], [1000, 30, 90], [1100, 30, 70]]), vert: seg([[0, 0, 0], [1000, 0, 0], [1100, 10, 135]]) };
  });
  // the start of a 0→10° kick-off at azimuth 135° has its curvature towards 135° (magnetic toolface)
  const tfVert = await E(() => { well.survey = [[0, 0, 0], [1000, 0, 0], [1100, 10, 135]]; PATH = null; return getPath().st[1].tf; });
  check("D. Directional (minimum curvature)", "Toolface: drop 180°, turn right 90°, turn left 270°, kick-off from vertical = magnetic azimuth",
        near(tfs.drop.deg, 180, 1e-6) && tfs.right.deg > 80 && tfs.right.deg < 100 && tfs.left.deg > 260 && tfs.left.deg < 280 && tfVert.mag && near(tfVert.deg, 135, 1e-6),
        `drop ${tfs.drop.deg.toFixed(2)} · right ${tfs.right.deg.toFixed(2)} · left ${tfs.left.deg.toFixed(2)} · kick-off ${tfVert.deg.toFixed(2)} M`);
  // plan to target
  const plan = await E(() => {
    well.survey = []; PATH = null;
    well.targets = [{ name: "T1", tvd: 2300, n: 650, e: 420, radius: 25 }];
    document.getElementById("ptKOP").value = 600; document.getElementById("ptBUR").value = 2.5; document.getElementById("ptTD").value = 3600;
    renderTargets(); planToTargetUI();
    const m = targetMiss(well.targets[0]), pl = planBuildHold(600, 2.5, well.targets[0]);
    const vs = vsOf(m.p.n, m.p.e), rt = mdAt(tvdAt(1777.7));
    const out = { miss: m.miss, md: m.md, pl, vs, rt, vsA: vsAzimuth(), cl: closureOf(m.p.n, m.p.e) };
    well.targets = []; return out;
  });
  {
    // independent: hold angle from tan(θ) = (H − R(1−cosθ)) / (D − R sinθ) solved by bisection
    const R = 30 * 180 / (Math.PI * 2.5), H = Math.hypot(650, 420), D = 2300 - 600;
    const f = th => (H - R * (1 - Math.cos(th))) * Math.cos(th) - (D - R * Math.sin(th)) * Math.sin(th);
    let lo = 1e-6, hi = Math.PI / 2; for (let k = 0; k < 200; k++) { const m = (lo + hi) / 2; if (f(lo) * f(m) <= 0) hi = m; else lo = m; }
    const th = (lo + hi) / 2 / DEG;
    check("D. Directional (minimum curvature)", "Plan to target (KOP 600 m, 2.5°/30 m): hold angle vs independent bisection", near(plan.pl.theta, th, 1e-6),
          `${plan.pl.theta.toFixed(6)}° vs ${th.toFixed(6)}°, azimuth ${plan.pl.A.toFixed(3)}°`);
    check("D. Directional (minimum curvature)", "Planned path hits the target centre", plan.miss < 0.01, `miss ${plan.miss.toFixed(4)} m at ${plan.md.toFixed(1)} m MD`);
    check("D. Directional (minimum curvature)", "Vertical section towards the target = closure at the target", near(plan.vs, plan.cl.dist, 1e-3) && near(plan.vsA, Math.atan2(420, 650) / DEG, 1e-9),
          `VS ${plan.vs.toFixed(3)} · closure ${plan.cl.dist.toFixed(3)} m @ ${plan.cl.azi.toFixed(2)}°`);
    check("D. Directional (minimum curvature)", "MD ↔ TVD inversion round-trip", near(plan.rt, 1777.7, 1e-6), `${plan.rt.toFixed(6)} m`);
  }

  /* ================= E. CasingSeat ================= */
  const seat = await E(fm => {
    well.survey = []; PATH = null; well.formations = fm.map(r => r.slice()); well.manualShoes = null;
    const set = (id, v) => { const e = document.getElementById(id); if (e.type === "checkbox") e.checked = v; else e.value = v; };
    const base = () => { set("csTD", 3800); set("csMinSurf", 100); set("csTrip", 0.04); set("csKickMargin", 0.06); set("csKI", 0.06);
      set("csDiffLimit", 2200); set("csEnforceDS", true); set("csKickBasis", "emw"); set("csMinKT", 25); set("csBHALen", 150); set("csMethod", "bottomup"); };
    const snap = () => well.seats.list.map(s => ({ shoe: s.shoe, next: s.nextTD, mud: s.mud, kick: s.kickEMW, lim: s.limitEMW, gov: s.gov,
      ob: s.ds && s.ds.ob, kt: s.kt && s.kt.bbl, deep: s.isDeepest }));
    const out = {};
    base(); runCasingSeat(); out.basrah = snap();
    const p = seatParams();
    out.edge = well.seats.list.filter(s => !s.isDeepest && s.gov === "Kick tolerance").map(s => {
      const z = s.shoe - 1, mud = maxPore(z, s.nextTD) + p.trip;
      return { shoe: s.shoe, shallowerFails: kickEMWatShoe(z, s.nextTD, mud, p.ki) > frac(z) - p.km };
    });
    set("csMethod", "topdown"); runCasingSeat(); out.topdown = snap(); set("csMethod", "bottomup");
    set("csKickBasis", "volume"); runCasingSeat(); out.volume = snap();
    out.volEdge = well.seats.list.filter(s => /volume/.test(s.gov)).map((s, i, a) => {
      const L = well.seats.list, k = L.indexOf(s), hole = defaultHole(L[k + 1].od);
      const mud = maxPore(s.shoe - 1, s.nextTD) + p.trip;
      return { kt: s.kt.bbl, shallower: kickTolerance(s.shoe - 1, s.nextTD, mud, { ...p, kickBasis: "volume" }, hole).bbl };
    });
    set("csKickBasis", "emw");
    // differential sticking: normally pressured to 2,000 m, then a steep ramp
    well.formations = [[0, 1.03, 1.45], [2000, 1.04, 1.90], [2100, 1.60, 2.00], [3500, 1.85, 2.25]];
    set("csTD", 3500); set("csDiffLimit", 1000);
    set("csEnforceDS", false); runCasingSeat(); out.dsOff = snap(); out.dsOffWorst = well.seats.worstDS;
    set("csEnforceDS", true); runCasingSeat(); out.dsOn = snap(); out.dsOnWorst = well.seats.worstDS;
    well.formations = fm.map(r => r.slice()); base(); runCasingSeat();
    return out;
  }, BASRAH_FORMATIONS);
  {
    const G = "E. CasingSeat (seat selection & kick tolerance)";
    const okAll = seat.basrah.filter(s => !s.deep).every(s => s.kick <= s.lim + 1e-6);
    check(G, "Basrah well, bottom-up: every shoe passes kick EMW ≤ frac − KM", okAll,
          seat.basrah.map(s => `${s.shoe} m${s.deep ? "" : ` (${s.kick.toFixed(3)} ≤ ${s.lim.toFixed(3)})`}`).join(" · "));
    check(G, "Kick-governed shoes sit on the criterion (1 m shallower fails)", seat.edge.length && seat.edge.every(e => e.shallowerFails),
          seat.edge.map(e => e.shoe + " m").join(", "));
    check(G, "Top-down method also yields a valid programme", seat.topdown.filter(s => !s.deep).every(s => s.kick <= s.lim + 1e-6),
          seat.topdown.map(s => `${s.shoe} m [${s.gov}]`).join(" · "));
    check(G, "Volume criterion: every governed shoe has KT ≥ 25 bbl, 1 m shallower < 25 bbl",
          seat.volEdge.length && seat.volEdge.every(e => e.kt >= 25 - 1e-6 && e.shallower < 25),
          seat.volEdge.map(e => `${e.kt.toFixed(2)} / ${e.shallower.toFixed(2)} bbl`).join(" · ") + " — " + seat.volume.map(s => s.shoe + " m").join(", "));
    check(G, "Sticking limit violated when not enforced (control case)", seat.dsOffWorst > 1000, `worst overbalance ${fmt(seat.dsOffWorst)} psi`);
    check(G, "Sticking enforced: a shoe is moved deeper and every open hole is within 1,000 psi",
          seat.dsOnWorst <= 1000 && seat.dsOn.some(s => s.gov === "Differential sticking"),
          seat.dsOn.map(s => `${s.shoe} m [${s.gov}]`).join(" · ") + ` — worst ${fmt(seat.dsOnWorst)} psi`);
    rows = ["| Shoe m TVD | Next TD m | Mud next hole sg | Kick EMW sg | Frac − KM sg | Overbalance psi | KT bbl | Governed by |", "|---|---|---|---|---|---|---|---|"];
    seat.basrah.forEach(s => rows.push(`| ${fmt(s.shoe)} | ${s.deep ? "—" : fmt(s.next)} | ${s.deep ? "—" : s.mud.toFixed(3)} | ${s.deep ? "—" : s.kick.toFixed(3)} | ${s.lim.toFixed(3)} | ${s.ob == null ? "—" : fmt(s.ob)} | ${s.kt == null ? "—" : s.kt.toFixed(1)} | ${s.gov} |`));
    tables.seats = rows.join("\n");
  }
  // kick tolerance against a hand calculation in field units (classic well-control example)
  const ktE = await E(() => {
    const keep = well.formations; well.survey = []; PATH = null;
    well.formations = [[0, 1.03, 14 / 8.3454], [6000, 1.03, 14 / 8.3454]];          // LOT 14.0 ppg at the shoe
    const r = kickTolerance(5000 / FT, 10000 / FT, 11 / 8.3454, { ki: 0.5 / 8.3454, gasGrad: 0.1, bhaLen: 600 / FT }, 8.5);
    well.formations = keep; return r;
  });
  {
    // hand calculation, 0.052 psi/ft/ppg: Pfrac 3,640 psi, Pf 5,980 psi, h = 520/0.472 = 1,101.7 ft,
    // V1 = 600 ft × 0.02914 + 501.7 ft × 0.04590 = 40.5 bbl, V2 = 1,101.7 × 0.04590 × 3,640/5,980 = 30.8 bbl
    const hand = 30.78;
    const ref = ktRef({ S: 5000 / FT, D: 10000 / FT, mud: 11 / 8.3454, ki: 0.5 / 8.3454, frac: 14 / 8.3454, gasGrad: 0.1, hole: 8.5, dp: 5, bha: 6.5, bhaLenFt: 600 });
    check("E. CasingSeat (seat selection & kick tolerance)", "Kick tolerance: 8-1/2\" hole, LOT 14.0 ppg @ 5,000 ft, 11.0 ppg mud to 10,000 ft, KI 0.5 ppg",
          rel(ktE.bbl, ref.kt) < 1e-6 && rel(ktE.bbl, hand) < 0.01,
          `BASIRA ${ktE.bbl.toFixed(2)} bbl (shut-in ${ktE.V1.toFixed(2)}, circulating ${ktE.V2.toFixed(2)}) · reference ${ref.kt.toFixed(2)} · hand calc ${hand} bbl`);
  }

  /* ================= F. StressCheck load cases — independent spot checks ================= */
  const sc = await E(() => {
    well.survey = []; PATH = null; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain();
    const prod = well.strings.find(s => s.role === "Production"), inter = well.strings.find(s => s.role === "Intermediate");
    const e = evaluateString(prod), ei = evaluateString(inter);
    prod.lc.tDerate = false; const cold = evaluateString(prod); prod.lc.tDerate = true;
    const pick = (arr, name) => arr.find(c => c.name === name);
    const zi = z => e.zArr.indexOf(z);
    return {
      testP: prod.lc.testP, S: prod.shoe, mw: prod.mw, toc: prod.toc, cmtW: prod.lc.cmtW,
      evacShoe: pick(e.res.collapse, "Full evacuation").load[e.zArr.length - 1], evacMin: pick(e.res.collapse, "Full evacuation").min, evacMinCold: pick(cold.res.collapse, "Full evacuation").min,
      testTop: pick(e.res.burst, "Pressure test").load[0], rih0: pick(e.res.axial, "Running in hole").load[0],
      post0: pick(e.res.axial, "Post-cement static").load[0], cRateShoe: e.cRate[e.zArr.length - 1], axInstShoe: e.axSvc[e.zArr.length - 1],
      leakTop: pick(e.res.burst, "Tubing leak").load[0], leak: { P: prod.lc.leakResP, D: prod.lc.leakResDepth, g: prod.lc.leakGasGrad, pk: prod.lc.leakPkrMW },
      buck: ei.buck.cases.find(c => c.name === "Pressure test"), interTestP: inter.lc.testP,
      pore3800: pore(3800), frac2100: frac(2100), pore2100: pore(2100),
    };
  });
  {
    const G = "F. StressCheck load cases (independent spot checks)";
    const S = 3800 * FT, P = v => G_REF * v;                       // gradient psi/ft
    // full evacuation of 7" 32# P-110 at the shoe: external = 1.61 sg mud, internal empty
    const evac = P(1.61) * S, cr = apiCollapseRef(7, 6.094, 110000, 0);
    check(G, "Full evacuation load at the shoe = mud hydrostatic (1.61 sg × 3,800 m)", rel(sc.evacShoe, evac) < 1e-6, `${fmt(sc.evacShoe)} vs ${fmt(evac)} psi`);
    check(G, "Full-evacuation collapse SF, no temperature deration = API rating / load (shoe in axial compression)", rel(sc.evacMinCold, cr / evac) < 2e-3,
          `SF ${sc.evacMinCold.toFixed(4)} vs ${(cr / evac).toFixed(4)}`);
    const Tf = (27 + 2.7 * 38) * 1.8 + 32, yT = 110000 * (1 - 0.0003 * (Tf - 70)), crT = apiCollapseRef(7, 6.094, yT, 0);
    check(G, "Same with temperature deration: yield less 0.03 %/°F above 70 °F at 3,800 m", rel(sc.evacMin, crT / evac) < 2e-3,
          `SF ${sc.evacMin.toFixed(4)} vs ${(crT / evac).toFixed(4)} at ${fmt(Tf)} °F, yield ${fmt(yT)} psi`);
    check(G, "Pressure test at surface = test pressure (pp_sw backup is 0 at surface)", near(sc.testTop, sc.testP, 1e-6), `${fmt(sc.testTop)} psi`);
    // MASP default: min(frac@shoe − gas column, pore@next TD − gas column), rounded up to 100 psi
    // Running in hole at surface: buoyed weight + shock 0.9161·V·As·√(E·ρ)
    const As = Math.PI / 4 * (49 - 6.094 ** 2), W = 32 * S * (1 - 1.61 / 7.84), shock = 0.9161 * 2 * As * Math.sqrt(30e6 * 0.283);
    // tolerance 1e-5: the engine uses API's 0.7854 for π/4 (2·10⁻⁶ relative)
    check(G, "Running in hole at surface = buoyed weight + shock (2 ft/s)", rel(sc.rih0, W + shock) < 1e-5, `${fmt(sc.rih0)} vs ${fmt(W + shock)} lbf (shock ${fmt(shock)})`);
    // Post-cement static at surface: air weight + Pi·Ai − Pe·Ao at the shoe, slurry 1.90 below TOC 1,980 m
    const Ai = Math.PI / 4 * 6.094 ** 2, Ao = Math.PI / 4 * 49;
    const pe = P(1.61) * 1980 * FT + P(1.90) * (3800 - 1980) * FT, pi = P(1.61) * S;
    const post = 32 * S + pi * Ai - pe * Ao;
    check(G, "Post-cement static at surface = W_air + Pi·Ai − Pe·Ao (piston at the shoe)", rel(sc.post0, post) < 1e-5, `${fmt(sc.post0)} vs ${fmt(post)} lbf`);
    // tubing leak at surface: SITP = Pres − gas·D
    const sitp = sc.leak.P - sc.leak.g * sc.leak.D * FT, presRef = P(sc.pore3800) * S;
    check(G, "Tubing leak: Pres = pore at 3,800 m, SITP = Pres − 0.10 psi/ft × D at surface", rel(sc.leak.P, presRef) < 1e-3 && rel(sc.leakTop, sitp) < 1e-9,
          `Pres ${fmt(sc.leak.P)} psi · SITP ${fmt(sc.leakTop)} vs ${fmt(sitp)} psi`);
    // buckling of the 9-5/8" 47# intermediate under its pressure test, just above TOC (worked by hand in README)
    const b = sc.buck, I = Math.PI / 64 * (9.625 ** 4 - 8.681 ** 4), w = 47 / 12 * (1 - 1.34 / 7.84);
    const Fsin = 2.55 * Math.cbrt(30e6 * I * w * w);
    check(G, "Buckling, vertical well: Fsin = 2.55·(E·I·w²)^⅓ for 9-5/8\" 47# in 1.34 sg", rel(b.Fsin, Fsin) < 1e-9, `${fmt(b.Fsin)} vs ${fmt(Fsin)} lbf`);
    check(G, "Buckling: pressure test drives the free 9-5/8\" above TOC into helical buckling", b.state === "helical" && b.Feff < -b.Fhel,
          `Feff ${fmt(b.Feff)} lbf vs Fhel ${fmt(b.Fhel)} lbf at ${fmt(b.z)} m`);
  }

  /* ================= F2. v4.1 StressCheck method, against published StressCheck / COMPASS values ================= */
  {
    const G = "F2. Landmark method (v4.1)", rd = f => JSON.parse(fs.readFileSync(path.join(__dirname, "benchmarks", f), "utf8"));
    const O = rd("stresscheck-oxy-blanket.json"), RM = rd("compass-remuda-103h.json");
    // von Mises on 87.5 % wall written out here from Lamé's equations, checked against the engine for arbitrary loads
    const ref = (od, id, pi, pe, F, sb, wall) => { const ro = od / 2, ri = ro - (od - id) / 2 * wall, d = ro * ro - ri * ri; let w = 0;
      for (const r of [ri, ro]) for (const q of [1, -1]) { const h = (pi * ri * ri - pe * ro * ro + (pi - pe) * ri * ri * ro * ro / (r * r)) / d, s = (pi * ri * ri - pe * ro * ro - (pi - pe) * ri * ri * ro * ro / (r * r)) / d, z = F / (Math.PI * d) + q * sb * r / ro;
        w = Math.max(w, Math.sqrt(((z - h) ** 2 + (h - s) ** 2 + (s - z) ** 2) / 2)); } return w; };
    const cases = [[7.625, 6.875, 9000, 3000, -5e4, 16000], [9.625, 8.681, 500, 6000, 3e5, 0], [7, 6.094, 12000, 0, 1e5, 4000]];
    const eng = await E(cs => cs.map(c => [triaxialParts(...c, false).vme, triaxialParts(...c, true).vme]), cases);
    check(G, "Triaxial stress = Lamé at both walls + bending at each radius, nominal and 87.5 % wall", cases.every((c, i) => rel(eng[i][0], ref(...c, 1)) < 1e-9 && rel(eng[i][1], ref(...c, 0.875)) < 1e-9), `${cases.length} load sets`);
    // miss distances of the published COMPASS target table
    const miss = await E(({ rows, T, vs }) => { const k = 3.28084; well.targets = []; well.vsAzi = vs; setSurvey(rows.map(r => [r[0] / k, r[1], r[2]]));
      const o = T.map(t => targetMiss({ tvd: t.tvd / k, n: t.n / k, e: t.e / k, radius: 0 }).miss * k); well.survey = []; PATH = null; well.vsAzi = null; return o; }, { rows: RM.rows, T: RM.targets, vs: RM.vsAzimuth });
    check(G, "Target miss = COMPASS 'misses target center by' (4 targets, horizontal well)", miss.every((m, i) => near(m, RM.targets[i].compassMiss, 0.05)), miss.map((m, i) => `${m.toFixed(2)}/${RM.targets[i].compassMiss.toFixed(2)}`).join(", ") + " ft");
    // projects from before v4.1 keep their results: load a v4.0 file through the real file input
    const legacy = await E(fm => { well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain(); well.appVersion = "4.0"; well.strings.forEach(s => { for (const k of ["svcAx", "tDerate", "burstWall", "collProfile", "extWH"]) delete s.lc[k]; }); delete well.interp; delete well.geo; const o = { ...well, seatParams: { csTD: "3800", csKI: "0.06" } }; return JSON.stringify(o); }, BASRAH_FORMATIONS);
    await page.setInputFiles("input[type=file]", { name: "old.json", mimeType: "application/json", buffer: Buffer.from(legacy) });
    await page.waitForFunction(() => well.interp === "emw", null, { timeout: 5000 });
    const lg = await E(() => ({ off: well.strings.every(s => !s.lc.svcAx && !s.lc.tDerate && !s.lc.burstWall && s.lc.collProfile === "fluid"), p: seatParams(), sf: evaluateWell().map(e => ["burst", "collapse", "axial", "vme"].map(k => governing(e.sc, k).min)) }));
    // values given by BASIRA v4.0 (commit fe21980) for the seeded four-string well
    const V40 = [[4.16473, 2.94522, 8.49245, 4.43835], [2.52487, 1.59014, 5.77365, 2.54487], [1.27223, 1.18778, 2.10068, 1.39559], [1.65742, 1.23891, 2.04204, 1.64744]];
    check(G, "A v4.0 project opens with the v4.0 method and seat criteria", lg.off && lg.p.kiBase === "mud" && lg.p.kickBasis === "emw", `kick intensity over ${lg.p.kiBase}, basis ${lg.p.kickBasis}`);
    check(G, "… and gives the v4.0 safety factors", lg.sf.every((r, i) => r.every((v, j) => near(v, V40[i][j], 2e-5))), lg.sf.map(r => r.map(v => v.toFixed(3)).join("/")).join("  "));
    await E(() => { well.strings.forEach(s => Object.assign(s.lc, { svcAx: true, tDerate: true })); well.interp = "psi"; document.getElementById("csKIBase").value = "pore"; });
  }

  /* ================= F5. v4.3 connections, wear, buckling bending, drag, design readiness ================= */
  {
    const G = "F5. Connections, wear, drag and design readiness (v4.3)";
    const R = await E(fm => { const k0 = JSON.stringify(well); const out = {}; well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; well.targets = []; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain(); well.strings.forEach(fillLCDefaults);
      out.conn = [["STC", "8.625", 24, "J-55"], ["LTC", "5.5", 17, "L-80"], ["LTC", "7", 29, "P-110"], ["LTC", "9.625", 43.5, "L-80"]].map(c => apiConnection(...c).ten / 1000);
      out.none = apiConnection("LTC", "13.375", 68, "L-80");
      out.btc = [["BTC", "13.375", 54.5, "J-55"], ["BTC", "13.375", 61, "J-55"], ["BTC", "13.375", 68, "J-55"], ["BTC", "10.75", 45.5, "J-55"]].map(c => apiConnection(...c).ten / 1000);
      out.sf = [["BTC", "20", 94, "J-55", 122824, 11.41], ["LTC", "9.625", 43.5, "N-80", 329169, 2.51], ["BTC", "9.625", 43.5, "N-80", 329169, 3.26]].map(c => [apiConnection(...c).ten / c[4], c[5]]);
      out.press = [apiConnection("LTC", "7", 38, "P-110").burst, apiConnection("BTC", "5.5", 20, "P-110").burst];
      const st = well.strings[2], sec = st.sections[0]; Object.assign(st.lc, { op: true, opF: 100000, tDerate: false });
      const ten = () => evaluateString(st).res.axial.find(a => a.name === "Overpull").min, T0 = ten(); sec.conn = "STC"; const T1 = ten(); sec.connTen = 2e5; const T2 = ten(); sec.connTen = null; sec.conn = ""; const P = pipeAt(st, 100);
      out.ten = [T1 / T0, apiConnection("STC", sec.od, sec.wt, sec.grade).ten / bodyYield(P.od, P.id, P.yp), T2 / T0, 2e5 / bodyYield(P.od, P.id, P.yp)];
      // wear: set the allowance to the allowable wear and the factor must fall to the design factor
      const w = allowableWear(evaluateString(st)), df = DF(); st.lc.wear = w.burst; const b = evaluateString(st).res.mins.burst; st.lc.wear = w.collapse; const c = evaluateString(st).res.mins.collapse; st.lc.wear = 0; out.wear = [b / df.burst, c / df.collapse, w.burst, w.collapse];
      // buckling bending
      const pr = well.strings[3], lk = { ...pr.lc }; for (const k of ["kick", "disp", "test", "greenCmt", "evac", "lost", "cmt", "rih", "op", "postCmt", "greenAx"]) pr.lc[k] = false; pr.lc.buckVME = false; const v0 = evaluateString(pr); pr.lc.buckVME = true; const v1 = evaluateString(pr);
      const leak = v1.res.burst.find(x => x.name === "Tubing leak").c, i = leak.sbk.reduce((m, v, j, a) => v > a[m] ? j : m, 0), q = v1.pipes[i], z = v1.zArr[i];
      out.buck = [triaxialParts(q.od, q.id, leak.pi(z), leak.pe(z), leak.ax[i], leak.sbk[i], false).vme, v1.res.vme.stress[i], v1.res.vme.names[i], v0.res.vme.stress[i], leak.sbk[i]]; pr.lc = lk;
      // drag in a straight 50° hold and over a build
      const seed = sv => { well.survey = sv; PATH = null; }, s9 = well.strings.find(x => x.role === "Production"); Object.assign(s9.lc, { ffCased: 0.2, ffOpen: 0.35, op: false });
      seed([[0, 50, 30], [3800, 50, 30]]); const d = dragCheck(evaluateString(s9)), p9 = pipeAt(s9, 10), W = p9.wt * 3.28084 * (1 - s9.mw / 7.84), th = 50 * Math.PI / 180, prior = well.strings[2].shoe;
      const f = sg => W * ((3800 - prior) * (Math.cos(th) + sg * 0.35 * Math.sin(th)) + prior * (Math.cos(th) + sg * 0.2 * Math.sin(th)));
      out.hold = [d.up, f(1), d.dn, f(-1)];
      const sv = [[0, 0, 0], [800, 0, 0]]; for (let a = 2; a <= 70; a += 2) sv.push([800 + a * 15, a, 60 + a / 2]); sv.push([3800, 70, 95]); seed(sv);
      const g = dragCheck(evaluateString(s9)); let up = 0, dn = 0; const ta = m => pathAt(m).t, dz = 0.5;     // independent: 0.5 m steps, inclination / azimuth form
      for (let m = 3800; m > 0; m -= dz) { const A = pathAt(m - dz), B = pathAt(m), az = x => Math.atan2(x.t[1], x.t[0]), im = (A.inc + B.inc) / 2 * Math.PI / 180, di = (A.inc - B.inc) * Math.PI / 180, da = A.inc > 0.01 && B.inc > 0.01 ? az(A) - az(B) : 0, mu = m <= prior ? 0.2 : 0.35;
        const N = F => Math.hypot(F * da * Math.sin(im), F * di + W * dz * Math.sin(im)); const nu = N(up), nd = N(dn); up += W * dz * Math.cos(im) + mu * nu; dn += W * dz * Math.cos(im) - mu * nd; }
      out.build = [g.up, up, g.dn, dn];
      // readiness
      well.survey = []; PATH = null; well.confirm = null; well.indep = null; recalcAll(false); renderWellSummary(); out.r0 = [lastWell.ready.status, lastWell.ready.items.filter(x => /Connection not stated/.test(x.msg)).length];
      well.strings.forEach(x => x.sections.forEach(y => y.conn = "BTC")); CONFIRMS.forEach(x => setConfirm(x[0], true)); out.r1 = [lastWell.ready.status, lastWell.ready.items.filter(x => x.level === "open").map(x => x.area + ": " + x.msg)];
      document.getElementById("rdBy").value = "<img src=x onerror=window.__x=1>"; document.getElementById("rdTool").value = "StressCheck"; setIndependent(); out.r2 = [lastWell.ready.status, document.getElementById("wsArea").querySelectorAll("img").length];
      well.formations[1][1] += 0.01; renderWellSummary(); out.r3 = [lastWell.ready.status, confirmed("formation"), lastWell.ready.indOK];
      Object.assign(well, JSON.parse(k0)); delete well.confirm; delete well.indep; PATH = null; recalcAll(false); return out; }, BASRAH_FORMATIONS);
    check(G, "API joint strength = published 244 / 338 / 797 / 813 klbf (8-5/8 24 J-55 STC, 5-1/2 17 L-80, 7 29 P-110 and 9-5/8 43.5 L-80 LTC)", [244, 338, 797, 813].every((v, i) => Math.round(R.conn[i]) === v) && R.none === null, R.conn.map(v => v.toFixed(1)).join(" / "));
    check(G, "Buttress joint strength = published 909 / 1,025 / 1,140 / 796 klbf (13-3/8 54.5, 61, 68 and 10-3/4 45.5 J-55)", [909, 1025, 1140, 796].every((v, i) => Math.abs(R.btc[i] - v) < 1), R.btc.map(v => v.toFixed(1)).join(" / "));
    check(G, "Connection tension factors of a published plan: 20 94 J-55 BTC, 9-5/8 43.5 N-80 LTC and BTC", R.sf.every(v => Math.abs(v[0] - v[1]) < 0.011), R.sf.map(v => `${v[0].toFixed(2)} (published ${v[1]})`).join(", "));
    check(G, "Connection pressure = published 9,520 psi (7 38 P-110 LTC, leak) and 12,360 psi (5-1/2 20 P-110 BTC, coupling yield)", near(R.press[0], 9520, 5) && near(R.press[1], 12360, 5), R.press.map(v => fmt(v, 0)).join(" / "));
    check(G, "Tension factor follows the thread; a typed rating wins", near(R.ten[0], R.ten[1], 1e-9) && near(R.ten[2], R.ten[3], 1e-9), R.ten.map(v => v.toFixed(3)).join(" / "));
    check(G, "Wear allowance set to the allowable wear brings burst and collapse to the design factor", near(R.wear[0], 1, 2e-3) && near(R.wear[1], 1, 2e-3), `${R.wear[2].toFixed(1)} % / ${R.wear[3].toFixed(1)} %`);
    check(G, "Helical-buckling bending enters the triaxial stress of its own case", R.buck[2] === "Tubing leak" && near(R.buck[0], R.buck[1], 1e-6) && R.buck[1] > R.buck[3], `${fmt(R.buck[3], 0)} → ${fmt(R.buck[1], 0)} psi with ${fmt(R.buck[4], 0)} psi bending`);
    check(G, "Drag in a straight hold = W·(cosθ ± μ·sinθ)", near(R.hold[0] / R.hold[1], 1, 1e-6) && near(R.hold[2] / R.hold[3], 1, 1e-6), R.hold.map(v => fmt(v / 1000, 1)).join(" / ") + " klbf");
    check(G, "Drag over a turning build = Johancsik in inclination / azimuth form, 0.5 m steps", near(R.build[0] / R.build[1], 1, 0.01) && near(R.build[2] / R.build[3], 1, 0.01), R.build.map(v => fmt(v / 1000, 1)).join(" / ") + " klbf");
    check(G, "Readiness: open on defaults, ready when stated and confirmed, checked when recorded, lapses on a data change", R.r0[0] === "open" && R.r0[1] === 4 && R.r1[0] === "ready" && R.r2[0] === "checked" && R.r2[1] === 0 && R.r3[0] === "open" && R.r3[1] === "changed" && !R.r3[2], [R.r0[0], R.r1[0], R.r2[0], R.r3[0]].join(" → ") + (R.r1[1].length ? " " + R.r1[1].join(" | ") : ""));
  }

  {
    const G = "F7. Pore and fracture table pasted in psi, ppg or sg (v4.3.2)";
    const R = await E(() => { const k0 = JSON.stringify(well); const P = (txt) => { document.getElementById("fmPaste").value = txt; pasteFm("replace"); return [well.formations.map(r => r.slice()), document.getElementById("fmPasteInfo").textContent]; };
      const z = [500, 1000, 2000, 3000], sgP = [1.05, 1.1, 1.2, 1.5], sgF = [1.6, 1.7, 1.9, 2.1];
      const out = { psi: P("m\tpore psi\tfrac psi\n0\t0\t0\n" + z.map((d, i) => [d, 0.4335275 * 3.28084 * d * sgP[i], 0.4335275 * 3.28084 * d * sgF[i]].join("\t")).join("\n")), ppg: P(z.map((d, i) => [d, sgP[i] * 8.345, sgF[i] * 8.345].join("\t")).join("\n")), sg: P(z.map((d, i) => [d, sgP[i], sgF[i]].join("\t")).join("\n")) };
      const before = JSON.stringify(well.formations); out.bar = P(z.map((d, i) => [d, 0.0980665 * d * sgP[i], 0.0980665 * d * sgF[i]].join("\t")).join("\n"))[1]; out.kept = JSON.stringify(well.formations) === before;
      Object.assign(well, JSON.parse(k0)); recalcAll(false); return out; });
    const ok = t => t.length === 4 && t.every((r, i) => near(r[1], [1.05, 1.1, 1.2, 1.5][i], 1e-3) && near(r[2], [1.6, 1.7, 1.9, 2.1][i], 1e-3));
    check(G, "The same profile in psi (with header and surface row), ppg and sg gives the same table", ok(R.psi[0]) && ok(R.ppg[0]) && ok(R.sg[0]) && /psi/.test(R.psi[1]) && /ppg/.test(R.ppg[1]) && !/converted/.test(R.sg[1]), R.psi[0].map(r => r[1]).join(" / "));
    check(G, "A table in bar is refused and the table in use is kept", /Not imported/.test(R.bar) && R.kept, R.bar);
    const C = await E(() => { const k0 = JSON.stringify(well); well.formations = [[0, 1.0, 1.5], [1000, 1.1, 1.7], [2500, 1.5, 2.3], [3500, 1.2, 1.9]]; PATH = null; recalcAll(false); switchTab("formation"); drawFmChart(); drawMudChart();
      const out = ["fmChart", "mudChart", "burstChart", "collapseChart", "axialChart", "vmeChart"].map(id => { const c = charts[id]; if (!c) return [id, -1]; const X = c.scales.x, Y = c.scales.y; let n = 0;
        c.data.datasets.forEach(d => d.data.forEach(p => { if (p && Number.isFinite(p.x) && Number.isFinite(p.y) && (p.x < X.min - 1e-6 || p.x > X.max + 1e-6 || p.y < Y.min - 1e-6 || p.y > Y.max + 1e-6)) n++; })); return [id, n]; });
      Object.assign(well, JSON.parse(k0)); PATH = null; recalcAll(false); return out; });
    check(G, "Every point of every chart lies inside its axes when the profile peaks at mid-depth", C.every(c => c[1] === 0), C.map(c => c.join(" ")).join(" / "));
  }

  /* ================= F8. v4.4 initial conditions, temperature table, gas law, and the MP4-12C design ================= */
  {
    const G = "F8. Initial conditions, temperature table, gas kick and the MP4-12C design (v4.4)";
    const R = await E(fm => { const k0 = JSON.stringify(well), out = {}; well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; RUN_T = null; well.targets = []; well.geo = { surfC: 25, gradC: 3 }; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain();
      geoPtsEdit("2000, 90\n0 30\n3000, 150"); out.t = [0, 1000, 2000, 2500, 3500].map(tempCAt); geoPtsEdit("12 abc"); out.kept = well.geo.pts.length; geoPtsEdit(""); out.back = tempCAt(1000);
      const st = well.strings[2], lc = st.lc; Object.assign(lc, { svcAx: true, caseTemp: false, svcDT: 0, greenCmt: true, greenP: 2000, evac: true, kick: true, op: true, opF: 60000, tDerate: false, burstWall: false, greenHold: false, pickF: 0 }); delete (lc._auto || {}).greenP;
      const P = pipeAt(st, 100), Ai = Math.PI / 4 * P.id ** 2, tocT = st.toc, iOf = (e, z) => e.zArr.reduce((b, v, i) => Math.abs(v - z) < Math.abs(e.zArr[b] - z) ? i : b, 0), ax = z => { const e = evaluateString(st), i = iOf(e, z); return e.res.collapse.find(c => c.name === "Full evacuation").c.ax[i]; };
      const zs = [tocT / 2, tocT + 150], b = zs.map(ax); lc.pickF = 70000; out.pick = zs.map((z, i) => ax(z) - b[i]); lc.pickF = 0; lc.greenHold = true; const h = evaluateString(st), i1 = iOf(h, zs[1]), i0 = iOf(h, zs[0]); const H = h.res.collapse.find(c => c.name === "Full evacuation").c.ax;
      out.hold = [H[i0] - b[0], H[i1] - b[1]]; out.PA = 2000 * Ai; out.track = (PSI(lc.greenLead || lc.cmtW, 1) - PSI(lc.greenDispl || st.mw, 1)) * (tvdAt(st.shoe) - tvdAt(lc.greenFloat ?? st.shoe)) * Ai; out.toc = tocT; lc.greenHold = false;
      // overpull governs nothing else: compare its own triaxial stress with the hand formula at setting-depth mud pressure
      const ev = evaluateString(st), c = ev.res.axial.find(a => a.name === "Overpull"), z = 300, q = pipeAt(st, z), F = c.load[iOf(ev, z)], z1 = ev.zArr[iOf(ev, z)]; Object.assign(lc, { evac: false, kick: false, greenCmt: false, test: false, lost: false, disp: false, lostH2O: false, cmt: false, leak: false, rih: false, postCmt: false, opF: 200000, caseTemp: true });
      ["bop", "fracGas", "gasMud", "stim", "inj", "abPkr", "daB", "drillAhead", "preCmt", "greenAx", "svc"].forEach(k => lc[k] = false); const e2 = evaluateString(st), j = iOf(e2, z), F2 = e2.res.axial.find(a => a.name === "Overpull").load[j];
      out.op = { z: e2.zArr[j], sf: e2.res.vme.sf[j], name: e2.res.vme.names[j], F: F2, od: q.od, id: q.id, p: PSI(st.mw, tvdAt(e2.zArr[j])), y: q.yp, df: DF().vme };
      out.Z = [[2000, 540], [5000, 620], [9000, 700], [14000, 760]].map(([p, T]) => [p, T, gasZ(p, T, 0.7)]); out.w41 = pipeOf("7", 41); WT_SWAPS.length = 0; const w = { ...JSON.parse(JSON.stringify(st)), od: "7", sections: [{ to: st.shoe, od: "7", wt: 40.9, grade: "P-110", hole: 8.5 }] }; normalizeString(w); out.swap = [w.sections[0].wt, WT_SWAPS.slice()]; WT_SWAPS.length = 0;
      Object.assign(well, JSON.parse(k0)); PATH = null; RUN_T = null; recalcAll(false); return out; }, BASRAH_FORMATIONS);
    check(G, "Temperature table: straight lines between rows, last slope below, bad text refused, blank returns to the gradient", [30, 60, 90, 120, 180].every((v, i) => near(R.t[i], v, 1e-9)) && R.kept === 3 && near(R.back, 55, 1e-9), R.t.join(" / ") + " °C");
    check(G, "Pick-up after the cement sets pulls the free pipe and not the cemented pipe", near(R.pick[0], 70000, 1) && near(R.pick[1], 0, 1), R.pick.map(v => fmt(v)).join(" / ") + " lbf");
    // held pressure: F0 + P·Ai, and the later case loses the same pressure. Cemented: −2ν·P·Ai. Free, ends fixed: the mean of the same change, so equal here
    check(G, "Test pressure held while the cement sets: + P·Ai locked in, − 2ν·P·Ai when it is released", R.hold.every(v => rel(v, R.PA * (1 - 0.6) + R.track) < 0.002), `${R.hold.map(v => fmt(v)).join(" / ")} against ${fmt(R.PA * 0.4 + R.track)} lbf, of which ${fmt(R.track)} is the wet cement in the shoe track`);
    { const o = R.op, As = Math.PI / 4 * (o.od ** 2 - o.id ** 2), sf = o.y / (o.F / As + o.p); check(G, "Overpull triaxial: worst force with the mud pressure of the setting depth (σz + p by hand)", /Overpull/.test(o.name) && rel(o.sf, sf) < 0.002, `${o.sf.toFixed(3)} against ${sf.toFixed(3)}, ${fmt(o.F)} lbf, ${fmt(o.p)} psi`); }
    { // Dranchuk–Abou-Kassem, a different equation of state from the app's Hall–Yarborough; same Sutton pseudo-criticals
      const A = [0.3265, -1.07, -0.5339, 0.01569, -0.05165, 0.5475, -0.7361, 0.1844, 0.1056, 0.6134, 0.721], g = 0.7, pc = 756.8 - 131 * g - 3.6 * g * g, Tc = 169.2 + 349.5 * g - 74 * g * g;
      const dak = (p, T) => { const P = p / pc, t = T / Tc; let lo = 0.2, hi = 3.5; const h = z => { const r = 0.27 * P / (z * t); return 1 + (A[0] + A[1] / t + A[2] / t ** 3 + A[3] / t ** 4 + A[4] / t ** 5) * r + (A[5] + A[6] / t + A[7] / t ** 2) * r * r - A[8] * (A[6] / t + A[7] / t ** 2) * r ** 5 + A[9] * (1 + A[10] * r * r) * r * r / t ** 3 * Math.exp(-A[10] * r * r) - z; }; for (let i = 0; i < 80; i++) { const m = (lo + hi) / 2; h(m) > 0 ? lo = m : hi = m; } return (lo + hi) / 2; };
      check(G, "Gas deviation factor agrees with a second equation of state (Dranchuk–Abou-Kassem)", R.Z.every(([p, T, z]) => rel(z, dak(p, T)) < 0.02), R.Z.map(([p, T, z]) => `${z.toFixed(3)}/${dak(p, T).toFixed(3)}`).join(", ")); }
    check(G, '7" 41# is in the catalogue (wall 0.590 in); a weight that is not there becomes the nearest one and is reported', R.w41 && near(R.w41.id, 5.82, 1e-9) && R.swap[0] === 41 && R.swap[1].length === 1, `ID ${R.w41.id}; ${R.swap[1].join()}`);
    const X = await E(fm => { const k0 = JSON.stringify(well); well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; RUN_T = null; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain();
      const st = well.strings[2], lc = st.lc, prior = well.strings[1].shoe; Object.assign(lc, { evac: true, test: true, extMixW: 1.0, extWH: 0 }); st.toc = prior - 200; const zs = [st.toc / 2, prior - 50, st.shoe - 1], out = { mw: st.mw, toc: st.toc };
      const run = o => { const keep = { ...lc }; Object.assign(lc, o); const e = evaluateString(st), i = zs.map(z => e.zArr.reduce((b, v, j) => Math.abs(v - z) < Math.abs(e.zArr[b] - z) ? j : b, 0)), c = e.res.collapse.find(x => x.name === "Full evacuation"), b = e.res.burst.find(x => x.name === "Pressure test"); const q = { z: i.map(j => e.zArr[j]), c: i.map(j => c.c.pe(e.zArr[j], e.zArr[j])), b: i.map(j => b.c.pe(e.zArr[j], e.zArr[j])), min: [e.res.mins.burst, e.res.mins.collapse, e.res.mins.axial, e.res.vme.min] }; Object.assign(lc, keep); return q; };
      out.on = run({ extProfile: "fluid_pp", collProfile: "fluid_pp" }); out.off = run({ extProfile: "fluid_pp", collProfile: "fluid_pp", extOH: false, collOH: false, collMixW: 1.2 });
      out.same = [run({ collProfile: "fluid" }).min, run({ collProfile: "fluid_pp", collOH: false, collMixW: st.mw }).min]; out.pore = out.on.z.map(z => PSI(pore(z), z));
      const old = JSON.parse(JSON.stringify(st)); old.lc.collProfile = "fluid_pp"; ["extOH", "collOH", "collMixW"].forEach(k => delete old.lc[k]); normalizeString(old); out.oldKeys = [old.lc.extOH, old.lc.collOH, old.lc.collMixW];
      Object.assign(well, JSON.parse(k0)); PATH = null; RUN_T = null; recalcAll(false); return out; }, BASRAH_FORMATIONS);
    { const psi = (d, z) => d * 0.433 * 3.28084 * z, h = (z, below) => z <= X.toc ? X.mw * z : X.mw * X.toc + below * (z - X.toc), g = X.pore[0] && X.on.c[0] / (X.mw * X.on.z[0]), ok = (a, b) => rel(a, b) < 1e-3;
      check(G, "Fluid gradients w/ pore pressure, option on: mud to TOC, gradient below TOC to the previous shoe, pore pressure in the open hole", ok(X.on.c[1], g * h(X.on.z[1], 1)) && ok(X.on.c[2], X.pore[2]) && ok(X.on.b[2], X.pore[2]) && rel(g, psi(1, 1)) < 0.005, X.on.c.map(v => fmt(v)).join(" / ") + " psi");
      check(G, "Option off: the gradient below TOC carries on to the shoe, with its own value for collapse", ok(X.off.c[1], g * h(X.off.z[1], 1.2)) && ok(X.off.c[2], g * h(X.off.z[2], 1.2)) && ok(X.off.b[2], g * h(X.off.z[2], 1)), X.off.c.map(v => fmt(v)).join(" / ") + " psi");
      check(G, "Option off with the mud weight below TOC is the single fluid gradient; older projects open with the option on", X.same[0].every((v, i) => rel(v, X.same[1][i]) < 1e-9) && X.oldKeys[0] === true && X.oldKeys[1] === true && X.oldKeys[2] === null, X.same[1].map(v => v.toFixed(3)).join(" / ")); }
    const d0 = await E(() => DF()); check(G, "Design factors of a new project: burst 1.10, collapse 1.125, tension 1.60, triaxial 1.25", d0.burst === 1.1 && d0.collapse === 1.125 && d0.tension === 1.6 && d0.vme === 1.25, Object.values(d0).join(" / "));
    const MP = JSON.parse(fs.readFileSync(path.join(__dirname, "benchmarks", "stresscheck-mp4-12c.json"), "utf8")), depth = require("./depth-compare");
    const all = depth.compare(MP.normal, await depth.run(page, MP, MP.normal)), d = [0, 1, 2, 3].map(j => [].concat(...all.map(o => o.d[j]))), flat = [].concat(...d), w = (a, q) => a.filter(v => Math.abs(v) <= q).length;
    check(G, "MP4-12C against StressCheck, every printed depth: burst and triaxial within 2 %, collapse within 3.5 %", w(d[0], 2) === d[0].length && w(d[3], 2) === d[3].length && w(d[1], 3.5) === d[1].length, `${d[0].length + d[1].length + d[3].length} values`);
    check(G, "MP4-12C against StressCheck: at least 90 % of the values within 1 % and 98 % within 2 %", w(flat, 1) >= 0.9 * flat.length && w(flat, 2) >= 0.98 * flat.length, `${w(flat, 1)} and ${w(flat, 2)} of ${flat.length}`);
    await page.reload(); await page.waitForFunction(() => typeof well !== "undefined");
  }

  /* ================= F6. v4.3.1 green-cement slurry default, factors by section ================= */
  {
    const G = "F6. Green cement slurry default and factors by section (v4.3.1)";
    const R = await E(fm => { const k0 = JSON.stringify(well); const out = {}; well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; well.targets = []; seedDefaultStrings();
      const st = well.strings[2]; st.top = 8; st.toc = 8; st.sections = [{ to: 1250, od: "9.625", hole: 12.25, wt: 47, grade: "L-80" }, { to: 2100, od: "9.625", hole: 12.25, wt: 40, grade: "L-80" }];
      well.strings.forEach(normalizeString); syncChain(); document.getElementById("scString").value = "2"; onStringChange(); lcToggle("greenCmt", true);
      Object.assign(st.lc, { tDerate: false, greenP: 3600, cmtW: 1.85, kick: false, disp: false, test: false, lost: false }); if (st.lc._auto) delete st.lc._auto.greenP;
      const e = evaluateString(st), f = sectionFactors(e); out.lead = st.lc.greenLead;
      out.sec = f.map(x => [x.burst.min, x.burst.z]); out.rate = [47, 40].map(w => burstRating(9.625, pipeOf("9.625", w).id, 80000)); out.load = [3600, 3600 + PSI(st.mw, 1250) - PSI(st.mw, 8) - PSI(1.85, 1242)];
      out.same = ["burst", "collapse", "axial", "vme"].map(k => Math.min(...f.map(x => x[k].min)) - governing(e, k).min);
      st.lc.greenLead = 15.69; delete st.lc._auto.greenLead; evaluateString(st); out.stored = st.lc.greenLead; st.lc.greenLead = 15.8; delete st.lc._auto.greenLead; evaluateString(st); out.ppg = st.lc.greenLead;
      renderWellSummary(); out.rows = [...document.querySelectorAll("#wsArea table")][0].rows.length;
      Object.assign(well, JSON.parse(k0)); PATH = null; recalcAll(false); return out; }, BASRAH_FORMATIONS);
    check(G, "Ticking the green cement test uses the cementing slurry (was 15.69 read as sg)", R.lead === 1.85 && R.stored === 1.85 && near(R.ppg, 15.8 / 8.345, 1e-3), `${R.lead} sg; stored 15.69 → ${R.stored}; typed 15.8 → ${R.ppg}`);
    check(G, "Burst factor of each section = its own rating ÷ (test pressure + mud − slurry)", R.sec.every((v, i) => near(v[0], R.rate[i] / R.load[i], 2e-3)), R.sec.map(v => `${v[0].toFixed(3)} @ ${v[1]} m`).join(" / "));
    check(G, "The lowest section factor is the string factor in all four modes, and both sections are listed", R.same.every(v => near(v, 0, 1e-9)) && R.rows === 1 + 4 + 2, R.same.join(" / "));
  }

  /* ================= F4. a published Landmark well, not used to derive any rule ================= */
  {
    const G = "F4. Published Landmark well X-01 (IJRTE 2023)", X = JSON.parse(fs.readFileSync(path.join(__dirname, "benchmarks", "landmark-x01.json"), "utf8"));
    const got = await E(X => { const k = 3.28084, p = X.path, keep = { survey: well.survey, strings: well.strings, geo: well.geo, targets: well.targets, formations: well.formations, interp: well.interp };
      const L = p.rows[0][1] / p.buildTable * 100, sv = [[0, 0, 0]]; for (let i = 0; i <= 16; i++) sv.push([p.kopFt + L * i / 16, p.rows[0][1] * i / 16, p.rows[0][2]]);
      well.survey = [...sv, ...p.rows].map(r => [r[0] / k, r[1], r[2]]); PATH = null; well.targets = []; well.interp = "psi"; well.geo = { surfC: 26.67, gradC: 2.734 }; well.formations = X.poreFracPpg.map(r => [r[0] / k, r[1] / 8.3454, r[2] / 8.3454]);
      well.strings = X.strings.map(x => ({ name: x.name, role: x.name, od: x.od, top: x.top / k, shoe: x.shoe / k, toc: x.toc / k, mw: x.sg, nextTD: x.nextTD / k, sections: [{ to: x.shoe / k, od: x.od, wt: x.wt, grade: x.grade, hole: x.hole }] })); well.strings.forEach(normalizeString);
      const out = well.strings.map((st, i) => { const x = X.strings[i], w = X.slurrySg[i]; st.nextTD = x.nextTD / k; fillLCDefaults(st);
        Object.assign(st.lc, { kick: false, disp: false, lost: false, leak: false, svc: true, svcDT: 0, test: true, testP: x.test, testMW: x.sg, testPlug: st.shoe, evac: !!x.mudLevel, evacLevel: (x.mudLevel || 0) / k, evacMW: x.sg, cmt: true, cmtW: w, cmtDispl: x.sg, greenCmt: true, greenP: x.test, greenLead: w, greenDispl: x.sg, greenAx: true, greenAxP: x.test,
          rih: true, rihSpeed: 1, op: true, opF: 100000, postCmt: true, extProfile: "mud_mix", extMixW: 8.33 / 8.3454, collProfile: "fluid", collExtMW: x.sg, svcAx: true, caseTemp: true, floatFail: false, tDerate: false, burstWall: false, _auto: {} });
        const m = evaluateString(st).res.mins; return [m.burst, m.collapse, m.axial, m.vme]; });
      Object.assign(well, keep); PATH = null; return out; }, X);
    const K = ["burst", "collapse", "axial", "triaxial"], d = X.strings.map((x, i) => K.map((q, j) => got[i][j] / x.SF[q] - 1));
    check(G, "Conductor to 9-5/8\" string: all four factors within 1.5 % of Landmark (two slurries solved from collapse)", d.slice(0, 4).every(r => r.every(v => Math.abs(v) < 0.015)), got.slice(0, 4).map(r => r.map(v => v.toFixed(2)).join("/")).join("  "));
    check(G, "7\" liner: burst within 1 %, other factors 0–8 % on the safe side", Math.abs(d[4][0]) < 0.01 && d[4].slice(1).every(v => v < 0 && v > -0.08), got[4].map(v => v.toFixed(2)).join("/") + " against " + K.map(q => X.strings[4].SF[q].toFixed(2)).join("/"));
  }

  /* ================= F3. v4.2 load-case temperatures, running envelope, failed float ================= */
  {
    const G = "F3. Load-case temperature and running method (v4.2)", R = await E(fm => {
      const seed = survey => { well.formations = fm.map(r => r.slice()); well.survey = survey; PATH = null; well.interp = "psi"; well.geo = { surfC: 25, gradC: 3 }; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain(); };
      const at = (e, z, free) => e.zArr.reduce((b, v, i) => (free ? v < e.zArr.length && v < free - 1e-6 : true) && Math.abs(v - z) < Math.abs(e.zArr[b] - z) ? i : b, 0);
      const out = {}; seed([]);
      const st = well.strings.find(x => x.role === "Intermediate"), pr = well.strings.find(x => x.role === "Production"); Object.assign(st.lc, { evac: true, lostH2O: true, test: true, svc: true, tDerate: true });
      out.t = ["Pressure test", "Full evacuation", "Lost returns w/ water"].map(n => [0, 1000, st.shoe].map(z => caseTempC(st, n, z))); out.tp = [0, 2000].map(z => caseTempC(pr, "Full evacuation", z)); out.next = st.nextTD; out.shoe = st.shoe; out.tdp = Math.max(pr.nextTD || 0, pr.shoe); { const n0 = pr.nextTD; pr.nextTD = pr.shoe + 500; out.lin = [caseTempC(pr, "Full evacuation", 0), caseTempC(pr, "Stimulation surface leak", 0)]; out.linD = pr.nextTD; pr.nextTD = n0; }
      st.lc.circTop = 40; st.lc.circBot = 70; out.own = [0, st.nextTD].map(z => caseTempC(st, "Full evacuation", z)); st.lc.circTop = st.lc.circBot = null;
      const e = evaluateString(st), c = e.res.collapse.find(x => x.name === "Full evacuation"), n = e.zArr.length - 1, pz = e.pipes[n]; out.toc = st.toc;
      const one = on => { st.lc.caseTemp = on; const q = evaluateString(st).res.collapse.find(x => x.name === "Full evacuation").c.ax; return [q[0], q[n]]; };
      out.dF = (([a, b]) => { const [c0, c1] = one(false); return [a - c0, b - c1]; })(one(true)); st.lc.caseTemp = true; out.pipe = [pz.od, pz.id, e.pipes.every(p => p.od === pz.od && p.id === pz.id)];
      out.k = [c.c.k[n], yieldFactor(st, st.shoe)];
      // failed float
      const pc = f => { st.lc.floatFail = f; const q = evaluateString(st).res.axial.find(x => x.name === "Post-cement static").c; return [q.f(st.shoe), q.pi(st.shoe), q.pe(st.shoe)]; }; st.lc.postCmt = true; out.ff = [pc(false), pc(true)]; st.lc.floatFail = false;
      // shoe depth converted from feet: the test pressure must reach the last node
      const old = st.shoe; out.pt = [7820, 15651.8 / 3, 5180, 6001.3].map(ft => { st.shoe = ft / 3.28084; st.lc.testPlug = null; if (st.lc._auto) st.lc._auto.testPlug = true; fillLCDefaults(st); const q = evaluateString(st).res.burst.find(x => x.name === "Pressure test").c; return q.pi(st.shoe) - PSI(st.lc.testMW, st.shoe) - st.lc.testP; }); st.shoe = old;
      well.geo = { surfC: 27, gradC: 3, mudZ: 100, mudC: 5 }; out.sea = [0, 50, 100, 1100].map(tempCAt);
      // running envelope: vertical to 1,000 m, build 3°/30 m to 60°, hold
      const sv = [[0, 0, 0], [1000, 0, 0]]; for (let a = 3; a <= 60; a += 3) sv.push([1000 + a * 10, a, 45]); sv.push([4000, 60, 45]); seed(sv);
      const s9 = well.strings.find(x => x.role === "Intermediate"); s9.shoe = 3000; s9.top = 0; s9.sections.forEach((q, i) => q.to = 3000); s9.sections.length = 1; Object.assign(s9.lc, { rih: true, op: true, opF: 50000, rihSpeed: 0.5 }); const ev = evaluateString(s9), P = ev.pipes[0];
      out.run = { od: P.od, id: P.id, wt: P.wt, mw: s9.mw, v: [0, 1500, 2990].map(z => { const i = ev.zArr.reduce((b, v, j) => Math.abs(v - z) < Math.abs(ev.zArr[b] - z) ? j : b, 0); return [ev.zArr[i], ev.res.axial.find(a => a.name === "Overpull").load[i]]; }) };
      return out; }, BASRAH_FORMATIONS);
    const geo = z => 25 + 0.03 * z, D = R.next, circ = z => geo(D / 2) + 0.25 * 0.03 * (z - D / 2), S = R.shoe;
    check(G, "Pressure test keeps formation temperature; drilling loads a quarter gradient crossing it at half next TD; lost returns surface temperature",
      [0, 1000, S].every((z, i) => near(R.t[0][i], geo(z), 1e-9) && near(R.t[1][i], circ(z), 1e-9) && near(R.t[2][i], 25, 1e-9)), `next TD ${fmt(D)} m: circulating ${circ(0).toFixed(1)}–${circ(S).toFixed(1)} °C`);
    check(G, "Production evacuation at bottom-hole temperature; typed circulating temperatures are used", R.tp.every(t => near(t, geo(R.tdp), 1e-9)) && near(R.own[0], 40, 1e-9) && near(R.own[1], 70, 1e-9), `${R.tp[0].toFixed(1)} °C; ${R.own.join(" → ")} °C`);
    check(G, "Production string with a liner below: evacuation is a drilling load, stimulation leak stays at bottom-hole temperature (Marathon plot)", near(R.lin[0], geo(R.linD / 2) - 0.25 * 0.03 * R.linD / 2, 1e-9) && near(R.lin[1], geo(R.linD), 1e-9), `${R.lin.map(v => v.toFixed(1)).join(" / ")} °C at surface`);
    const As = Math.PI / 4 * (R.pipe[0] ** 2 - R.pipe[1] ** 2), aEA = 6.9e-6 * 30e6 * As * 1.8, dFree = (circ(R.toc / 2) - geo(R.toc / 2)), dShoe = circ(S) - geo(S);
    check(G, "Evacuation force changes by −αEA·ΔT: average over free pipe, local at the shoe", R.pipe[2] && rel(R.dF[0], -aEA * dFree) < 2e-3 && rel(R.dF[1], -aEA * dShoe) < 2e-3, `free ${fmt(R.dF[0])} / ${fmt(-aEA * dFree)} lbf, shoe ${fmt(R.dF[1])} / ${fmt(-aEA * dShoe)} lbf`);
    const yk = c => 1 - 0.0003 * Math.max(0, c * 1.8 + 32 - 70);
    check(G, "Yield is de-rated at the temperature of the load case", near(R.k[0], yk(circ(S)) / yk(geo(S)), 1e-9) && near(R.k[1], yk(geo(S)), 1e-9), `${(100 * yk(circ(S))).toFixed(2)} % in evacuation, ${(100 * yk(geo(S))).toFixed(2)} % at formation temperature`);
    const [f0, f1] = R.ff, hold = f0[2] - f0[1];
    check(G, "Float failed: inside pressure balances the slurry at the shoe, post-cement force + Δp·Ai", hold > 0 && near(f1[1], f1[2], 0.01) && rel(f1[0] - f0[0], hold * 0.7854 * R.pipe[1] ** 2) < 1e-4, `Δp ${hold.toFixed(0)} psi, +${fmt(f1[0] - f0[0])} lbf`);
    check(G, "Pressure test holds down to the shoe when the depth was converted from feet", R.pt.every(v => near(v, 0, 0.01)), "4 depths");
    check(G, "Offshore: water column, then gradient below mudline", [27, 16, 5, 35].every((v, i) => near(R.sea[i], v, 1e-9)), R.sea.join(" / ") + " °C");
    // brute force: every joint pulled through the hole, own well path, 1 m steps
    const r = R.run, Rb = 30 / 3 / DEG, tv = m => m <= 1000 ? m : m <= 1600 ? 1000 + Rb * Math.sin((m - 1000) / Rb) : 1000 + Rb * Math.sin(60 * DEG) + (m - 1600) * 0.5, aS = 0.7854 * (r.od ** 2 - r.id ** 2);
    const sbF = m => m > 1000 && m <= 1600 ? 30e6 * r.od / 2 * (3 * 30.48 / 30) * DEG / 1200 * aS : 0, BF = 1 - r.mw / 7.84;
    const brute = z => { let w = -1e9; for (let y = 0; y <= z + 1e-6; y += 1) { const q = Math.min(y, z); w = Math.max(w, r.wt * (tv(3000 - z + q) - tv(q)) * FT * BF + 5e4 - G_REF * r.mw * tv(q) * FT * aS + sbF(q)); } return w; };
    const bf = r.v.map(([z, F]) => [F, brute(z)]);
    check(G, "Overpull = worst position of the joint on its way in (brute force over the well path)", bf.every(([a, b]) => rel(a, b) < 0.01), bf.map(([a, b]) => `${fmt(a / 1000, 1)}/${fmt(b / 1000, 1)}`).join(", ") + " klbf");
    // a project saved by v4.1
    const f41 = await E(fm => { well.formations = fm.map(r => r.slice()); well.survey = [[0, 0, 0], [1000, 0, 0], [1600, 30, 45], [4100, 30, 45]]; PATH = null; well.interp = "psi"; delete well.geo; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain();
      well.strings.forEach(s => { for (const k of ["caseTemp", "floatFail", "circTop", "circBot"]) delete s.lc[k]; }); const o = JSON.stringify({ ...well, appVersion: "4.1" }); well.strings = []; seedDefaultStrings(); return o; }, BASRAH_FORMATIONS);
    await page.setInputFiles("input[type=file]", { name: "v41.json", mimeType: "application/json", buffer: Buffer.from(f41) });
    await page.waitForFunction(() => well.strings.length === 4 && well.strings.every(s => s.lc && s.lc.caseTemp === false), null, { timeout: 5000 });
    const o41 = await E(() => evaluateWell().map(e => ["burst", "collapse", "axial", "vme"].map(k => governing(e.sc, k).min)));
    // values given by BASIRA v4.1 (commit b533328) for the same deviated well
    const V41 = [[4.14451, 2.94522, 8.46545, 5.16025], [2.48681, 1.58297, 5.75529, 3.02363], [1.27416, 1.22458, 2.80164, 1.56154], [1.70756, 1.30369, 2.67252, 1.80451]];
    check(G, "A v4.1 project keeps the v4.1 safety factors", o41.every((q, i) => q.every((v, j) => near(v, V41[i][j], 2e-5))), o41.map(q => q.map(v => v.toFixed(3)).join("/")).join("  "));
    await E(() => { well.survey = []; PATH = null; delete well.geo; seedDefaultStrings(); well.strings.forEach(normalizeString); syncChain(); });
  }

  /* ================= G. Real-data workflow: Basrah well, deviated, end to end ================= */
  const wf = await E(fm => {
    well.formations = fm.map(r => r.slice()); well.survey = []; PATH = null; well.manualShoes = null; well.targets = [];
    document.getElementById("csTD").value = 3800; document.getElementById("csKickBasis").value = "emw";
    document.getElementById("csEnforceDS").checked = true; document.getElementById("csDiffLimit").value = 2200;
    runCasingSeat(); applySeatsToDesign(true);
    // auto-select the lightest passing pipe for every string
    const picks = [];
    well.strings.forEach((st, i) => { document.getElementById("scString").value = i; onStringChange(); autoSelectPipe();
      picks.push({ role: roleLabel(st), tag: stringTag(st), shoe: st.shoe }); });
    const ev = evaluateWell(), df = DF();
    const sum = ev.map(e => ({ role: roleLabel(e.st), tag: stringTag(e.st), shoe: e.st.shoe, mw: e.st.mw,
      B: e.sc.res.mins.burst / df.burst, C: e.sc.res.mins.collapse / df.collapse, A: e.sc.res.mins.axial / df.tension, T: e.sc.res.mins.vme / df.vme,
      buck: e.sc.buck.status }));
    const checks = designChecks(ev).map(c => c.level + ": " + c.msg);
    // now make it deviated: plan to a target 700 m north-east of the rig at 3,000 m TVD
    well.targets = [{ name: "Reservoir", tvd: 3000, n: 500, e: 500, radius: 30 }];
    document.getElementById("ptKOP").value = 700; document.getElementById("ptBUR").value = 2; document.getElementById("ptTD").value = "";
    renderTargets(); planToTargetUI();
    const last = getPath().st[getPath().st.length - 1];
    document.getElementById("ptTD").value = Math.round(mdAt(3800)) + 1;
    planToTargetUI();
    runCasingSeat(); syncStringsFromSeats();
    const ev2 = evaluateWell();
    const sum2 = ev2.map(e => ({ role: roleLabel(e.st), shoeMD: e.st.shoe, shoeTVD: tvdAt(e.st.shoe),
      B: e.sc.res.mins.burst / df.burst, C: e.sc.res.mins.collapse / df.collapse, A: e.sc.res.mins.axial / df.tension, T: e.sc.res.mins.vme / df.vme,
      maxSb: Math.max(...e.sc.Fb.map((f, i) => f / e.sc.As[i])) }));
    const miss = targetMiss(well.targets[0]).miss, inc = getPath().st[getPath().st.length - 1].inc;
    return { picks, sum, checks, sum2, miss, inc, checks2: designChecks(ev2).map(c => c.level + ": " + c.msg), seats: well.seats.list.map(s => s.shoe) };
  }, BASRAH_FORMATIONS);
  {
    const G = "G. Basrah well — full workflow (vertical, then deviated)";
    check(G, "Vertical: CasingSeat → apply → auto-select pipe → every string meets every DF", wf.sum.every(s => s.B >= 1 && s.C >= 1 && s.A >= 1 && s.T >= 1),
          wf.sum.map(s => `${s.role} ${s.tag} @ ${fmt(s.shoe)} m`).join(" · "));
    check(G, "Vertical: no blocking design-check errors", !wf.checks.some(c => c.startsWith("bad")), wf.checks.join(" | ") || "none");
    check(G, "Deviated: planned well hits the reservoir target", wf.miss < 0.05, `miss ${wf.miss.toFixed(3)} m, hold ${wf.inc.toFixed(2)}°`);
    check(G, "Deviated: shoes keep their TVD after the survey is added", wf.sum2.every((s, i) => Math.abs(s.shoeTVD - wf.seats[i]) < 1.5),
          wf.sum2.map(s => `${fmt(s.shoeMD)} MD / ${fmt(s.shoeTVD)} TVD`).join(" · "));
    rows = ["| String | Pipe | Shoe m | MW sg | Burst | Collapse | Tension | Triaxial | Buckling |", "|---|---|---|---|---|---|---|---|---|"];
    wf.sum.forEach(s => rows.push(`| ${s.role} | ${s.tag} | ${fmt(s.shoe)} | ${s.mw} | ${s.B.toFixed(2)} | ${s.C.toFixed(2)} | ${s.A.toFixed(2)} | ${s.T.toFixed(2)} | ${s.buck} |`));
    tables.workflow = rows.join("\n");
    rows = ["| String | Shoe m MD | Shoe m TVD | Burst | Collapse | Tension | Triaxial | Max dogleg bending psi |", "|---|---|---|---|---|---|---|---|"];
    wf.sum2.forEach(s => rows.push(`| ${s.role} | ${fmt(s.shoeMD)} | ${fmt(s.shoeTVD)} | ${s.B.toFixed(2)} | ${s.C.toFixed(2)} | ${s.A.toFixed(2)} | ${s.T.toFixed(2)} | ${fmt(s.maxSb)} |`));
    tables.deviated = rows.join("\n");
    tables.devChecks = wf.checks2;
  }

  /* ================= H. Application integrity ================= */
  const integ = await E(async () => {
    const tabs = ["casingseat", "stresscheck", "schematic", "formation", "path", "summary", "report"];
    for (const t of tabs) { switchTab(t); await new Promise(r => requestAnimationFrame(() => setTimeout(r, 30))); }
    const before = evaluateWell().map(e => e.sc.res.mins);
    const json = JSON.stringify({ ...well, df: { ...DF(), normalized: sfIsNorm(), collapseMethod: collapseMethod(), collapseBasis: collapseBasis() }, seatParams: seatParamsForSave() });
    const w = JSON.parse(json); w.seats = null; w.strings.forEach(normalizeString); well = w; PATH = null; initAll();
    const after = evaluateWell().map(e => e.sc.res.mins);
    switchTab("report"); buildReport();
    // the Print path: render every hidden tab off-screen, then snapshot the plots into the report
    await new Promise(res => withAllViewsRendered(() => { renderReportFigures(); res(); }));
    const report = document.getElementById("reportArea").innerText.length;
    const figs = [...document.querySelectorAll("#rpFigs figure")];
    return { same: JSON.stringify(before) === JSON.stringify(after), report, figs: figs.filter(f => f.querySelector("img")).length, total: figs.length };
  });
  check("H. Application integrity", "All seven tabs render with no JavaScript errors", errors.length === 0, errors.join(" | ") || "no errors");
  check("H. Application integrity", "Project save → load round-trip reproduces every safety factor", integ.same, "");
  check("H. Application integrity", "Design report builds and every plot is captured for printing", integ.report > 2000 && integ.figs >= 7 && integ.figs === integ.total,
        `${fmt(integ.report)} chars, ${integ.figs}/${integ.total} figures captured`);

  await browser.close();

  /* ---------- report ---------- */
  const groups = [...new Set(results.map(r => r.group))];
  const nFail = results.filter(r => !r.pass).length;
  let md = `# BASIRA EDM v4.0 — verification report\n\nGenerated by \`node test/run-tests.js\` on ${new Date().toISOString().slice(0, 10)}. ` +
           `**${results.length - nFail} / ${results.length} checks pass.**\n\n` +
           `Engine values are read from the running app (headless Chromium). Every reference value is either published data ` +
           `(API casing tables, API 5C3 Table 1) or computed independently in \`test/run-tests.js\` from the textbook formula — ` +
           `never by calling the engine function under test.\n\n`;
  for (const g of groups) {
    md += `## ${g}\n\n| | Check | Detail |\n|---|---|---|\n`;
    results.filter(r => r.group === g).forEach(r => { md += `| ${r.pass ? "✅" : "❌"} | ${r.name} | ${String(r.detail).replace(/\|/g, "/")} |\n`; });
    md += "\n";
    if (g.startsWith("A.")) md += `### Published vs computed ratings\n\n${tables.api}\n\n`;
    if (g.startsWith("B.")) md += `### API 5C3 Table 1 (computed, published in brackets)\n\n${tables.factors}\n\n`;
    if (g.startsWith("E.")) md += `### Basrah well — automatic seats (bottom-up, KI 0.06 sg, KM 0.06 sg, trip 0.04 sg)\n\n${tables.seats}\n\n`;
    if (g.startsWith("G.")) md += `### Vertical well after auto-selection (normalized SF, pass ≥ 1.00)\n\n${tables.workflow}\n\n` +
      `### Same well deviated (KOP 700 m, 2°/30 m to a target 707 m away at 3,000 m TVD)\n\n${tables.deviated}\n\n` +
      `Design checks on the deviated well: ${tables.devChecks.length ? "\n\n" + tables.devChecks.map(c => "- " + c).join("\n") : "none"}\n\n`;
  }
  fs.writeFileSync(path.join(__dirname, "TEST-REPORT.md"), md);
  for (const g of groups) {
    const rs = results.filter(r => r.group === g);
    console.log(`\n${g}  (${rs.filter(r => r.pass).length}/${rs.length})`);
    rs.forEach(r => console.log(`  ${r.pass ? "PASS" : "FAIL"}  ${r.name}${r.pass ? "" : "  — " + r.detail}`));
  }
  console.log(`\n${results.length - nFail}/${results.length} checks pass. Report: test/TEST-REPORT.md`);
  process.exit(nFail ? 1 : 0);
})().catch(e => { console.error(e); process.exit(2); });
