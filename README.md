# Auto-Casing — BASIRA well-engineering tools

Single-file HTML applications; open them in a browser, no install needed.

| File | What it is |
|---|---|
| `BASIRA-EDM.html` | **BASIRA EDM v4.4** — well path (COMPASS-style), casing seat selection (CasingSeat-style) and casing stress design (StressCheck-style), metric, API TR 5C3 / 5CT / ISO 10400 / NACE MR0175 |
| `basira.html` | BASIRA autonomous casing architecture generator |
| `CBL_VDL_Tool_v2_with_Fracture_Pressure.html` | CBL/VDL cement-bond analysis with fracture-pressure module |

## BASIRA EDM v4.4 — initial conditions, temperature table, a published well checked depth by depth

Well MP4-12C (Universiti Teknologi PETRONAS, 2013) is published with its pore and fracture profile and the StressCheck safety
factors of every string depth by depth. Entered in BASIRA, 365 of 398 factors are within 1 % and 393 within 2 %. Several inputs
were read from its plots or worked out from its results, and the rules below were learned from it, so this is a reproduction,
not an independent test. Open `examples/MP4-12C-published-example.json` in the app to see it. Details and the remaining differences are in `test/BENCHMARK-REPORT.md`, section 8.

- **Test pressure held while the cement sets** (StressCheck "applied surface pressure"): off by default. Turn it on only when the procedure holds it.
- **Pick-up / slack-off** after the cement sets, on the free pipe.
- **Temperature table** (TVD, °C) instead of one gradient, and a temperature profile for each load case.
- **Gas kick** expands as a real gas; the limit to fracture at the shoe can be switched off.
- **Running and overpull** are checked triaxially with the mud pressure of the setting depth, which lowers that factor a little.
- **Connection compression rating** can be typed per section. Leave it blank only if the connection equals the pipe body.
- **Tubing leak**: packer depth; the casing sees pore pressure below it.
- **Design factors** (v4.4.1): new projects start with burst 1.10, collapse 1.125, tension 1.60 and triaxial 1.25. Saved projects keep theirs.
- **Fluid gradients w/ pore pressure** (v4.4.3): "Pore pressure in open hole" can be switched off for burst and for collapse, as in StressCheck, and collapse has its own gradient below TOC. The collapse basis note on Well Summary now covers every external profile.
- **Well path table** (v4.4.2): the turn rate of a section that starts or ends vertical is 0.00, as COMPASS prints it, and a straight section shows no toolface. Positions and safety factors are unchanged.
- 7" 41# is added to the catalogue. A project whose pipe weight is not in the catalogue now gets the nearest weight and a message (before, the lightest one without a message).

Projects saved by v4.3.2 or earlier keep their safety factors.

## BASIRA EDM v4.3.2 — pore and fracture table in psi

- Paste the table as sg, ppg or **pressure in psi** (depth in metres): the unit is recognised and converted. Values that
  would give impossible gradients, such as a table in bar, are refused.
- **Fix**: charts took their axis range from the first and last point of a curve, so a curve that peaks at mid-depth
  could be cut off. The calculations were not affected.

## BASIRA EDM v4.3.1 — green cement test fix, factors by section

- **Fix**: the default slurry of the green cement pressure test was 15.69, a ppg figure read as sg (8 times too heavy),
  in every version since v3.26. It gave false triaxial failures and hid the burst load below the top of cement. It now
  follows the slurry of the cementing case. A saved project that used the old default changes and says so when opened;
  a value you typed is kept.
- **Well Summary** lists each section of a tapered string, as the StressCheck well summary does.

## BASIRA EDM v4.3 — connections, wear, drag and design readiness

- **Connections**: choose STC, LTC or BTC per section and the joint strength, coupling yield and leak resistance are
  calculated (API 5C3) and limit the tension and burst factors. A typed rating always wins. A blank connection is no
  longer silent: it is listed as an open item, because the pipe body strength is then assumed.
- **Casing wear** allowance (% of wall) in burst, collapse and triaxial, and the wear each string can take.
- **Helical-buckling bending stress** is added to the triaxial check of its load case (option, on for new projects).
- **Drag** (soft-string model) for deviated wells: hook load pulling and running, tension factor while pulling.
- **Design readiness** on the Well Summary tab and in the report: open items (connections, missing load cases, collapse
  that passes only with one assumption about the fluid behind the pipe), inputs the engineer has to confirm, and a
  record of the independent check. Confirmations lapse when the data they cover changes.

The StressCheck comparisons below are unchanged by v4.3, and projects saved by v4.2 or earlier keep their safety factors
(except for the green cement test fix above).
The program is not certified software: the final design of a well still needs an independent check and the approval of
the responsible engineer.

