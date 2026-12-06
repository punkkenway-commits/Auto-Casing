"""Compare the tool's Bond Index with a reference Bond Index.
usage: python3 compare_bi.py dump.json [--ref=vendor|--ref=formula:<Afree>:<A100>]
  vendor           the BI curve carried in the file (row[7] of cbl_dump_ref.js output)
  formula:Af:A100  SLB formula BI = log(Af/CBL)/log(Af/A100) on the tool's CBL curve
Reference samples outside [-0.05, 1.05] are logging garbage (e.g. SLB writes BI = -4909.9
at a bad frame) and are dropped; the rest are clipped to [0, 1]."""
import json, sys, math, signal, numpy as np
if hasattr(signal, 'SIGPIPE'): signal.signal(signal.SIGPIPE, signal.SIG_DFL)
a = sys.argv[1:]
d = json.load(open(a[0]))
ref = 'vendor'
for x in a[1:]:
    if x.startswith('--ref='): ref = x[6:]
rows = d['rows']
z = np.array([r[0] for r in rows]); cbl = np.array([r[1] for r in rows], float); bi = np.array([r[3] for r in rows], float)
if ref == 'vendor':
    rb = np.array([np.nan if r[7] is None else r[7] for r in rows], float)
elif ref.startswith('formula:'):
    _, af, a1 = ref.split(':'); af = float(af); a1 = float(a1)
    rb = np.clip(np.log(af / np.maximum(cbl, 1e-3)) / np.log(af / a1), 0, 1)
m = np.isfinite(rb) & np.isfinite(bi) & (rb >= -0.05) & (rb <= 1.05)
if (~m & np.isfinite(rb)).sum(): print('dropped %d reference sample(s) outside [-0.05, 1.05]' % (~m & np.isfinite(rb)).sum())
z, cbl, bi, rb = z[m], cbl[m], bi[m], np.clip(rb[m], 0, 1)
dd = bi - rb
cls = lambda x: np.digitize(x, [0.05, math.log(80/30)/math.log(40), math.log(80/10)/math.log(40)])
print('levels %d  |  tool CAL %s/%s (%s)' % (len(z), d['CAL']['freePipe'], d['CAL']['bonded'], d['CAL']['source']))
print('mean|dBI| %.4f  bias %+.4f  p95|dBI| %.4f  max %.3f' % (np.mean(np.abs(dd)), np.mean(dd), np.percentile(np.abs(dd), 95), np.max(np.abs(dd))))
print('4-class agreement %.1f%%   isolation (BI>=0.8) agreement %.1f%%' % (100*np.mean(cls(bi) == cls(rb)), 100*np.mean((bi >= 0.8) == (rb >= 0.8))))
# TOC: tool algorithm (detectTOC, thr 0.4) applied to tool BI and to reference BI
def detect_toc(z, b, thr=0.40):
    n = len(z); z0, z1 = z[0], z[-1]; span = z1 - z0
    L = max(3, min(15, span*0.03))
    cem = np.concatenate([[0], np.cumsum(b >= thr)])
    idx = lambda q: int(np.searchsorted(z, q, 'left'))
    def frac(p, q):
        i, j = idx(p), idx(q); return (cem[j]-cem[i])/(j-i) if j > i else None
    for i in range(n):
        q = z[i]
        if q-L < z0-1e-9 or q+3*L > z1+1e-9 or b[i] < thr: continue
        A, B, S = frac(q-L, q), frac(q, q+L), frac(q, q+3*L)
        if None in (A, B, S): continue
        if A <= 0.5 and B >= 0.6 and S >= 0.7: return q
    return None
def iso_top(z, b, lim=0.8, mci_m=10*0.3048):
    # shallowest start of a continuous run with BI >= lim at least MCI long
    ok = b >= lim; i = 0; n = len(z)
    while i < n:
        if ok[i]:
            j = i
            while j+1 < n and ok[j+1]: j += 1
            if z[j]-z[i] >= mci_m: return z[i]
            i = j+1
        else: i += 1
    return None
ft = lambda v: 'none' if v is None else '%.1f m = %.0f ft' % (v, v/0.3048)
order = np.argsort(z); z, bi, rb = z[order], bi[order], rb[order]
print('TOC (tool algorithm, BI>=0.4 sustained): tool BI %s | reference BI %s' % (ft(detect_toc(z, bi)), ft(detect_toc(z, rb))))
print('Top of isolation-quality bond (BI>=0.8 for >=10 ft): tool BI %s | reference BI %s' % (ft(iso_top(z, bi)), ft(iso_top(z, rb))))
print('tool-reported TOC: %s' % ft(d['toc']['depth'] if d.get('toc') else None))
