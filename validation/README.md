# Validation of the CBL × ultrasonic cross-check

This folder checks the workstation's answers against two kinds of reference:

1. **A real well, processed by the service company.** Utah FORGE 16B(78)-32 was logged by Schlumberger on 8 May 2023 with the Isolation Scanner (IBC/USIT-E) and the ASLT CBL/VDL. The answers here are compared with Schlumberger's own answer curves from the same DLIS file.
2. **A synthetic well where every answer is known** (the *Demo* button). Every cause is planted at a known depth, and the amplitudes are built from known references (A_fp 52 mV, A_gb 3.4 mV).

No result here is a claim of 100 %. Each number is the measured agreement with a named reference, and the limits are listed at the end.

## Data

| Item | Value |
|---|---|
| Well | Utah FORGE 16B(78)-32, Beaver County, Utah |
| Source | US DOE Geothermal Data Repository, submission 1531 ("Wireline data"): <https://gdr.openei.org/submissions/1531> |
| File | `1044903_UnivUtah_Forge_16B78-32_IBC-CBL_MainPass_rev1-Customer.dlis` (720 MB) |
| Casing | 11.75 in, 65 lb/ft, in a 14.75 in hole below 1,100 ft. Above that it sits inside the 22 in-hole string. Fresh water in the casing. Cement 14 ppg, 549 bbl. |
| Logged interval | −11 to 4,812 ft, 0.5 ft step, 9,647 levels with CBL |
| Image | AIBK, 72-sector acoustic impedance (MRayl) |
| SLB parameters (log print) | CBRA 47 mV (free-pipe reference), GOBO 6.6 mV (good bond), MATT 8.35 dB/ft, ZTCM 2.6 MRayl (cement), ZTGS 0.3 MRayl (gas). CBL adjustment factor 0.81 from 90 to 1,100 ft and 1.0 below. |

`conv16b.py` turns the DLIS into an ordinary LAS that holds only measurements (GR, CCL, TT, CBL, ECCE, VDL waveform, AIBK image). The app is given that LAS and nothing else: it sees none of Schlumberger's answers. SLB's answer curves go to a separate file (`ref16b.npz`) and are used only for scoring.

## Results: FORGE 16B(78)-32 against Schlumberger

| Check | Reference | Result |
|---|---|---|
| Impedance classes, sector by sector (339,149 sectors) | SLB solid/liquid/gas map (USLG) | **90.9 %** agree. Solid 91.2 %, liquid 89.0 %, gas 93.9 %. |
| Cement coverage per depth | SLB cement ratio USLGCR | r = **0.922**, mean \|Δ\| = 0.066 |
| Free-pipe amplitude, measured where the image shows no cement | SLB CBRA 47 mV · chart for 11.75 in, 45 mV | **44.8 mV** (−0.5 % from the chart, −4.8 % from SLB) |
| Fluid impedance, measured where liquid is seen all round | fresh water ≈ 1.5 MRayl · SLB mud 1.59 | **1.53 MRayl** |
| Top of cement from the image | same rule applied to SLB's cement ratio | **753 ft** vs **750 ft** (the CBL alone finds no TOC: it reads free pipe almost everywhere) |
| Bond Index, same references as SLB (47 / 6.6 mV) | SLB BI | mean \|Δ\| = **0.015**, r = 0.979 |
| Bond Index, automatic references (A_100% from the 65 lb/ft wall: 6.9 mV) | SLB BI (GOBO 6.6 mV) | mean \|Δ\| = **0.014**, r = 0.978 (0.030 with the old generic 2 mV) |
| Micro-annulus present, yes/no | SLB micro-debonding ratio (MDR ≥ 0.5) | precision **98.1 %**, recall **91.1 %**, accuracy **91.6 %** |
| Five-way category (free · bonded · channel · channel + micro-annulus · micro-annulus) | SLB cement ratio + MDR | **82.0 %** of all depths, **83.5 %** of the depths the app put in one of the five |

