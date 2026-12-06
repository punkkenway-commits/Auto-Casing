# Validation against published results

This report compares `CBL_VDL_Tool_v2_with_Fracture_Pressure.html` with real,
published well data. The scripts and their raw output are in `tests/validation/`.

## Summary

| Module | Reference | Result |
|---|---|---|
| CBL, file carries the logging parameters or a BI curve | Schlumberger Bond Index, Utah FORGE 78B-32 | mean \|ΔBI\| 0.002–0.003. Bond classes agree at 99.1–99.5% of levels. Bond top and isolation top are identical. |
| CBL, amplitude only (tool calibrates by itself) | same well, BI curve removed | mean \|ΔBI\| 0.033. Classes agree at 94.2% of levels. Bond top is 43 ft deeper; isolation top is identical. |
| CBL, lightweight cement, no parameters in the file | Schlumberger, FORGE 16A(78)-32 | mean \|ΔBI\| 0.10. Classes agree at 85.7% of levels. Bond top 959 ft vs 609 ft. **Identical** once SLB's GOBO is entered. |
| VDL | SLB BI on 16,801 levels | Free pipe (BI < 0.1): 99.3% classed free pipe. Isolation bond (BI ≥ 0.8): 92.1% classed good. |
| Fracture gradient, uncalibrated (default Eaton, ν = 0.25) | 117 LOT/FIT tests, 57 North Sea wells | bias −1.86 ppg, MAE 2.31 ppg |
| Fracture gradient, calibrated to the shallower LOTs | the next deeper LOT, 64 tests | bias +0.35 ppg, MAE 1.41 ppg; the uncalibrated default on the same tests is 2.40 |

## 1. Cement bond log and VDL

### Data

