"""VDL classification and final interpretation against the logging company's Bond Index.

usage: python3 vdl_vs_bi.py dump.json        (dump from cbl_dump_ref.js on a file with a BI curve)

There is no independent ground truth for the waveform, so the check is one of consistency:
where the vendor BI says free pipe (BI < 0.1) the VDL should look like free pipe (strong,
straight casing arrivals), and where it says isolation-quality bond (BI >= 0.8) the VDL
should show weak casing arrivals.
"""
import json, sys, collections, signal
if hasattr(signal, 'SIGPIPE'): signal.signal(signal.SIGPIPE, signal.SIG_DFL)
d = json.load(open(sys.argv[1]))
rows = [r for r in d['rows'] if r[7] is not None and -0.05 <= r[7] <= 1.05 and r[6]]
print('levels with VDL class and vendor BI: %d' % len(rows))
for name, sel in (('vendor BI < 0.1 (free pipe)', lambda b: b < 0.1), ('0.1 <= BI < 0.8 (partial)', lambda b: 0.1 <= b < 0.8),
                  ('vendor BI >= 0.8 (isolation)', lambda b: b >= 0.8)):
    zr = [r for r in rows if sel(r[7])]
    if not zr: continue
    v = collections.Counter(r[6] for r in zr); it = collections.Counter(r[5] for r in zr)
    pct = lambda c: ', '.join('%s %.1f%%' % (k, 100.0 * n / len(zr)) for k, n in c.most_common(5))
    print('\n%s: %d levels\n  VDL class      : %s\n  interpretation : %s' % (name, len(zr), pct(v), pct(it)))
