"""Compare the workstation's answers on FORGE 16B(78)-32 with Schlumberger's processed answers.

    python3 -I validation/compare16b.py ref16b.npz app16b.json [app16b_vendor.json]

ref16b.npz   : written by conv16b.py from the SLB DLIS (SLB answer curves + raw AIBK image)
app16b.json  : written by run_app.js on the LAS made by conv16b.py (automatic settings)
app16b_vendor.json (optional): same, with SLB's own references entered (A_fp 47 and MSA 4.04 mV)
"""
import json, sys, warnings
warnings.filterwarnings("ignore", category=RuntimeWarning)
import numpy as np

ref_path, app_path = sys.argv[1], sys.argv[2]
vendor_path = sys.argv[3] if len(sys.argv) > 3 else None
R = np.load(ref_path)


def slb(key, idx=None):
    v = R[key].astype(float)
    if idx is not None:
        v = v[idx]
    v[v <= -999] = np.nan
    return v


def line(title, **kv):
    print(f'{title:44s} ' + '  '.join(f'{k}={v}' for k, v in kv.items()))


def stats(a, b):
    m = np.isfinite(a) & np.isfinite(b)
    d = a[m] - b[m]
    return dict(n=int(m.sum()), r=f'{np.corrcoef(a[m], b[m])[0, 1]:.3f}', mean_abs=f'{np.mean(np.abs(d)):.3f}',
                bias=f'{np.mean(d):+.3f}', p95_abs=f'{np.percentile(np.abs(d), 95):.3f}')


print('=' * 100)
print('1. Sector level - impedance thresholds (2.6 MRayl cement, 0.3 MRayl gas) against the SLB solid/liquid/gas map')
Z = R['AIBK'].astype(float)
Z36 = np.nanmean(np.stack([Z[:, 0::2], Z[:, 1::2]]), axis=0)        # 72 -> 36 sectors, as the SLB map
U = R['USLG']
group = {0: 'S', 1: 'S', 3: 'S', 5: 'L', 6: 'L', 7: 'L', 12: 'L', 11: 'G', 15: 'G', 16: 'G'}   # 4, 10 = undetermined
ref = np.full(U.shape, '-', dtype='<U1')
for c, g in group.items():
    ref[U == c] = g
ours = np.where(~np.isfinite(Z36), '-', np.where(Z36 >= 2.6, 'S', np.where(Z36 < 0.3, 'G', 'L')))
m = (ref != '-') & (ours != '-')
line('sector agreement S/L/G', n=int(m.sum()), agree=f'{np.mean(ours[m] == ref[m]) * 100:.1f}%')
for a in 'SLG':
    row = [int(np.sum(m & (ref == a) & (ours == b))) for b in 'SLG']
    line(f'  SLB {a} -> ours S/L/G', counts=row, recall=f'{row["SLG".index(a)] / max(1, sum(row)) * 100:.1f}%')

app = json.load(open(app_path))
rows = app['rows']
dm = np.array([x[0] for x in rows])
col = lambda j: np.array([np.nan if x[j] is None else x[j] for x in rows], float)
cbl, bi, cov = col(1), col(2), col(3)
cls = np.array([x[6] or '' for x in rows])
dft = R['DEPT'] * 0.3048
idx = np.clip(np.searchsorted(dft, dm), 0, len(dft) - 1)
assert np.all(np.abs(dft[idx] - dm) < 0.08), 'depth grids do not line up'

print('=' * 100)
print('2. Depth level - the app (automatic settings) against SLB answer curves')
line('CBL read by the app vs SLB CBLF', **stats(cbl, slb('SLB_CBLF', idx)))
line('coverage vs SLB cement ratio USLGCR', **stats(cov, slb('SLB_USLGCR', idx)))
line('Bond Index vs SLB BI (auto references)', **stats(bi, slb('SLB_BI', idx)))
line('free pipe A_fp (app, measured)', value=f"{app['Afp']:.2f} mV", chart=f"{app['chartFree']} mV", SLB_CBRA='47 mV')
line('casing-fluid impedance (app, measured)', value=f"{app['zFluid']:.2f} MRayl", fresh_water='~1.5 MRayl',
     SLB_mud=f"{np.nanmedian(slb('SLB_CZMD')):.2f} MRayl")


def toc(depth, c, w):
    for i in range(len(depth) - w):
        if c[i] >= 0.5:
            seg = c[i:i + w]
            seg = seg[np.isfinite(seg)]
            if len(seg) >= w / 2 and np.mean(seg >= 0.5) >= 0.8:
                return depth[i]
    return None


