// The VDL reader against an independent answer, on public wells.
//   node validation/vdl_check.js <log.las> [more files of the same well ...]
// Opens the files in the page and prints, by Bond Index band, how the VDL was read, and what the
// ultrasonic image shows behind each reading when the well has one.
const {chromium}=require('playwright'); const path=require('path'); const files=process.argv.slice(2);
(async()=>{
  const b=await chromium.launch(), pg=await b.newPage(), err=[]; pg.on('pageerror',e=>err.push(e.message));
  await pg.goto('file://'+path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html'));
  for(const f of files){
    await pg.evaluate(()=>{ window.__p=lastParsed; const n=document.getElementById('loadNotice'); if(n) n.remove(); });
    await pg.setInputFiles('#fi',path.resolve(f));
    await pg.waitForFunction(()=>(lastParsed&&lastParsed!==window.__p)||document.getElementById('loadNotice'),null,{timeout:120000}); await pg.waitForTimeout(1000);
  }
  console.log(await pg.evaluate(()=>{
    const I=allData.vdlInfo; if(!I) return 'no VDL read';
    const out=[`${I.rows} levels · casing arrival at sample ${I.e0} · casing window ${I.c0}–${I.c1} · formation window ${I.f0}–${I.f1}`], K=['GOOD','CASING_ONLY','PARTIAL','BOTH','FREE_PIPE'];
    for(const [lo,hi] of [[0,.2],[.2,.5],[.5,.8],[.8,1.01]]){ const D=allData.filter(d=>d.vdlClass&&d.bondIndex>=lo&&d.bondIndex<hi); if(D.length<50) continue;
      out.push(`BI ${lo}–${Math.min(1,hi)}  n ${D.length}  `+K.map(k=>[k,D.filter(d=>d.vdlClass===k)]).filter(q=>q[1].length).map(([k,L])=>{ const c=L.filter(d=>d.xtCov!=null); const p=f=>Math.round(100*c.filter(f).length/c.length);
        return `${k} ${(100*L.length/D.length).toFixed(0)}%`+(c.length>=50?` (image cement: under 30 % of the ring ${p(d=>d.xtCov<.3)}%, 30–80 % ${p(d=>d.xtCov>=.3&&d.xtCov<.8)}%, over 80 % ${p(d=>d.xtCov>=.8)}%)`:''); }).join(' · ')); }
    return out.join('\n');
  }));
  console.log('errors',err.length); await b.close();
})();