On this well the whole cemented section reads near free pipe on the CBL, while the ultrasonic shows cement. Schlumberger's own micro-debonding answer says the same. The app reaches that conclusion by itself: free pipe sits on the prediction (1.03×) while the cemented levels read about 5× louder than predicted. It reports a **well-wide micro-annulus** and plans a pressure pass over 3,976 ft of the 4,823 ft pass.

The rows above changed when A_100% began to follow the casing wall (see *Through-tubing SCMT log against its print* below). Before, with the generic 2 mV: Bond Index mean |Δ| 0.030, micro-annulus precision 96.1 % / recall 96.3 % / accuracy 94.0 %, five-way 80.6 % of all depths and 85.3 % of those classified. Per SLB category the recall moved as follows: plain channel 24.3 % → **76.1 %**, channel + micro-annulus 84.2 % → 73.8 %, micro-annulus 88.0 % → 87.1 %, free pipe unchanged at 83.6 %. The 27 runs now give the same answer on 50 % of the levels (63 % before): more levels sit near the line between a plain channel and channel + micro-annulus.

## Results: synthetic well with known answers

| Check | Result |
|---|---|
| Planted causes found (22 intervals, 3,450 depths) | **99.4 %** overall, lowest interval 91.7 % (the weak micro-annulus planted at the decision edge) |
| Free pipe / good bond measured from the image | 50.4 mV (true 52) · 3.28 mV (true 3.4) |
| Bond Index against the true references | mean \|error\| **0.010**, p95 0.013 (it was 0.12 with the chart value) |
| Borderline intervals (planted at the decision edge) | 67 % and 66 % of the 27 runs agree, which is what the confidence measure is for |

The synthetic well now has a 10.5 ppg extended lead (about 2.9 MRayl) above 2,550 m over a 15.8 ppg tail, and its lead cement attenuates the casing slightly less. That is why A_gb and the lowest interval moved a little from the first validation (99.4 %, 95.0 %).

## Cement job, pressure pass and 5-ft receiver

Added after the first validation. `features_check.js` checks each against a known answer.

| Check | Known answer | Result |
|---|---|---|
| Lead slurry 10.5 ppg (expected 2.90 MRayl) read as bonded | bonded (synthetic) | **99.9 %** with the cement job entered, 63.6 % without it |
| Each slurry against what the image reads | lead 2.9, tail 6.2 MRayl planted | lead 2.90 (1.00×), tail 6.11 (0.96×): both "as designed" |
| Pressure pass loaded from a LAS file and from a CSV file | shift −0.600 m, gain 1.040; one interval closes, one partly, one not | shift −0.599 m on GR, gain 1.039; **3 of 3** verdicts right, from both files |
| Pressure pass built from the real FORGE 16B log | shift −1.20 ft, gain 0.950, micro-annulus closed only at 2,000–2,600 ft | shift −1.18 ft (r 1.000), gain 0.950 from 897 free-pipe levels; **2,004–2,599 ft closes**, every other section does not |
| 5-ft receiver on the synthetic well | micro-annulus and light cement side with the CBL; fast formation and eccentring side with the image | **100 %** of the voting levels each way |
| 5-ft receiver on FORGE 16B | — | **No vote.** The VDL in this file is a display trace: the negative half is zeroed and the casing arrival is clipped at full scale (32767) on 89 % of the free-pipe levels. Its amplitude cannot be measured, and the app says so instead of voting. |

How each works:

* **Cement job.** Expected set-cement impedance Z = 1.5 + 5.41·(ρ − 1) MRayl, with ρ in g/cm³. The line runs through water (1.0 g/cm³, 1.5 MRayl) and the 14.0 ppg cement measured behind casing on FORGE 16B (5.17 MRayl, median of solid sectors at fully covered levels). It gives about 6.3 MRayl for 15.8 ppg neat Class G and 3.2 MRayl for an 11 ppg lead, inside the 2–8 MRayl light-to-neat range quoted in the ultrasonic-evaluation patent literature. Where a slurry is light, the solid threshold at those depths drops half-way between the casing fluid and that impedance (never above the fixed 2.6 MRayl).
* **Pressure pass.**
  1. The pass is depth-matched by cross-correlating GR (else CCL, else the CBL) over ±3 m, with sub-sample refinement.
  2. It is gain-matched on free pipe (else on levels both tools call bonded).
  3. Each section is judged by *gap closed* = log(A / A_press) ÷ log(A / A_pred): ≥ 50 % confirms a micro-annulus, < 20 % means it does not close. A micro-annulus closes under pressure and the amplitude falls; a channel does not change (EPA Guidance 34).
