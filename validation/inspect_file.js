// Load any log file through the Open button and print what the workstation made of it:
// curve mapping, calibration notes, top of cement, and the cross-check findings by depth.
//   node validation/inspect_file.js <file.las|.dlis|.csv|.xml|.xlsx> [bin size in m, default 20]
//        [--casing=OD,weight]  pick the casing in the dialog the workstation shows when the file has none
//        [--cal=Afree,A100]    type the service company's amplitudes in Properties (locks the calibration)
//   WS_HTML=<path> runs another copy of the workstation (e.g. an older version, to compare).
const {chromium}=require('playwright'); const path=require('path');
const args=process.argv.slice(2), opt=k=>{ const a=args.find(x=>x.startsWith('--'+k+'=')); return a?a.split('=')[1].split(',').map(Number):null; };
const [file,binArg]=args.filter(a=>!a.startsWith('--'));
const casing=opt('casing'), cal=opt('cal');
if(!file){ console.error('usage: node inspect_file.js <log file> [bin m]'); process.exit(2); }
(async()=>{ const b=await chromium.launch(); const pg=await b.newPage(); const errs=[];
  pg.on('console',m=>{ if(m.type()==='error') errs.push(m.text().slice(0,200)); }); pg.on('pageerror',e=>errs.push(e.message.slice(0,200)));
  await pg.goto('file://'+path.resolve(process.env.WS_HTML||path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html'))); await pg.waitForTimeout(700);
  await pg.setInputFiles('#fi', path.resolve(file));
  await pg.waitForFunction(()=>(allData.length>0&&window.XT&&XT.res!==undefined)||document.getElementById('loadNotice'),null,{timeout:180000}); await pg.waitForTimeout(1500);
  if(casing){ if(await pg.$('#loadNotice button[data-od]')){ if(casing[1]) await pg.fill('#cpWt',String(casing[1])); await pg.click('#loadNotice button[data-od="'+casing[0]+'"]'); await pg.waitForTimeout(1500); }
              else console.log('(no casing dialog: the file names its casing)'); }
  if(cal){ await pg.evaluate(([f,b])=>{ const d=document.getElementById('loadNotice'); if(d) d.remove(); document.getElementById('calFree').value=f; document.getElementById('calBond').value=b; APP.applyCalibration(); },cal); await pg.waitForTimeout(1500); }
  const r=await pg.evaluate((step)=>{
    const dlg=document.getElementById('loadNotice'); if(dlg&&!allData.length) return {notLoaded:dlg.innerText.replace(/\s+/g,' ')};
    const D=allData, cm=curveMapping||{}, R=XT.res||{};
    const med=a=>{ a=a.filter(v=>v!=null&&isFinite(v)).sort((x,y)=>x-y); return a.length?a[a.length>>1]:null; };
    const bins=[]; const z0=Math.floor(D[0].depth/step)*step;
    for(let a=z0;a<D[D.length-1].depth;a+=step){ const L=D.filter(d=>d.depth>=a&&d.depth<a+step); if(!L.length) continue;
      const c={}; L.forEach(d=>{ const k=d.xtFind!=null?XT.F[d.xtFind].key:d.interpretation; c[k]=(c[k]||0)+1; });
      bins.push([a, med(L.map(d=>d.cbl)), med(L.map(d=>d.xtPred)), med(L.map(d=>d.bondIndex)), Object.entries(c).sort((x,y)=>y[1]-x[1]).slice(0,4).map(e=>e[0]+':'+e[1]).join(' ')]); }
    return {levels:D.length, vendor:detectedVendor, cbl:cm.cblCurve&&cm.cblCurve.name, kind:cm.cblKind, sectors:cm.secSourceName||null, gr:lastParsed.grName,
      casing:CAL.casingOD, freePipe:CAL.freePipe, bonded:CAL.bonded, calSource:CAL.source, notes:CAL.notes.concat(parseNotes),
      tubing:lastParsed.tubing?{eot:+lastParsed.tubing.eot.toFixed(2), cut:+lastParsed.tubing.cut.toFixed(2)}:null,
      flags:(typeof ANALYSIS_FLAGS!=='undefined'?ANALYSIS_FLAGS:[]).map(f=>f.text), openDialog:(document.getElementById('loadNotice')||{}).innerText?document.getElementById('loadNotice').innerText.split('\n')[0]:null,
      toc:tocResult&&(tocResult.tocDepth!=null?tocResult.tocDepth.toFixed(1)+' m ('+tocResult.confidence+'%)':tocResult.reason),
      crossCheck:R.available?R.src+': '+XT.summaryLine()+' · A_fp '+R.Afp.toFixed(1)+' mV ('+R.afpSrc+')':R.reason, bins};
  }, +binArg||20);
  if(r.notLoaded){ console.log('Not loaded: '+r.notLoaded); }
  else {
    const {bins,...head}=r; console.log(JSON.stringify(head,null,1));
    console.log('\ndepth   CBL     pred    BI    findings');
    bins.forEach(x=>console.log(String(x[0]).padEnd(7), (x[1]==null?'-':x[1].toFixed(1)).padStart(6), (x[2]==null?'-':x[2].toFixed(1)).padStart(7), (x[3]==null?'-':x[3].toFixed(2)).padStart(5), ' '+x[4]));
  }
  console.log('\nconsole errors: '+errs.length+(errs.length?' '+errs.slice(0,3).join(' | '):''));
  await b.close(); })();
