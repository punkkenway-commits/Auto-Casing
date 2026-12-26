// What must and must not carry from one file to the next, attenuation units, casing changes,
// thin zones, comparison files and multi-frame DLIS. All wells here are synthetic; a DLIS file
// and the LAS of the same log can be given to compare the two readers on real data.
// Usage: node validation/load_state_check.js [log.dlis log.las]      (WS_HTML=page to test another copy)
const {chromium}=require('playwright'); const fs=require('fs'), path=require('path');
const html=process.env.WS_HTML||path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html'); const real=process.argv.slice(2);
let seed=7; const rnd=()=>{ seed=(seed*16807)%2147483647; return seed/2147483647; }, nz=s=>(rnd()+rnd()+rnd()-1.5)*s;
const las=(well,curves,rows,params=[])=>['~V',' VERS. 2.0 :',' WRAP. NO :','~W',' NULL. -999.25 :',' WELL. '+well+' : WELL','~P',...params,'~C',...curves.map(c=>' '+c+' :'),'~A',...rows.map(r=>r.map(v=>v.toFixed(4)).join(' '))].join('\n');
const mk=(n,f,z0=1000,st=0.1524)=>Array.from({length:n},(_,i)=>{ const z=z0+i*st; return [z,...f(z,i)]; });
const F={
  A:las('ALPHA-1',['DEPT.M','CBL.MV','GR.GAPI'],mk(2000,z=>[z<1100?62+nz(1):4+nz(.6),60+nz(9)]),[' CSGOD.IN 7 : casing OD']),
  Awave:las('ALPHA-1',['DEPT.M',...Array.from({length:64},(_,k)=>'VDL['+k+'].MV')],mk(2000,z=>Array.from({length:64},(_,k)=>k<16?0:(z<1100?60:5)*Math.sin(k/1.6)*Math.exp(-(k-16)/20)))),
  B:las('BETA-2',['DEPT.M','CBL.MV','GR.GAPI'],mk(2000,z=>[z<1080?51+nz(1):3+nz(.5),50+nz(9)],1000),[' CSGOD.IN 9.625 : casing OD']),
  open:las('ALPHA-1',['DEPT.M','GR.GAPI','RHOB.G/C3','DT.US/F'],mk(400,()=>[60,2.5,70])),
  thin:las('LONG-3',['DEPT.M','CBL.MV'],mk(16400,z=>[z<800?62+nz(1):(z>1900&&z<1909)?44+nz(1):4+nz(.5)],500),[' CSGOD.IN 7 : casing OD'])};
