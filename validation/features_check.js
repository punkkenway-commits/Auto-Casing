// Cement job, pressure pass and 5-ft receiver, checked against known answers.
//   node validation/features_check.js [f16b_ibc_cbl.las]
// 1. Synthetic well: the 10.5 ppg lead with and without the cement job entered.
// 2. Synthetic pressure pass written to LAS and CSV files and loaded through the button:
//    logged 0.6 m deep with 4 % more gain; one micro-annulus closes, one partly, one not.
// 3. 5-ft receiver vote on the synthetic well (fast formation and eccentering must side
//    with the image, micro-annulus and light cement with the CBL).
// 4. With the FORGE 16B LAS: a pressure pass built from the real log (1.2 ft deeper, gain
//    0.95, the micro-annulus closed between 2,000 and 2,600 ft only) and the 5-ft vote.
const {chromium}=require('playwright'); const fs=require('fs'), os=require('os'), path=require('path');
const page='file://'+path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html');
const forge=process.argv[2]; const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'cew-'));
(async()=>{
  const b=await chromium.launch(); const pg=await b.newPage();
  const errs=[]; pg.on('console',m=>{ if(m.type()==='error') errs.push(m.text()); }); pg.on('pageerror',e=>errs.push(e.message));
  await pg.goto(page); await pg.waitForTimeout(800);
  await pg.evaluate(()=>XT.loadDemo()); await pg.waitForTimeout(3500);
  const lead=()=>pg.evaluate(()=>{ const v=XT.res.validation.filter(x=>x.to<=2550&&x.keys.includes('BONDED')); const n=v.reduce((s,x)=>s+x.n,0), h=v.reduce((s,x)=>s+x.hit,0);
    let hit=0,N=0; XT.res.validation.forEach(x=>{hit+=x.hit;N+=x.n;}); return {lead:h/n*100, all:hit/N*100}; });
  const a=await lead();
  const job=await pg.evaluate(()=>XT.res.job.map(j=>`${j.name}: ${(j.rho*8.345).toFixed(1)} ppg, expected ${j.zExp.toFixed(2)} MRayl, threshold ${j.thr.toFixed(2)}, image reads ${j.zMeas.toFixed(2)} (${j.ratio.toFixed(2)}x) — ${j.verdict}`));
  await pg.evaluate(()=>{ XT.job=[]; XT.run(); }); const c=await lead();
  console.log('1. Cement job (synthetic well, 10.5 ppg lead above 2,550 m)');
  job.forEach(l=>console.log('   '+l));
  console.log(`   bonded lead levels found as bonded: ${a.lead.toFixed(1)} % with the job, ${c.lead.toFixed(1)} % without · all planted causes ${a.all.toFixed(1)} % / ${c.all.toFixed(1)} %`);
  // 2 ─ pressure pass files
  await pg.evaluate(()=>XT.loadDemo()); await pg.waitForTimeout(3500);
  const las=await pg.evaluate(()=>{ let t=null; const o=XT.setPress; XT.setPress=function(x){ t=x; }; XT.loadDemoPress(); XT.setPress=o; return t; });
  fs.writeFileSync(path.join(tmp,'press.las'),las);
  const L=las.split('\n'), i0=L.indexOf('~A');
  fs.writeFileSync(path.join(tmp,'press.csv'),'DEPTH,GR,CCL,CBL\nm,gAPI,V,mV\n'+L.slice(i0+1).filter(Boolean).map(l=>l.trim().split(/\s+/).join(',')).join('\n')+'\n');
  console.log('2. Pressure pass (synthetic, planted: closes / partly / does not close)');
  for(const f of ['press.las','press.csv']){
    await pg.evaluate(()=>{ XT.pressTruth=XT.demoPress.map(t=>Object.assign({},t)); });
    await pg.setInputFiles('#fiPress',path.join(tmp,f)); await pg.waitForTimeout(1500);
    const r=await pg.evaluate(()=>{ const P=XT.res.press; return `shift ${P.shift.toFixed(3)} m on ${P.curve} (true -0.600, r ${P.corr.toFixed(3)}) · gain ${P.gain.toFixed(3)} (true 1.040) · `+
      P.validation.map(v=>`${v.from}-${v.to} m expected ${v.expect}, found ${v.found} ${v.ok?'OK':'WRONG'}`).join(' · '); });
    console.log(`   ${f}: ${r}`);
  }
  // 3 ─ 5-ft vote
  const v=await pg.evaluate(()=>{ const R=XT.res; return R.intervals.filter(x=>x.v5&&XT.F[x.code].agree===false).map(x=>`${XT.F[x.code].key} ${x.from.toFixed(0)}-${x.to.toFixed(0)} m: sides with ${x.v5.cbl>=0.5?'CBL '+Math.round(x.v5.cbl*100):'image '+Math.round((1-x.v5.cbl)*100)} % of ${x.v5.n}`).concat(['window: '+R.five.src+', 5-ft/3-ft dB scale '+R.five.k5.toFixed(2)]); });
  console.log('3. 5-ft receiver (synthetic well)'); v.forEach(l=>console.log('   '+l));
  // 4 ─ FORGE 16B
  if(forge){
    await pg.setInputFiles('#fi',path.resolve(forge));
    await pg.waitForFunction(()=>typeof allData!=='undefined'&&allData.length>9000&&XT.res&&XT.res.available,null,{timeout:180000}); await pg.waitForTimeout(1500);
    const f5=await pg.evaluate(()=>XT.res.five?(XT.res.five.reason||('sides with the CBL on '+XT.res.five.cblPct.toFixed(1)+' %')):'none');
    const txt=await pg.evaluate(()=>{ const out=['~VERSION INFORMATION','VERS. 2.0 :','WRAP. NO :','~WELL INFORMATION','NULL. -999.25 :','~CURVE INFORMATION','DEPT.FT : depth','GR.GAPI : gamma ray','CBL.MV : CBL under pressure','~A'];
      let seed=7; const rnd=()=>{ seed=(seed*16807)%2147483647; return seed/2147483647; };
      for(const d of allData){ const ft=d.depth/0.3048; let A=d.cbl;
        if(ft>=2000&&ft<2600&&d.xtFind===XT.FI.MICRO&&d.xtPred) A=d.xtPred*(1+0.1*(rnd()-0.5));
        out.push([(ft+1.2).toFixed(2),(d.gr!=null?d.gr+2*(rnd()-0.5):-999.25).toFixed(2),(A*0.95).toFixed(3)].join(' ')); }
      return out.join('\n')+'\n'; });
    fs.writeFileSync(path.join(tmp,'forge_press.las'),txt);
    await pg.setInputFiles('#fiPress',path.join(tmp,'forge_press.las')); await pg.waitForTimeout(2500);
    const r=await pg.evaluate(()=>{ const R=XT.res, P=R.press;
      const secs=R.pp.flatMap(p=>(p.runs||[Object.assign({from:p.from,to:p.to},p.press)]).map(x=>`${(x.from/0.3048).toFixed(0)}-${(x.to/0.3048).toFixed(0)} ft ${x.verdict}`));
      return {head:`shift ${(P.shift/0.3048).toFixed(2)} ft on ${P.curve} (true -1.20, r ${P.corr.toFixed(3)}) · gain ${P.gain.toFixed(3)} (true 0.950, ${P.gainSrc})`, secs}; });
    console.log('4. FORGE 16B (real log, pressure pass built from it)');
    console.log('   '+r.head); console.log('   sections: '+r.secs.join(' · '));
    console.log('   5-ft receiver: '+f5);
  }
  console.log('console errors', errs.length, errs.slice(0,3));
  await b.close(); fs.rmSync(tmp,{recursive:true,force:true});
})();
