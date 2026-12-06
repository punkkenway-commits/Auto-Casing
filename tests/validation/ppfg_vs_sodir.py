"""Fracture gradient of every K method vs published LOT/FIT (Sodir FactPages), and the tool's
pore pressure vs the drilling mud weight. usage: ppfg_vs_sodir.py <dir of fp_dump_all.js outputs> <dir with the Sodir CSV tables> [--csv out]"""
import json, csv, sys, os, glob, collections, numpy as np
dump_dir, sod = sys.argv[1], sys.argv[2]
SG2PPG = 8.3454
lot = collections.defaultdict(list); mud = collections.defaultdict(list)
for r in csv.DictReader(open(os.path.join(sod, 'wellbore_casing_and_lot.csv'), encoding='utf-8-sig')):
    e = float(r['wlbLotMudDencity'] or 0)
    if e > 0: lot[r['wlbName'].strip()].append((float(r['wlbCasingDepth']), e*SG2PPG, r['wlbFormationTestType'].strip() or 'LOT'))
for r in csv.DictReader(open(os.path.join(sod, 'wellbore_mud.csv'), encoding='utf-8-sig')):
    w = float(r['wlbMudWeightAtMD'] or 0)
    if w > 0: mud[r['wlbName'].strip()].append((float(r['wlbMD']), w*SG2PPG))
L, M, keys = [], [], None
files = sorted(glob.glob(os.path.join(dump_dir, '*.dump.json'))) or [f for f in sorted(glob.glob(os.path.join(dump_dir, '*.json'))) if not f.endswith('.tests.json')]
for f in files:
    name = os.path.basename(f).split('.')[0].replace('_', '/', 1)
    d = json.load(open(f)); keys = d['keys']
    R = np.array([[np.nan if v is None else v for v in r] for r in d['rows']], float)
    if not len(R): continue
    zm, svg, ppg, syn = R[:, 0], R[:, 11], R[:, 12], R[:, 15]
    fg = {k: R[:, 16+i] for i, k in enumerate(keys)}
    real = syn == 0
    for zs, emw, typ in lot.get(name, []):
        m = real & (zm >= zs) & (zm <= zs+15)
        if m.sum() < 5: continue
        row = dict(well=name, depth_m=zs, type=typ, lot=emw, sv=np.median(svg[m]), pp=np.median(ppg[m]))
        for k in keys: row['fg_'+k] = np.nanmedian(fg[k][m])
        L.append(row)
    for zmw, mw in mud.get(name, []):
        m = real & (np.abs(zm-zmw) <= 10)
        if m.sum() < 5: continue
        M.append(dict(well=name, depth_m=zmw, mw=mw, pp=np.median(ppg[m])))
def stats(e):
    e = np.array(e); return 'n %3d  bias %+5.2f  MAE %4.2f  RMSE %4.2f  |err|<=1 ppg %3.0f%%  <=2 ppg %3.0f%%' % (len(e), e.mean(), np.abs(e).mean(), np.sqrt((e**2).mean()), 100*np.mean(np.abs(e) <= 1), 100*np.mean(np.abs(e) <= 2))
print('LOT/FIT points: %d in %d wells' % (len(L), len(set(r['well'] for r in L))))
for k in keys: print('  Fg %-13s - LOT: %s' % (k, stats([r['fg_'+k]-r['lot'] for r in L])))
print('  Sv            - LOT: %s' % stats([r['sv']-r['lot'] for r in L]))
Kl = np.array([(r['lot']-r['pp'])/(r['sv']-r['pp']) for r in L if r['sv']-r['pp'] > 0.5])
print('  K back-calculated from LOT (tool Pp): median %.2f  IQR %.2f-%.2f  (Eaton nu=0.25 -> K 0.33)' % (np.median(Kl), *np.percentile(Kl, [25, 75])))
print('Mud levels: %d in %d wells' % (len(M), len(set(r['well'] for r in M))))
ov = np.array([r['mw']-r['pp'] for r in M]); z = np.array([r['depth_m'] for r in M])
print('  MW - Pp: median %+.2f ppg ; Pp > MW at %.0f%% ; Pp > MW + 1 ppg at %.0f%% of levels' % (np.median(ov), 100*np.mean(ov < 0), 100*np.mean(ov < -1)))
for lo, hi in ((0, 800), (800, 1500), (1500, 2500), (2500, 5000)):
    m = (z >= lo) & (z < hi)
    if m.sum(): print('    %4d-%4d m  n %3d  Pp > MW %3.0f%%  Pp > MW+1 %3.0f%%' % (lo, hi, m.sum(), 100*np.mean(ov[m] < 0), 100*np.mean(ov[m] < -1)))
if '--csv' in sys.argv:
    out = sys.argv[sys.argv.index('--csv')+1]
    with open(out, 'w', newline='') as fh:
        w = csv.DictWriter(fh, fieldnames=list(L[0].keys())); w.writeheader()
        for r in L: w.writerow({k: (round(v, 3) if isinstance(v, float) else v) for k, v in r.items()})