const att=mk(1500,z=>[z<1060?1.2+nz(.3):z<1140?5+nz(.8):11+nz(.8)]);
F.dbft=las('SBT-4',['DEPT.M','ATAV.DB/FT'],att); F.dbm=las('SBT-4',['DEPT.M','ATAV.DB/M'],att.map(r=>[r[0],r[1]*3.28084]));
F.csv='DEPTH,CBL\nM,MV\n'+mk(800,z=>[z<1060?50+nz(1):4+nz(.5)]).map(r=>r.map(v=>v.toFixed(3)).join(',')).join('\n');
let bad=0; const ok=(n,c,d)=>{ if(!c) bad++; console.log((c?'ok    ':'WRONG ')+n+'  '+(d||'')); };
(async()=>{ const b=await chromium.launch(); const errs=[];
  const page=async()=>{ const p=await b.newPage({viewport:{width:1500,height:950}}); p.on('pageerror',e=>errs.push(e.message.slice(0,160))); p.on('console',m=>{ if(m.type()==='error') errs.push(m.text().slice(0,160)); }); p.on('dialog',d=>{ p.said=d.message(); d.dismiss(); }); await p.goto('file://'+html); await p.waitForTimeout(300); return p; };
  const put=(p,sel,name,text)=>p.setInputFiles(sel,{name,mimeType:'text/plain',buffer:Buffer.from(text)});
  const open=async(p,name,text)=>{ await p.evaluate(()=>{ window.__p=lastParsed; const n=document.getElementById('loadNotice'); if(n) n.remove(); }); if(text) await put(p,'#fi',name,text); else await p.setInputFiles('#fi',name);
    await p.waitForFunction(()=>(lastParsed&&lastParsed!==window.__p&&window.RS&&RS.res)||document.getElementById('loadNotice'),null,{timeout:60000}).catch(()=>0); await p.waitForTimeout(500); return cal(p); };
  const cal=p=>p.evaluate(()=>({file:fileName,n:allData.length,free:CAL.freePipe,b100:CAL.bonded,src:CAL.source,locked:CAL.locked,od:CAL.casingOD,wave:allData.filter(d=>d.waveform).length}));
  const set=(p,v)=>p.evaluate(v=>{ APP.fillCalibration(); for(const k in v) document.getElementById(k).value=v[k]; APP.applyCalibration(); },v);
  const same=(x,y)=>x.free===y.free&&x.b100===y.b100&&x.src===y.src, sh=c=>c.free+' / '+c.b100+' mV ('+c.src+')';
  const jobs=[
  async()=>{ const p=await page(), q=await page(); const alone=await open(q,'b.las',F.B); await open(p,'a.las',F.A); await set(p,{calFree:'70',calBond:'9'}); const typed=await cal(p), after=await open(p,'b.las',F.B);
    ok('typed calibration is used for its well',typed.free===70&&typed.b100===9,sh(typed)); ok('typed calibration does not reach the next well',same(alone,after),'next well '+sh(after)+', opened alone '+sh(alone)); },
  async()=>{ const p=await page(); await open(p,'a.las',F.A); await set(p,{calFree:'70',calBond:'9'}); const w=await open(p,'a_vdl.las',F.Awave);
    ok('waveform file of the same well keeps the typed calibration',w.free===70&&w.b100===9&&w.locked&&w.wave>1900,sh(w)+', '+w.wave+' waveforms');
    const o=await open(p,'a_open.las',F.open); ok('a refused file leaves the typed calibration alone',o.free===70&&o.b100===9&&o.locked&&o.n===2000,sh(o)); },
  async()=>{ const p=await page(); const a=await open(p,'a.las',F.A); await set(p,{calOD:'5.5',calWt:'17'}); const c=await cal(p); ok('a new casing recalculates the 100 % amplitude',c.od===5.5&&c.b100<a.b100&&c.src!=='manual','7 in '+sh(a)+' → 5.5 in 17 lb/ft '+sh(c));
    const r=c.b100/c.free; ok('light casing is not given a high 100 % amplitude',r<0.02,'A_100% / A_free = '+(100*r).toFixed(1)+' %');
    await set(p,{calFree:'70',calBond:'9'}); await set(p,{calWt:'20'}); const k=await cal(p); ok('typed references stay when only the weight changes',k.free===70&&k.b100===9,sh(k)); },
  async()=>{ const p=await page(), q=await page(); const bi=x=>x.evaluate(()=>allData.map(d=>d.bondIndex)); await open(p,'sbt_ft.las',F.dbft); await open(q,'sbt_m.las',F.dbm); const u=await bi(p), v=await bi(q); const d=Math.max(...u.map((x,i)=>Math.abs(x-v[i]))); ok('attenuation in dB/m grades as in dB/ft',u.length===v.length&&d<0.01,'largest Bond Index difference '+d.toFixed(4)); },
  async()=>{ const p=await page(); await open(p,'long.las',F.thin); const z=await p.evaluate(()=>RS.res.zones.map(q=>[+q.from.toFixed(1),+q.to.toFixed(1),q.cls])); const t=z.find(q=>q[0]>1890&&q[1]<1920);
    ok('a 9 m weak zone in a 2,500 m log stays in the report',!!t&&/^(P|PA|F|M)$/.test(t[2]),JSON.stringify(t||z)); ok('neighbouring zones never share a grade',z.every((q,i)=>!i||q[2]!==z[i-1][2]),z.length+' zones'); },
  async()=>{ const p=await page(); await open(p,'a.las',F.A); const s=()=>p.evaluate(()=>JSON.stringify([CAL.freePipe,CAL.bonded,CAL.source,allData.length,allData[1500].bondIndex,fileName])); const s0=await s(); const r=[];
    for(const [n,t] of [['c.csv',F.csv],['b.las',F.B]]){ p.said=null; await put(p,'#fiCompare',n,t); await p.waitForTimeout(1200); r.push(n+': '+(p.said||'read')); } ok('comparison takes LAS and CSV and leaves the open well as it was',!r.some(x=>/error|No CBL/.test(x))&&s0===await s(),r.join(', ')); },
  async()=>{ const p=await page(); const r=await p.evaluate(()=>{ // a DLIS as the decoder hands it over: an acquisition frame, the CBL frame (index in 0.1 in) and a denser VDL frame
      const keep=DLISParser.DLISFile, n=600, out={};
      const frame=(cols,m)=>({decode:()=>{ const data={},strides={}; for(const c of cols){ const st=c.st||1; strides[c.name]=st; const a=new Float64Array(m*st); for(let i=0;i<m;i++) for(let k=0;k<st;k++) a[i*st+k]=c.f(i,k); data[c.name]=a; } return {frameCount:m,channels:cols.map(c=>({name:c.name,units:c.u,longName:c.name})),strides,data}; }});
      const run=fr=>{ DLISParser.DLISFile={fromBuffer:()=>({origin:{wellName:'MOCK'},frames:new Map(fr.map((f,i)=>[i,f]))})}; try{ const x=parseLAS(dlisToLAS(new ArrayBuffer(8))); return {cbl:x.curveMap.cblCurve&&x.curveMap.cblCurve.name,n:x.rawData.length,z:x.rawData.length?+x.rawData[0].depth.toFixed(2):null,w:x.rawData.filter(d=>d.waveform).length,ns:(x.rawData.find(d=>d.waveform)||{waveform:[]}).waveform.length,v:x.rawData.length>300&&x.rawData[100].waveform&&x.rawData[300].waveform?x.rawData[300].waveform[3]-x.rawData[100].waveform[3]:null}; }catch(e){ return {err:e.message}; } finally{ DLISParser.DLISFile=keep; } };
      const Z=i=>1000+i*0.1524, acq=frame([{name:'TIME',u:'ms',f:i=>i},{name:'TDEP',u:'m',f:i=>1000+i*0.02},{name:'CS',u:'ft/h',f:()=>1800},{name:'TENS',u:'lbf',f:()=>2000}],5000);
      const cbl=frame([{name:'TDEP',u:'0.1 in',f:i=>Z(i)/0.00254},{name:'CBL',u:'mV',f:i=>i<200?60:4},{name:'GR',u:'gAPI',f:()=>50}],n);
      const vdl=frame([{name:'TDEP',u:'m',f:i=>1000+i*0.0762},{name:'VDL',u:'mV',st:256,f:(i,k)=>Math.floor(i/2)+k/1000}],2*n);
      const long=frame([{name:'TDEP',u:'m',f:Z},{name:'CBL',u:'mV',f:i=>i<200?60:4},{name:'WF1',u:'mV',st:1000,f:(i,k)=>i+k/1000}],n);
      const packed=frame([{name:'TDEP',u:'m',f:Z},{name:'CBL',u:'mV',f:i=>i<200?60:4},{name:'WF1',u:'mV',st:4096,f:(i,k)=>k},{name:'VDL',u:'mV',st:256,f:(i,k)=>i+k/1000}],n);
      out.frames=run([acq,cbl,vdl]); out.long=run([long]); out.packed=run([packed]); return out; });
    const f=r.frames; ok('DLIS: the CBL frame is chosen and the VDL of another frame joined by depth',f.cbl==='CBL'&&f.n===600&&Math.abs(f.z-1000)<0.01&&f.w>=599&&f.ns===256&&Math.abs(f.v-200)<0.02,JSON.stringify(f));
    ok('DLIS: a single waveform of 1,000 samples is kept',r.long.w===600&&r.long.ns===1000,JSON.stringify(r.long)); ok('DLIS: packed arrays are left out, the VDL beside them is used',r.packed.w===600&&r.packed.ns===256,JSON.stringify(r.packed)); },
  async()=>{ if(real.length<2) return; const p=await page(), q=await page(); const a=await open(p,real[0]), c=await open(q,real[1]); const g=x=>x.evaluate(()=>allData.map(d=>[d.depth,d.cbl,d.gr]).sort((m,n)=>m[0]-n[0])); const u=await g(p), v=await g(q); let d=0; if(u.length===v.length) u.forEach((r,i)=>r.forEach((x,j)=>{ if(x!=null&&v[i][j]!=null) d=Math.max(d,Math.abs(x-v[i][j])); }));
    ok('DLIS and LAS of the same log give the same curves',u.length>0&&u.length===v.length&&d<0.001,u.length+' / '+v.length+' levels, largest difference '+d.toFixed(5)+'; waveform on '+a.wave+' levels from the DLIS, '+c.wave+' from the LAS'); }];
  await Promise.all(jobs.map(j=>j().catch(e=>ok('test stopped',false,e.message.slice(0,200))))); console.log('console errors '+errs.length,errs.slice(0,3)); console.log(bad?bad+' WRONG':'all as expected'); await b.close(); process.exit(bad||errs.length?1:0); })();
