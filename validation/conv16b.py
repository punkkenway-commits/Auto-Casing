# DLIS (SLB IBC + ASLT CBL/VDL) -> LAS for the workstation (raw measurements only) + reference CSV (SLB answers)
import numpy as np, dlisio, sys
from dlisio import dlis
dlisio.common.set_encodings(['latin1'])
src,out_las,out_ref=sys.argv[1:4]
f,*_=dlis.load(src); fr={x.name:x for x in f.frames}
cache={}
def ch(frname,name):
    k=(frname,name)
    if k not in cache: cache[k]=[c for c in fr[frname].channels if c.name==name][0].curves().astype(float)
    return cache[k]
dep=ch('60B','TDEP')/120.0
o=np.argsort(dep); dep=dep[o]
def g(n,frname='60B'):
    v=ch(frname,n)
    if frname=='60B': v=v[o]
    else:
        d30=ch('30B','TDEP')/120.0; idx=np.searchsorted(np.sort(d30),dep); o30=np.argsort(d30)
        idx=np.clip(idx,0,len(d30)-1); v=v[o30][idx]
    v=v.copy(); v[v<=-999]=np.nan; return v
cols=[('DEPT','F',dep),('GR','GAPI',g('GR_EDTC')),('CCL','IN',g('CCLU')),('TT','US',g('TT')),('CBL','MV',g('CBL')),('ECCE','IN',g('ECCE'))]
vdl=g('VDL','30B'); aibk=g('AIBK')
names=[c[0] for c in cols]+[f'VDL[{k}]' for k in range(vdl.shape[1])]+[f'AIBK[{k}]' for k in range(aibk.shape[1])]
units=[c[1] for c in cols]+['']*vdl.shape[1]+['MRAY']*aibk.shape[1]
M=np.column_stack([c[2] for c in cols]+[vdl,aibk])
keep=np.isfinite(M[:,4])          # rows with a CBL reading
M=M[keep]
with open(out_las,'w') as w:
    w.write('~VERSION INFORMATION\nVERS. 2.0 : CWLS LOG ASCII STANDARD - VERSION 2.0\nWRAP. NO : ONE LINE PER DEPTH STEP\n')
    w.write('~WELL INFORMATION\n')
    w.write(f'STRT.F {M[0,0]:.2f} : START DEPTH\nSTOP.F {M[-1,0]:.2f} : STOP DEPTH\nSTEP.F 0.50 : STEP\nNULL. -999.25 : NULL VALUE\n')
    w.write('COMP. University of Utah : COMPANY\nWELL. FORGE 16B(78)-32 : WELL\nSRVC. Schlumberger : SERVICE COMPANY\nDATE. 08-May-2023 : LOG DATE\n')
    w.write('~PARAMETER INFORMATION\nCSGO.IN 11.750 : CASING OUTSIDE DIAMETER\nCSGW.LB/FT 65 : CASING WEIGHT\nDFT. Fresh Water : FLUID IN CASING\n')
    w.write('~CURVE INFORMATION\n')
    for n,u in zip(names,units): w.write(f'{n}.{u} : {n}\n')
    w.write('# Source: Utah FORGE 16B(78)-32 IBC-CBL main pass (DOE GDR submission 1531), converted from DLIS. VDL resampled to the 0.5 ft grid.\n~A\n')
    for r in M:
        w.write(' '.join('-999.25' if not np.isfinite(x) else (f'{x:.2f}' if i<6 else (f'{x:.0f}' if i<6+vdl.shape[1] else f'{x:.3f}')) for i,x in enumerate(r))+'\n')
# reference
ref={'DEPT':dep,'SLB_BI':g('BI'),'SLB_CBLF':g('CBLF'),'SLB_RCBL':g('RCBL'),'SLB_USLGCR':g('USLGCR'),'SLB_USLGLR':g('USLGLR'),'SLB_USBI':g('USBI'),'SLB_USGI':g('USGI'),
     'SLB_MDR':g('MDR'),'SLB_CEMR':g('CEMR'),'SLB_GASR':g('GASR'),'SLB_UHCF':g('U-USIT_UHCF'),'SLB_UHCW':g('U-USIT_UHCW'),'SLB_CZMD':g('CZMD'),'SLB_UFAI':g('U-USIT_UFAI'),
     'SLB_DCBL':g('DCBL','30B'),'SLB_DBI':g('DBI','30B'),'SLB_AIAV':g('AIAV'),'SLB_ECCE':g('ECCE')}
import csv
uslg=g('U-USIT_USLG'); uhck=g('U-USIT_UHCK'); uprs=g('U-USIT_UPRS'); uprl=g('U-USIT_UPRL'); uprg=g('U-USIT_UPRG'); mdi=g('AI_MICRO_DEBONDING_IMAGE')
np.savez_compressed(out_ref,**ref,USLG=uslg,UHCK=uhck,UPRS=uprs,UPRL=uprl,UPRG=uprg,MDI=mdi,AIBK=aibk)
print('las rows',len(M),'cols',M.shape[1])
