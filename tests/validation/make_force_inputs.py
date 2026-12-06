"""Build the inputs for the North Sea PPFG validation from the public data.

usage: python3 -I make_force_inputs.py <sodir_dir> <las_dir> <work_dir> [--max-incl 6]

  sodir_dir  Sodir FactPages CSV exports: wellbore_casing_and_lot.csv, wellbore_exploration_all.csv
  las_dir    FORCE 2020 LAS files (lithology_competition/data/las_files_Lithostrat_data)
  work_dir   receives params.tsv (well, water depth ft, KB elevation ft) and <well>.tests.json

A well is used when Sodir lists at least one LOT/FIT with a non-zero EMW and its maximum
inclination is at most --max-incl degrees, so that measured depth is close to vertical depth
(the PPFG module treats log depth as TVD). Test EMWs are kept in g/cm3 exactly as published;
the tool converts any EMW below 4 from specific gravity to ppg (x 8.3454).
"""
import csv, json, os, sys, collections

sod, las_dir, work = sys.argv[1:4]
max_incl = float(sys.argv[sys.argv.index('--max-incl') + 1]) if '--max-incl' in sys.argv else 6.0
os.makedirs(work, exist_ok=True)
lot = collections.defaultdict(list)
for r in csv.DictReader(open(os.path.join(sod, 'wellbore_casing_and_lot.csv'), encoding='utf-8-sig')):
    e = float(r['wlbLotMudDencity'] or 0)
    if e > 0:
        lot[r['wlbName'].strip()].append({'z': float(r['wlbCasingDepth']), 'emw': e,
                                          'type': (r['wlbFormationTestType'].strip().upper() or 'LOT'),
                                          'name': (r['wlbCasingType'].strip() + ' ' + r['wlbCasingDiameter'].strip()).strip()})
expl = {r['wlbWellboreName'].strip(): r for r in csv.DictReader(open(os.path.join(sod, 'wellbore_exploration_all.csv'), encoding='utf-8-sig'))}
n_w = n_t = 0
with open(os.path.join(work, 'params.tsv'), 'w') as fh:
    for f in sorted(os.listdir(las_dir)):
        if not f.lower().endswith('.las'): continue
        w = f[:-4]; name = w.replace('_', '/', 1); e = expl.get(name)
        tests = sorted(lot.get(name, []), key=lambda t: t['z'])
        if not tests or not e or float(e['wlbMaxInclation'] or 99) > max_incl: continue
        json.dump(tests, open(os.path.join(work, w + '.tests.json'), 'w'))
        fh.write('%s\t%.0f\t%.0f\n' % (w, float(e['wlbWaterDepth']) * 3.28084, float(e['wlbKellyBushElevation']) * 3.28084))
        n_w += 1; n_t += len(tests)
print('%d wells, %d LOT/FIT tests -> %s' % (n_w, n_t, work))