t_slb = toc(R['DEPT'], slb('SLB_USLGCR'), 66)
line('top of cement from the image (same rule)', app=f"{app['tocImg'] / 0.3048:.1f} ft" if app['tocImg'] else 'none',
     SLB_cement_ratio=f'{t_slb:.1f} ft', CBL_only=app['tocCBL'])

# SLB categories from its own answers: cement ratio + micro-debonding ratio
cr, mdr = slb('SLB_USLGCR', idx), slb('SLB_MDR', idx)
s = np.full(len(dm), 'n/a', dtype='<U12')
s[cr <= 0.15] = 'FREE'
s[(cr > 0.15) & (cr < 0.7) & (mdr < 0.5)] = 'CHANNEL'
s[(cr > 0.15) & (cr < 0.7) & (mdr >= 0.5)] = 'CHAN+MICRO'
s[(cr >= 0.7) & (mdr < 0.5)] = 'BONDED'
s[(cr >= 0.7) & (mdr >= 0.5)] = 'MICRO'
mp = {'FREE': 'FREE', 'FLUID': 'FREE', 'MICRO': 'MICRO', 'MICROCH': 'CHAN+MICRO', 'BONDED': 'BONDED',
      'CHANNEL': 'CHANNEL', 'PARTIAL': 'CHANNEL', 'LIGHT': 'CHANNEL'}
o = np.array([mp.get(c, 'other') for c in cls])
cats = ['FREE', 'BONDED', 'CHANNEL', 'CHAN+MICRO', 'MICRO']
m = np.isin(s, cats)
print('\n   SLB category (rows) against the app finding (columns)')
print('   %-12s' % '' + ''.join('%11s' % c for c in cats) + '%9s' % 'other' + '   recall')
for a in cats:
    mm = m & (s == a)
    row = [int(np.sum(mm & (o == b))) for b in cats]
    print('   %-12s' % a + ''.join('%11d' % v for v in row) + '%9d' % int(np.sum(mm & (o == 'other'))) +
          '   %5.1f%%' % (row[cats.index(a)] / max(1, mm.sum()) * 100))
line('same category as SLB', of_all=f'{np.mean(o[m] == s[m]) * 100:.1f}%',
     of_classified=f"{np.sum(m & (o == s)) / np.sum(m & (o != 'other')) * 100:.1f}%")
sm, om = np.isin(s, ['MICRO', 'CHAN+MICRO']), np.isin(o, ['MICRO', 'CHAN+MICRO'])
tp, fp, fn, tn = (int(np.sum(m & a & b)) for a, b in ((sm, om), (~sm, om), (sm, ~om), (~sm, ~om)))
line('micro-annulus present (yes/no) vs SLB MDR', precision=f'{tp / (tp + fp) * 100:.1f}%',
     recall=f'{tp / (tp + fn) * 100:.1f}%', accuracy=f'{(tp + tn) / m.sum() * 100:.1f}%')
others = {c: int(np.sum(cls == c)) for c in sorted(set(cls)) if mp.get(c) is None}
line('findings outside the five categories', **others)
line('pressure pass', length=f"{app['ppLen'] / 0.3048:.0f} ft", of_pass=f"{app['passLen'] / 0.3048:.0f} ft",
     both_tools_valid=f"{app['bothPct']:.0f}%", same_in_27=f"{app['sameAllPct']:.0f}%")

print('=' * 100)
print('3. Bond Index law - same formula, different references')
a, sb = slb('SLB_CBLF'), slb('SLB_BI')
ok = np.isfinite(a) & np.isfinite(sb)
a, sb = a[ok], sb[ok]
for name, afp, agb in (('SLB references 47 / 4.04 mV', 47, 4.04), ('app automatic', app['CAL']['freePipe'], app['CAL']['bonded'])):
    b = np.clip(np.log(afp / np.maximum(a, 1e-3)) / np.log(afp / agb), 0, 1)
    d = b - sb
    line(f'  BI = log(Afp/A)/log(Afp/A100), {name}', mean_abs=f'{np.mean(np.abs(d)):.3f}',
         p95_abs=f'{np.percentile(np.abs(d), 95):.3f}', bonded_part_bias=f'{np.mean(d[sb > 0.1]):+.3f}')
if vendor_path:
    v = json.load(open(vendor_path))
    vb = np.array([np.nan if x[2] is None else x[2] for x in v['rows']], float)
    line('  app with SLB references entered', **stats(vb, slb('SLB_BI', idx)))