* **5-ft receiver.**
  1. The casing-arrival window is set on free pipe from the median VDL envelope, or an AM5F curve is used.
  2. At each depth where CBL and image disagree by more than 3 dB, the 5-ft reading sides with the one it is closer to, after scaling by the 5-ft/3-ft dB ratio measured where they agree.
  3. There is no vote from a clipped display trace, or from a VDL recorded with automatic gain.

Not proven: the cement-job relation is anchored on the same FORGE well it was measured on, so checking it there would be circular. The pressure-pass and 5-ft logic is checked against planted answers, not against a real pressure pass. No public well with a real pressure pass was found.

## What the real well changed in the engine

The first run on the real well found six problems, all of them fixed:

| Before | Evidence | Now |
|---|---|---|
| A gas- or air-filled annulus (Z ≈ 0, often negative after inversion) was thrown out as "ultrasonic not valid" on 877 levels | SLB calls those sectors gas with probability 0.99 (median Z −0.45 MRayl) | Valid measurement. The levels read as free pipe with gas behind. |
| The good-bond amplitude was clamped to 35 % of free pipe when the "full-ring" levels read 80 % of free pipe | Fully bonded cement attenuates ≥ ~9 dB over the 3-ft span, so a level that loud is not bonded | That reading is rejected, the calibration value is used, and the loud full-ring levels are reported as micro-annulus evidence |
| CBL louder than predicted on 30–70 % coverage was labelled "unexplained" | SLB: hydraulic communication on 93 % of those levels and micro-debonding 0.74 | New finding, **channel + micro-annulus likely**. It goes into the pressure-pass plan. |
| A median measured/predicted far from 1 was always called a calibration offset | Free pipe sat on the prediction (1.04×) and only the cemented levels were loud | The check is split into free-pipe and cemented levels. Calibration offset and well-wide micro-annulus are now told apart. |
| Bond Index free pipe raised to the 99.5th percentile of the log (55.9 mV) | Chart 45 mV, SLB 47 mV, image-confirmed free pipe 44.8 mV | Image-confirmed references become the Bond Index references unless typed by hand |
| Zero CBL (tool above the fluid level) labelled "sonic tool eccentred" | CBL 0.00–0.02 mV at the top of the log | New finding, **No CBL reading** (below 0.1 mV) |

Also fixed: the fluid impedance no longer picks up gas-cut sectors next to a gas annulus (1.05 → 1.53 MRayl), and lengths on the cross-check page follow the depth unit (ft/m) instead of always printing metres.

## Through-tubing SCMT log against its print

An operator SCMT log was checked against the service company's log print. It is a 7 in, 29 lb/ft liner logged through 2-7/8 in tubing, with oil above water in the casing. The print lists the parameters the service company used: tubing zone CBRA 104 mV / GOBO 1.3 mV, casing zone CBRA 63 mV / GOBO 5.13 mV, MATT 34.75 dB/m. No interpretation report came with it, so the reference below is a reading of the print, not a vendor answer.

**Print against file.** The CBL curve was digitised from six pages of the print and compared with the LAS: best depth shift 0.04 m, median |Δ| 0.30 mV over 5,388 points. They are the same data.

