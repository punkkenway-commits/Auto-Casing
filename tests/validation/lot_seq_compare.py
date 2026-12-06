"""Accuracy of the PPFG module's fracture gradient against published LOT/FIT tests.

usage: python3 lot_seq_compare.py <dir with <well>.json from fp_lot_seq.js> [--csv out.csv]

Reports, over the tests that fall inside the logged interval:
  A. every uncalibrated K method (what the tool gives with no tests entered);
  B. K back-calculated from the tests with the tool's own Sv and Pp;
  C. "Calibrated to LOT/FIT tests" run sequentially: each test predicted by the tool with only
     the shallower tests of the same well entered (what a user has while drilling ahead);
  D. one regional constant K (median of the other wells' back-calculated K, leave-one-well-out).
"""
import json, sys, os, glob, numpy as np

d_in = sys.argv[1]
MIN_REAL = 3            # measured (non-synthetic) log levels needed in the test interval


def stats(e):
    e = np.asarray(e, float)
    if not len(e): return 'n   0'
    return 'n %3d  bias %+5.2f  MAE %4.2f  RMSE %4.2f  within 1 ppg %3.0f%%  within 2 ppg %3.0f%%' % (
        len(e), e.mean(), np.abs(e).mean(), np.sqrt((e ** 2).mean()), 100 * np.mean(np.abs(e) <= 1), 100 * np.mean(np.abs(e) <= 2))


T, S, keys = [], [], None
for f in sorted(glob.glob(os.path.join(d_in, '*.json'))):
    if f.endswith('.tests.json') or f.endswith('.dump.json'): continue
    well = os.path.basename(f)[:-5].replace('_', '/', 1)
    r = json.load(open(f)); keys = [k for k in r['keys'] if k != 'lot']
    for i, t in enumerate(r['tests']):
        t['well'] = well; t['i'] = i
        t['use'] = bool(t['ok']) and t.get('real', 0) >= MIN_REAL and t.get('fgAll') is not None
        T.append(t)
    for s in r['seq']:
        s['well'] = well; S.append(s)

U = [t for t in T if t['use']]
print('tests in Sodir for these wells: %d   inside the log with >= %d measured levels: %d in %d wells' % (
    len(T), MIN_REAL, len(U), len(set(t['well'] for t in U))))
print('  types: %s' % {k: sum(1 for t in U if t['type'] == k) for k in ('LOT', 'FIT')})

print('\nA. Uncalibrated K methods, Fg - test EMW (ppg):')
for k in keys:
    print('   %-13s %s' % (k, stats([t['fgAll'][k] - t['emw'] for t in U])))
print('   %-13s %s' % ('Sv (bound)', stats([t['sv'] - t['emw'] for t in U])))

K = np.array([t['Kraw'] for t in U if t.get('Kraw') is not None])
print('\nB. K back-calculated from the tests (tool Sv and Pp): median %.2f  IQR %.2f-%.2f  (Eaton nu=0.25 gives 0.33)' % (
    np.median(K), *np.percentile(K, [25, 75])))
bp = [t for t in U if t['emw'] < t['pp'] - 0.05]
print('   tests whose EMW is below the tool\'s Pp there: %d of %d (Pp overestimated at those shoes)' % (len(bp), len(U)))

# C. sequential prediction from the shallower tests
byk = {(t['well'], t['i']): t for t in T}
C = []
for s in S:
    t = byk.get((s['well'], s['k']))
    if not t or not t['use'] or s['fg'] is None or s['nCal'] < 1: continue
    C.append((s, t))
print('\nC. Calibrated to LOT/FIT, each test predicted from the shallower tests only:')
print('   %-13s %s' % ('calibrated', stats([s['fg'] - t['emw'] for s, t in C])))
for k in ('eaton', 'eaton_gc', 'eaton_gom', 'mk', 'zamora'):
    if k in keys: print('   %-13s %s   (same tests, uncalibrated)' % (k, stats([t['fgAll'][k] - t['emw'] for s, t in C])))

# D. one regional K, leave-one-well-out
D = []
for t in U:
    ko = np.array([u['Kraw'] for u in U if u['well'] != t['well'] and u.get('Kraw') is not None])
    kk = float(np.clip(np.median(ko), 0.1, 1.5))
    D.append((t, kk * (t['sv'] - t['pp']) + t['pp']))
print('\nD. One regional constant K (median of the other wells, about %.2f):' % np.median([K]))
print('   %-13s %s' % ('all tests', stats([fg - t['emw'] for t, fg in D])))
cset = set((t['well'], t['i']) for s, t in C)
print('   %-13s %s' % ('C subset', stats([fg - t['emw'] for t, fg in D if (t['well'], t['i']) in cset])))

if '--csv' in sys.argv:
    import csv
    out = sys.argv[sys.argv.index('--csv') + 1]
    seqmap = {(s['well'], s['k']): s for s, t in C}
    with open(out, 'w', newline='') as fh:
        w = csv.writer(fh)
        w.writerow(['well', 'depth_m', 'type', 'emw_ppg', 'sv_ppg', 'pp_ppg', 'K_backcalc'] + ['fg_' + k for k in keys] + ['fg_calibrated_from_shallower'])
        for t in U:
            s = seqmap.get((t['well'], t['i']))
            w.writerow([t['well'], t['z'], t['type'], round(t['emw'], 3), round(t['sv'], 3), round(t['pp'], 3), round(t['Kraw'], 3)] +
                       [round(t['fgAll'][k], 3) for k in keys] + [round(s['fg'], 3) if s else ''])