## BASIRA EDM v4.2 — load-case temperatures

Worked out from the load plots StressCheck printed for one published well (four strings), then tried on the plot of a
Marathon Oil string: with one temperature fitted, the force at surface is within 3,000 lbf of StressCheck in pressure
test, injection and displacement to gas:

- **Temperature per load case**, used for the axial force and for the yield: circulating mud for drilling loads (or
  your own surface and next-TD temperatures), surface temperature for lost returns with water and injection,
  bottom-hole temperature for production loads, undisturbed for pressure tests and cementing.
- **Running and overpull** are taken at the worst position of each joint on its way in, not only at final depth.
- **Float failed** initial condition, and an offshore mudline depth and temperature on the Formation Data tab.
- **Pore pressure, full length** external profile for burst and collapse.
- Fixes: a pressure test now reaches the shoe when its depth was converted from feet; *fluid gradients with pore
  pressure* finds the open hole of a liner that ends above 90° inclination.

On that well burst, collapse and triaxial factors are within 0 to +1 % of StressCheck and axial within −3 to +1 %
(v4.1: triaxial up to +9 %). Projects saved by v4.1 or earlier keep the method and safety factors they were saved with.

## BASIRA EDM v4.1 — Landmark calculation methods

Worked out from published COMPASS, CasingSeat and StressCheck output (not from Landmark documentation):

- **Axial force per load case**: ballooning and temperature change added to the post-cement force, used in the
  triaxial, axial and collapse checks. Axial cases now enter the triaxial check.
- **Triaxial** at the inner and outer wall, with StressCheck's *Use Burst Wall Thickness in Triaxial* option.
- **Temperature deration** of yield, with surface temperature and gradient on the Formation Data tab.
- **External pressure profiles**: mud and cement slurry, and fluid gradients with pore pressure, for burst and
  collapse. The collapse default is still a single fluid gradient; pick the slurry profile to match StressCheck
  runs made with it (the single gradient gave collapse factors 13–29 % higher for Eshqurbon-2, but is what matches
  the X-01 well: use whichever the StressCheck run used).
- **CasingSeat**: kick intensity is added to pore pressure (option: mud weight, as in v4.0), pore and fracture are
  interpolated in pressure, and the kick-volume check is on by default. New automatic seats differ from v4.0.
- **Targets**: miss is the distance to the closest point of the path. v4.0 was wrong for horizontal wells.

Projects saved before v4.1 open with the v4.0 load and seat methods, so their safety factors and automatic seats
do not change.

## BASIRA EDM v4.0 — changes from v3.26

**Calculation fixes**
- Hydrostatic gradient is now the exact 0.4335275 psi/ft per sg (was 0.433, −0.12 % on every pressure).
- Seat selection uses the pore pressure of the open hole only and also requires the next-hole mud to stay
  below frac − kick margin over the whole open hole, not just at the shoe.
- Shoes are rounded to whole metres on the safe side (a rounded shoe could fall just outside its criterion).
- Triaxial plot: collapse load points now use the same installed axial force as the triaxial check.
- Conductor and surface strings created from the seats are cemented to surface.

**New — well path (COMPASS-style)**: targets with hit/miss, build-and-hold plan to target, vertical
section azimuth, closure, build / turn rates, toolface, interpolation at any MD or TVD, plan view.

**New — CasingSeat-style**: differential-sticking limit enforced in seat selection, *Governed by* column,
volumetric kick tolerance (bbl) per hole section, optional kick-volume criterion.

**New — StressCheck-style**: API TR 5C3 / ISO 10400 collapse with internal pressure (option), buckling of the
free pipe above TOC (Lubinski / Paslay–Dawson), API coupling-OD clearance checks.

## Verification

`npm test` (or `node test/run-tests.js`) runs 176 checks against published API casing ratings, API 5C3
Table 1, exact directional geometry and independent hand calculations. Latest results:
[`test/TEST-REPORT.md`](test/TEST-REPORT.md).

`npm run benchmark` compares BASIRA with published results of Landmark COMPASS, CasingSeat and StressCheck
and of Maurer Casing2. Results, sources and the known differences:
[`test/BENCHMARK-REPORT.md`](test/BENCHMARK-REPORT.md). The strongest check is well X-01, a published Landmark design that
no BASIRA rule was fitted to: once its unprinted inputs were settled (deration off, plain mud outside in collapse, two
slurry densities), 15 of the 18 remaining safety factors agree within 1.5 %; the 7" liner reads 3–7 % low.