| Interval | On the print | App before | App now |
|---|---|---|---|
| Top 46 m | inside the tubing: collars every ~9.6 m, end of tubing at the strongest CCL signal, CBL falls from ~90 to ~3 mV | read as free pipe; its 86 mV became the free-pipe reference | found as tubing and left out (end of tubing at the CCL peak) |
| Top of cement | cement from the first casing level | TOC called at the end of tubing | "cemented from the top of the logged interval; the casing above the end of tubing was not measured" |
| Cemented interval in oil (~160 m) | CBL 0.9–4.7 mV, below GOBO: good bond | excellent by class, but the cross-check 59 % bonded, 39 % partial | BI ≥ 0.8 on 94–99 % of the levels; cross-check 81–92 % bonded (automatic, 7 in 29 lb/ft entered, or the vendor's 63 / 5.13 mV) |
| Step at the oil–water contact | CBL jumps from ~1 to ~48 mV where the fluid-density log changes | not flagged | flagged as a possible fluid effect, to check before reading it as a change in the cement |
| Perforated water interval (~90 m) | partial to poor bond, near free pipe at the perforations | partial / poor / free; near-free intervals called poor (86 mV reference) | partial / poor / free; near-free intervals called free pipe; no 3 m interval at BI ≥ 0.8 |

What changed in the engine:

* **Through-tubing logs.** The end of tubing is found from the collar spacing (tubing joints ~9.5 m above, casing joints ~12 m below), the strongest CCL signal there and the fall of the amplitude. The log above it is left out; *Properties → End of tubing* sets it by hand. No end of tubing is found on the other three operator files, the synthetic well or FORGE.
* **No casing size in the file.** A dialog asks for the size and weight. It can be skipped.
* **A_100% from the casing wall:** A_100% = A_free · 10^(−(14.2/t)·0.62/20). It gives 5.25 mV against the vendor's 5.13 mV here, and 6.9 against 6.6 mV on FORGE.
* **Bond Index classes on the textbook scale.** With A_100% from the casing, or with the vendor's GOBO entered, the old limits (0.56 / 0.27 / 0.05, set for a fixed 2 mV) made BI 0.62 "excellent"; on this log that is 13.5 mV in water at the perforations. The limits are now 0.80 / 0.38 / 0.07, where 0.80 is the usual good-bond cut-off. With no casing size, A_100% is a generic 7.4 % of A_free, so at an 80 mV free pipe the classes are still the classic 10 / 30 mV. The other Bond Index gates (TOC, VDL channelling rule, average-impedance check, two-interface states, sector free pipe) were moved the same way. Attenuation logs (SBT) take their 100 % reference from the best-bonded 2 % of the log itself, so they keep their earlier limits.
* **Seals from sector tools.** A sector tool's coverage is the mean sector Bond Index, so the image rule for a seal (coverage ≥ 0.97) almost never fired, and the cemented interval showed as *medium* isolating potential on 72–80 % of its levels. A sector seal is now a run where the mean sector Bond Index is at least 0.80 and no sector is open (a high mean can hide one open sector, which is a channel). On this log the cemented interval in oil is now *high* on 69–88 % of its levels (automatic to vendor references), with 137–155 m of seals; the perforated water interval has none. The seal text says that the sectors and the CBL come from the same tool, so a seal there is not a second, independent measurement.
* **Fluid-change flag.** A sharp step from bonded to poor, with 20 m of good bond above it and the transit time losing the casing arrival above and finding it below, is flagged. On the four operator files it fires once, at the contact. A file with no transit time gets no flag.

Effect on the other files: SBT and synthetic-well results unchanged; on the USIT export the classes move by a few levels per 20 m and the TOC by 0.0 m; on the long SCMT log the TOC moves from 903.7 to 903.9 m.

## Limits: what this does not prove

* **One real well.** It is the only public well found with both a CBL and an ultrasonic image in machine-readable form. Its bonded class has 2 depths in SLB's own answers, so *bonded* is checked only on the synthetic well.
* **The reference is an interpretation, not ground truth.** No pressure pass or pressure test was run on 16B. The scores measure agreement with Schlumberger's processing, not with what is in the annulus.
* **Channel against channel + micro-annulus.** With A_100% from the casing wall the app agrees with SLB's plain channels on 76 % of their levels (24 % with the old generic 2 mV), but on 74 % of the channel + micro-annulus levels (84 % before). The line between the two is a ratio of measured to predicted amplitude; a pressure pass is what decides between them.
* **The 100 %-bond amplitude** now comes from the casing wall (A_100% = A_free · 10^(−(14.2/t)·0.62/20), t in inches). Its two constants are fitted on two Schlumberger parameter sets, this well's (11.75 in, 65 lb/ft: 6.9 vs 6.6 mV) and one operator log (7 in, 29 lb/ft: 5.25 vs 5.13 mV). It is not checked on other casing sizes or on other tools. When the print lists the vendor's values, enter them in *Properties → Calibration*.
* **Zone-dependent CBL scaling** (SLB used ×0.81 from 90 to 1,100 ft only) is invisible to a LAS reader. The cross-check uses one free-pipe value for the whole pass.
* Some references could not be opened from the build environment (US patents 5036496 and 11015427, the BSEE cement-evaluation study, PetroWiki), so they are not used as evidence here.

## Sources

* Utah FORGE 16B(78)-32 wireline data, DOE GDR submission 1531: <https://gdr.openei.org/submissions/1531>. Schlumberger IBC-CBL main pass DLIS and log prints (parameter listings, calibration report).
* US EPA Region 8, *Ground Water Section Guidance No. 34: Cement Bond Logging Techniques and Interpretation*: free-pipe amplitude and transit-time tables for the 3-ft receiver, the logarithmic bond-index method, 0 % / 100 % bond intervals read from the log, 80 % bond over a minimum length for isolation. <https://www.epa.gov/sites/default/files/2015-08/documents/r8uic-guide34.pdf>
* Grosmangin, M., Kokesh, F.P. and Majani, P. (1961), *A sonic method for analyzing the quality of cementation of borehole casings*, J. Pet. Tech.: the bond-index relation used here.

## File reading

`las_formats_check.js` feeds 34 LAS files through the same path as the Open button. They cover:

- LAS 1.2, 2.0 and 3.0, the 3.0 files with `~Log_Definition` / `~Log_Data` and with a core section before the log
- wrapped lines
- data separated by blanks, tabs or commas, and decimal commas
- CRLF line ends, UTF-8 with a byte-order mark, UTF-16, and a Windows code page
- depth descending and in feet
- NULL = −9999
- fourteen CBL mnemonics

All 34 are read as expected. An open-hole file with no CBL curve is refused with a dialog that offers the PPFG document. Before this change, the same Open path:

- read RHOB as the CBL amplitude, without a warning
- failed on LAS 3.0 and on comma or decimal-comma data (5 files)
- failed in the PPFG loader on LAS 3.0 and on `GR.GAPI: …` header lines with no blank before the colon

On phones and tablets the file pickers carry no `accept` list, because iOS and Android grey out `.las` and `.dlis` under one. A `.zip` is opened and the log file inside it is used.

## Operator LAS files

Four operator LAS exports were loaded through the Open button: a Schlumberger SCMT CBL with eight sector amplitudes, a long SCMT log run from surface, a Baker SBT, and a Schlumberger USIT export. All four were read with no console errors. They showed seven faults, now fixed:

- **Free-pipe reference.** It came from the 99.5th percentile, so spikes and an interval reading above free pipe raised it. On the long log this was 145 mV against a measured 75 mV free pipe, and 819 m of free pipe were classed as poor bond. The reference is now the level of the longest steady high-amplitude interval. Intervals that read more than 20 % above it are reported, because cement cannot raise the amplitude.
- **Top of cement.** A TOC is now called only where free pipe lies above it. A log that starts in partial bond had been given a TOC inside the cement. The search for free pipe reaches four windows up, so a gradual change from free pipe to cement is still found.
- **Sector tools.** SCMT `NM1A`–`NM8A` were not recognised. The sector checks also had three problems:
  - Coverage used a solid/not-solid count, so a ring of partial bond predicted free pipe and was called "fluid". It is now the mean sector bond index.
  - A channel needed only one sector a little under the threshold. It now needs a poorly bonded sector beside a bonded one.
  - Free pipe and the TT reference came from levels where no sector was solid, which took in partial bond. Now every sector must read free.
- **Noise floor.** In good cement both the measured and the predicted amplitude are at the tool's noise floor, and their ratio flagged a false micro-annulus. Amplitudes are now compared above 3 % of free pipe.
- **TT stretch.** In good cement the TT detector fires late or sits at the end of its gate. That reading was rejected as a cycle skip. A long TT at low amplitude is now kept as valid.
- **Average impedance only.** An `AIAV` curve with no image was not used. It is now shown as a track, with a quick check for intervals where the CBL and the average disagree outright.
- **Casing size and gamma ray.** The casing size is now read from `ERAV` (2 × external radius) or from a single size named in the header text. `GR_EDTC` and similar suffixed gamma-ray names are now recognised.

The FORGE and synthetic results above are unchanged by these fixes, except one FORGE depth in 9,647.

`inspect_file.js` prints what the workstation made of any file: curve mapping, calibration, top of cement, and findings by depth.

## Against a service company's interpretation report

Two operator wells logged with a Weatherford URS-CBL (CBL/VDL and an ultrasonic impedance image in one run, 7 in casing) came with the service company's final interpretation reports. The reports word each zone: *good*, *good to medium*, *medium*, *contaminated*, *patchy*. The LAS files carry the vendor's own Bond Index and its gas and liquid image shares (`PGAS`, `PGNF`). Agreement is measured by logged length. "Half class" counts *good to medium* as agreeing with good or with medium; "exact" needs the same words. *Contaminated* is scored as medium and *patchy* as medium to poor.

What the files showed, and what changed:

- **Free pipe.** The vendor's Bond Index is an exact function of the 3-ft amplitude. On one well it is the log form with A_free 62.0 mV and A_100% 3.31 mV; on the other it is linear, BI = 1 − A/62. The app had used 80 and 34 mV. When a Bond Index curve in the file fits the amplitude exactly (|r| ≥ 0.999), the free pipe (and, on the log form, A_100%) is now read back from it. A free pipe measured in the pass that is more than 30 % off the vendor's is reported and not used.
- **Casing size.** Neither header names the casing. It is now read from the ultrasonic tool's inner diameter and wall thickness (`DIAV`, `THAV`, or the radius curves): 7 in on both wells, and 32 lb/ft on the one whose wall is in the file.
- **Bond Index classes.** The reports call good bond at 12.5 mV or less in 7 in casing: 20 % of free pipe, or 80 % on a linear Bond Index. On the log form 12.5 mV falls near BI 0.55, so the old 80/60/40/20 bands put it in the wrong class. A vendor Bond Index on the log form is now classed on its linear equivalent 1 − A/A_free, with bands at 90 / 80 / 50 / 20 %.
- **Cement threshold.** The vendor's gas + liquid shares are, level by level, the share of sectors below 2.30 MRayl (mean difference 0.3 % and 2.9 % of the ring). The app used 2.6 MRayl. When `PGAS` and `PGNF` are in the file, the threshold that reproduces them is used, and the calibration table says so.
- **Speckle read as channels.** Isolated low-impedance sectors made a *channel* finding. A channel now has to run along the casing for at least the "channel from" length; a liquid patch that runs nowhere is partial cover. Channel levels fell from 3,526 to 2,192 on one well and from 1,274 to 310 on the other. FORGE and the synthetic well are unchanged by this.
- **One call from both tools.** The reports word each zone from the CBL and the image together. A new *zone call* does the same. CBL: amplitude as a share of free pipe, up to 20 % good, 50 % medium, 80 % poor, above that free pipe. Image: share of the ring below the threshold, up to 15 % good, 50 % medium, 90 % poor. The same class from both gives that class; neighbouring classes give *good to medium* or *medium to poor*; classes further apart give the one between. Running medians over 3 m; zones under 5 m join the neighbour closest in class. It is the first tab of the cross-check, a log track, a section of the PDF report and a column of the CSV.

Agreement with the reports by length, before → after (full output in `results.txt`):

| | Well A, half class | Well A, exact | Well B, half class | Well B, exact |
|---|---|---|---|---|
| Bond Index classes | 78.4 → 83.6 % | 23.3 → 26.9 % | 57.4 → 73.1 % | 46.6 → 57.7 % |
| Zonation | 77.7 → 79.7 % | 23.8 → 24.3 % | 63.1 → 75.3 % | 52.3 → 59.9 % |
| Cross-check findings | 76.6 → 81.8 % | 23.3 → 30.3 % | 72.8 → 76.7 % | 56.9 → 61.1 % |
| Zone call (new) | 87.6 % | 67.7 % | 95.0 % | 71.0 % |

The Bond Index classes, the zonation and the cross-check findings have no *good to medium*, so their exact scores stay low on a report that uses it.

Where the app and the reports still differ:

- **A 36 m zone the report calls medium.** The CBL reads 9.7–10.8 mV there, 16–17 % of free pipe and under the report's own 12.5 mV good-bond limit, and the image is 78–93 % solid. The app calls it good or good to medium. The report's word must rest on something the LAS does not carry, such as the VDL or the analyst's judgement.
- **A 22 m zone the report calls contaminated.** The app calls 64 % of it good and 36 % medium. Contaminated cement reads as cement on both tools; the numbers alone do not separate it.

Effect on the other files: the four operator files above and the SCMT print comparison give the same results as before. On FORGE the categories are unchanged and "same in all 27 runs" moves from 50 to 51 %; on the synthetic well 99.3 → 99.4 %.

## Changes made on the published page, merged here

The published page had been edited outside this branch after the SCMT print check. Those edits are merged into this version:

- **Free-pipe chart** on the US EPA Region 8 Guidance No. 34 values (7 in: 62 mV, was 61), and the continuous length of ≥ 80 % bond that guidance asks for isolation, by casing size, as the default minimum barrier (7 in: 33 ft, 10.1 m).
- **Amplitude in volts** is read in mV, and negative amplitudes are reported.
- **Free-pipe reference.** Steady runs are looked for at three amplitude levels, and free pipe is the loudest steady interval rather than merely the longest, so a short free-pipe section above a long light-lead interval is chosen over the light lead.
- **Top of cement under a light lead.** When no good bond follows the free pipe, the TOC is where the amplitude leaves free pipe for good.
- **PPFG:** an input for the normal pore-pressure gradient (brine is usually 8.6–9.0 ppg, not 8.33), the Biot term in the Eaton effective stress, and the signs of the Gulf Coast Poisson-ratio correlation.

On the operator files the free-pipe rule as published moved two results the wrong way, so it was adjusted:

- On the long SCMT log, a 73 m interval that reads above free pipe (another pipe, deep in the well) became the reference: 131 mV in place of the 75 mV measured over 819 m, and the TOC moved from 904 m to 88 m. Without the casing size, a louder run lying wholly below the longest one no longer sets the floor: free pipe sits above the cement.
- On the USIT export, a 10 m patch reading 37.6 mV where the average impedance reads 3–4 MRayl (cement) passed the 60 % of chart floor and became the reference, and the TOC moved from 2,007 to 2,473 m. With the casing known, a run must now reach 70 % of the chart, the ~30 % loss to heavy mud that API TR 10TR1 allows. The reference is now 62.0 mV, measured over the 7 m of free pipe between the liner top and the TOC, and the TOC stays at 2,007 m.

With the adjustment, the light-lead case the edit was made for still picks the short free-pipe section, on synthetic logs with and without the casing size. FORGE, the synthetic well, the LAS dialect suite, the two report wells and the SCMT print comparison give the same results as before the merge.

## Reproduce

```bash
pip install dlisio numpy           # converter only
python3 validation/conv16b.py main.dlis f16b_ibc_cbl.las ref16b.npz
node validation/run_app.js f16b_ibc_cbl.las app16b.json
node validation/run_app.js f16b_ibc_cbl.las app16b_vendor.json \
  "CAL.locked=true;CAL.freePipe=47;CAL.bonded=6.6;CAL.source='manual';runAnalysis();"
python3 -I validation/compare16b.py ref16b.npz app16b.json app16b_vendor.json
node validation/demo_check.js
node validation/features_check.js f16b_ibc_cbl.las
node validation/las_formats_check.js
node validation/inspect_file.js <any log file> [bin m]
```

`run_app.js`, `demo_check.js` and `features_check.js` need Playwright with Chromium. The full output of the last run is in `results.txt`.