- **Utah FORGE 78B-32**: Schlumberger CBL-VDL in 7 in. casing, logged on 6 Oct 2021.
  - Files: DLIS main and repeat passes, plus LAS.
  - Includes SLB's BI curve and the logging parameters (CBRA, FCF, GOBO, CSIZ).
  - Source: [GDR submission 1330](https://gdr.openei.org/submissions/1330), file `78B-32_CBL_LOG.zip`.
  - Daily drilling reports are in the same submission.
- **Utah FORGE 16A(78)-32**: Schlumberger CBL-VDL in 7 in. casing, logged on 16 Aug 2021.
  - Files: LAS with no BI curve and no casing size, and a PDF print with the parameter listing (CBRA 64 mV, FCF 1.01, GOBO 9.2 mV).
  - Source: [GDR submission 1292](https://gdr.openei.org/submissions/1292).
  - Drilling summary: [GDR submission 1296](https://gdr.openei.org/submissions/1296).

### Method

1. `validation/cbl_dump_ref.js` loads each file into the tool in headless Chromium and dumps every level.
2. `validation/compare_bi.py` compares the tool's BI with SLB's BI curve. Where the file has no BI curve, it uses SLB's formula with SLB's own parameters.
3. The comparison covers:
   - four bond classes;
   - the isolation flag (BI ≥ 0.8);
   - the bond top: the tool's TOC algorithm, run on both BI curves;
   - the top of isolation-quality bond: BI ≥ 0.8 over at least 10 ft.

### Results

Full output: `validation/results/cbl_forge.txt`.

| Case | Calibration used by the tool | mean \|ΔBI\| | 4 classes | isolation | bond top tool / SLB | isolation top tool / SLB |
|---|---|---|---|---|---|---|
| 78B-32 DLIS main | read from the file, 108.33 / 10.84 mV | 0.003 | 99.1% | 99.9% | 3,252 / 3,252 ft | 3,318 / 3,318 ft |
| 78B-32 DLIS repeat (442 levels) | read from the file | 0.000 | 100% | 100% | none / none | 8,252 / 8,252 ft |
| 78B-32 LAS with SLB BI | inferred from the BI curve, 108.96 / 11.37 mV (R² 0.9985) | 0.002 | 99.5% | 99.9% | 3,252 / 3,252 ft | 3,318 / 3,318 ft |
| 78B-32 LAS, BI removed | from the data alone, 112.65 / 2.82 mV | 0.033 | 94.2% | 95.6% | 3,295 / 3,252 ft | 3,318 / 3,318 ft |
| 16A LAS | default, 80 / 2 mV | 0.104 | 85.7% | 79.0% | 959 / 609 ft | 1,505 / 1,120 ft |
| 16A LAS, SLB parameters entered | 63.37 / 9.2 mV | 0.000 | 100% | 100% | 609 / 609 ft | 1,120 / 1,120 ft |

Problems found and fixed during this test:

- **The SLB DLIS file did not load properly.** It came in as vendor "Unknown", with the cable-tension curve (TENS) used as the CBL amplitude, and with no VDL and no TOC. The DLIS reader now merges all frames and reads the logging parameters.
- **The old VDL classifier called free pipe good bond.** On real free pipe it gave 0% free pipe and 56% "good bond". It now gives 99.3% free pipe.
- **Calibrating from amplitude alone was less accurate.** Class agreement without a BI curve rose from 85.8% to 94.2%.

VDL compared with SLB's BI, 78B-32 (`validation/vdl_vs_bi.py`):

| SLB BI zone | levels | VDL class | final interpretation |
|---|---|---|---|
| < 0.1 (free pipe) | 3,574 | free pipe 99.3% | Free Pipe 99.5% |
| 0.1–0.8 (partial) | 2,864 | mixed | Poor Bond 71.5% |
| ≥ 0.8 (isolation) | 10,363 | good 92.1% | Excellent/Good 98.5%, Possible Microannulus 1.5% |

### Limitations

- **A CBL measures bond, not cement.**
  - 78B-32: the drilling report records "126 bbl's of good cement to surface" on the 7 in. casing.
  - 16A: the drilling summary says the 7 in. was "cemented from 10,787' back to surface" (15 bbl returned).
  - Yet SLB's own log shows bonded cement only below about 3,250 ft and 609 ft. The tool reproduces the log, not the drilling report.
- **The good-bond amplitude depends on the cement.**
  - The default of 2 mV assumes neat cement.
  - 16A used lightweight ThermaLite (12.97 ppg) with GOBO 9.2 mV.
  - Enter GOBO when it is known.
- **The VDL check has no independent ground truth.** It only checks consistency with SLB's BI. The 1.5% "possible microannulus" is unconfirmed and sits mostly in fast formations.
- **Only one vendor was tested on real data.** These are two wells and one vendor. Baker Hughes and Weatherford formats are checked only on synthetic data (see `README.md`).

## 2. Pore pressure and fracture gradient

### Data

- **Logs:** the FORCE 2020 well logs (LAS: DTC, RHOB, GR, CALI) from [github.com/bolgebrygg/Force-2020-Machine-Learning-competition](https://github.com/bolgebrygg/Force-2020-Machine-Learning-competition).
- **Tests and well data:** the [Sodir FactPages](https://factpages.sodir.no) tables:
  - `wellbore_casing_and_lot`: LOT/FIT EMW;
  - `wellbore_mud`;
  - `wellbore_exploration_all`: water depth, KB elevation, maximum inclination.
- **Well selection:** `validation/make_force_inputs.py` picks every well with at least one LOT/FIT and a maximum inclination of 6° or less, so measured depth ≈ TVD. That gives 62 wells.
- **Tests used:**
  - 117 tests in 57 wells fall inside the logged interval.
  - 35/8-4 could not be run: its caliper curve is empty, and the PPFG module requires a caliper.

### Method

- The tool runs with default settings, plus water depth and air gap from Sodir.
- The model value at a test is the median over 1 m above to 15 m below the shoe.
- `validation/fp_lot_seq.js` also predicts each test from the shallower tests only, using the new method "Calibrated to LOT/FIT tests".

Full output: `validation/results/ppfg_*.txt`. Per-test values: `validation/results/ppfg_lot_tests_north_sea.csv`.

### Results

| K method (uncalibrated) | bias | MAE | within 1 ppg | within 2 ppg |
|---|---|---|---|---|
| Eaton ν = 0.25 (default) | −1.86 | 2.31 | 26% | 44% |
| Eaton, Gulf Coast | −0.96 | 1.66 | 37% | 63% |
| Eaton, deepwater GoM | +0.42 | 1.34 | 47% | 78% |
| Constant K = 0.45 | −1.30 | 1.90 | 27% | 56% |
| Matthews & Kelly | −1.23 | 1.78 | 31% | 63% |
| Zamora (placeholder coefficients) | +0.54 | 1.43 | 42% | 75% |

- **K back-calculated from the tests:** median 0.75 (IQR 0.49–0.92). Eaton ν = 0.25 gives 0.33.
- **Calibrated to the shallower tests**, 64 tests: bias +0.35, MAE 1.41, 72% within 2 ppg. The default on the same tests has MAE 2.40.
- **One regional K from the other wells** (leave-one-well-out): MAE 1.22, 81% within 2 ppg.
- **Pore pressure vs mud weight** (918 levels, 60 wells): the predicted Pp exceeds the mud weight used at 44% of levels.
  - The excess is largest at 800–1,500 m.
  - This happens because the NCT is anchored to the median shale, and young smectite-rich shales are under-compacted. Calibrate Pp with measured points or mud weights.

### Limitations

- **The default stays Eaton ν = 0.25.** These are North Sea clastics, and the bias does not transfer to carbonate fields. Always calibrate with LOT/FIT tests.
- **A FIT is only a lower bound** (2 of the 117 tests are FITs).
- **The PPFG module needs a caliper curve.**

## Reproducing

```bash
# CBL
node tests/validation/cbl_dump_ref.js $PWD/CBL_VDL_Tool_v2_with_Fracture_Pressure.html <cbl.dlis|las> out.json [Afree A100]
python3 tests/validation/compare_bi.py out.json --ref=vendor          # or --ref=formula:<Afree>:<A100>
python3 tests/validation/vdl_vs_bi.py out.json
# PPFG
python3 -I tests/validation/make_force_inputs.py <sodir_csv_dir> <force_las_dir> work/
tests/validation/run_force.sh CBL_VDL_Tool_v2_with_Fracture_Pressure.html <force_las_dir> work/
python3 tests/validation/lot_seq_compare.py work/
python3 tests/validation/ppfg_vs_sodir.py work/ <sodir_csv_dir>
```

Set `PLAYWRIGHT_MODULE` and `CHROME_PATH` as described in `README.md`.
