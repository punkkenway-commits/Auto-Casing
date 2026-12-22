"""Score the workstation's CBL answers against a service company's own references.

    python3 -I validation/compare_cbl_bi.py strip in.las blind.las BI,BILI,GOBO
    python3 -I validation/compare_cbl_bi.py score ref.las app.json A_free MSA [--curve CBL] [--bi BI]

strip : copy a LAS without the named curves, so that the app never sees the answers.
score : app.json is written by run_app.js. The reference Bond Index is the file's own BI curve
        (--bi) or, without one, log(A_free/A)/log(A_free/MSA) with the values printed on the log.
"""
import json, sys
import numpy as np


def read(path):
    names, rows, sec = [], [], ''
    with open(path, encoding='latin-1') as f:
        for line in f:
            if line.startswith('~'):
                sec = line[1].upper()
            elif line.startswith('#') or not line.strip():
                continue
            elif sec == 'C':
                names.append(line.split('.')[0].strip())
            elif sec == 'A':
                rows.append(line.split())
    a = np.array(rows, float)
    a[a <= -999] = np.nan
    return names, a


def strip(src, dst, drop):
    drop, names, sec, keep = set(drop.split(',')), [], '', None
    with open(src, encoding='latin-1') as f, open(dst, 'w', encoding='latin-1') as g:
        for line in f:
            if line.startswith('~'):
                sec = line[1].upper()
            elif not line.startswith('#') and line.strip():
                if sec == 'C':
                    names.append(line.split('.')[0].strip())
                    if names[-1] in drop:
                        continue
                elif sec == 'A':
                    keep = keep or [i for i, m in enumerate(names) if m not in drop]
                    v = line.split()
                    line = ' '.join(v[i] for i in keep) + '\n'
            g.write(line)


def score(ref, app, afree, msa, curve, bi):
    names, a = read(ref)
    app = json.load(open(app))
    depth, amp = a[:, 0], np.abs(a[:, names.index(curve)])
    if bi:
        r = a[:, names.index(bi)].copy()
        r[(r < 0) | (r > 1)] = np.nan
    else:
        r = np.clip(np.log(afree / np.maximum(amp, 1e-6)) / np.log(afree / msa), 0, 1)
    z = np.array([x[0] for x in app['rows']]) / 0.3048
    b = np.array([np.nan if x[2] is None else x[2] for x in app['rows']], float)
    k = np.clip(np.searchsorted(depth, z - 0.25), 0, len(depth) - 1)
    ok = (np.abs(depth[k] - z) < 0.05) & np.isfinite(r[k]) & np.isfinite(b)
    r, b = r[k][ok], b[ok]
    cal, toc = app['CAL'], app['tocCBL']
    print(f"levels {ok.sum()}  A_free {cal['freePipe']} (company {afree:g})  A_100% {cal['bonded']} (company MSA {msa:g})")
    print(f"Bond Index: mean |diff| {np.mean(np.abs(r - b)):.3f}  p95 {np.percentile(np.abs(r - b), 95):.3f}  r {np.corrcoef(r, b)[0, 1]:.4f}")
    print(f"good bond (BI >= 0.8), same call on {100 * np.mean((r >= .8) == (b >= .8)):.1f} % of levels")
    print('top of cement (CBL):', 'none' if toc is None else f'{toc / 0.3048:.0f} ft')


if __name__ == '__main__':
    args = sys.argv[1:]
    if len(args) == 4 and args[0] == 'strip':
        strip(*args[1:])
    elif len(args) >= 5 and args[0] == 'score':
        opt = lambda k, d: args[args.index(k) + 1] if k in args else d
        score(args[1], args[2], float(args[3]), float(args[4]), opt('--curve', 'CBL'), opt('--bi', None))
    else:
        sys.exit(__doc__)
