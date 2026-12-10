// Synthetic well with known answers (the Demo button): every planted cause, and the
// Bond Index against the true references used to build it (A_fp 52 mV, A_gb 3.4 mV).
//   node validation/demo_check.js
const {chromium}=require('playwright'); const path=require('path');
const page='file://'+path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html');
(async()=>{
  const b=await chromium.launch(); const pg=await b.newPage();
  const errs=[]; pg.on('console',m=>{ if(m.type()==='error') errs.push(m.text()); }); pg.on('pageerror',e=>errs.push(e.message));
  await pg.goto(page); await pg.waitForTimeout(800);
  await pg.evaluate(()=>XT.loadDemo()); await pg.waitForTimeout(3500);
  const r=await pg.evaluate(()=>{
    const t=d=>Math.max(0,Math.min(1,Math.log(52/Math.max(d.cbl,1e-3))/Math.log(52/3.4)));
    const e=allData.map(d=>Math.abs(d.bondIndex-t(d))).sort((a,b)=>a-b);
    return {summary:XT.summaryLine(), Afp:XT.res.Afp, Agb:XT.res.Agb, CAL:[CAL.freePipe,CAL.bonded,CAL.source],
      biMean:e.reduce((s,v)=>s+v,0)/e.length, biP95:e[Math.floor(0.95*e.length)],
      v:XT.res.validation.map(v=>({from:v.from,to:v.to,truth:v.keys.join('/'),hit:v.hit,n:v.n,pct:v.pct,agree:v.agree}))};
  });
  let hit=0,n=0;
  for(const v of r.v){ hit+=v.hit; n+=v.n; console.log(`${v.from}-${v.to} m  ${v.truth.padEnd(22)} ${String(v.hit).padStart(4)}/${String(v.n).padEnd(4)} ${v.pct.toFixed(1).padStart(5)}%   runs agreeing ${v.agree.toFixed(0)}%`); }
  console.log(`overall ${(hit/n*100).toFixed(1)}% of ${n} depths · min interval ${Math.min(...r.v.map(v=>v.pct)).toFixed(1)}%`);
  console.log(`A_fp measured ${r.Afp.toFixed(2)} mV (true 52) · A_gb measured ${r.Agb.toFixed(2)} mV (true 3.4) · BI references ${r.CAL[0]} / ${r.CAL[1]} mV (${r.CAL[2]})`);
  console.log(`Bond Index vs truth: mean |error| ${r.biMean.toFixed(3)}, p95 ${r.biP95.toFixed(3)}`);
  console.log(r.summary); console.log('console errors', errs.length);
  await b.close();
})();
