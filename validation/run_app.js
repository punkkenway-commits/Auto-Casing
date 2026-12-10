// Load a log file into the workstation headless and dump what the engine computed.
//   node validation/run_app.js <file.las|.csv|.xml|.xlsx> <out.json> [setup-js]
// setup-js (optional) is evaluated in the page after loading, e.g.
//   "XT.P.agbMode='enter';XT.P.agb=6.6;XT.run();"
const {chromium}=require('playwright'); const fs=require('fs'); const path=require('path');
const [file,out,setup]=process.argv.slice(2);
if(!file||!out){ console.error('usage: node run_app.js <log file> <out.json> [setup-js]'); process.exit(2); }
const page='file://'+path.resolve(__dirname,'..','Cement_Evaluation_Workstation.html');
(async()=>{
  const b=await chromium.launch(); const pg=await b.newPage({viewport:{width:1600,height:950}});
  const errs=[]; pg.on('console',m=>{ if(m.type()==='error') errs.push(m.text()); }); pg.on('pageerror',e=>errs.push('PAGEERR '+e.message));
  await pg.goto(page); await pg.waitForTimeout(800);
  const t0=Date.now();
  await pg.setInputFiles('#fi', path.resolve(file));
  await pg.waitForFunction(()=>typeof allData!=='undefined'&&allData.length>0&&XT.res, null, {timeout:180000});
  await pg.waitForTimeout(1500);
  if(setup){ await pg.evaluate(setup); await pg.waitForTimeout(1000); }
  const r=await pg.evaluate(()=>{
    const R=XT.res||{}, s={};
    ['available','reason','src','hasUS','Afp','Agb','afpSrc','agbSrc','afpMeas','agbMeas','agbRejected','chartFree','nFree','nBond','zFluid','zFluidMeasured','ttRef',
     'n','nImg','bothPct','sameAllPct','meanAgree','ppLen','passLen','medR','medRf','medRc','calWarn','wideMicro','fluidPct','tocImg'].forEach(k=>s[k]=R[k]);
    s.CAL={freePipe:CAL.freePipe,bonded:CAL.bonded,source:CAL.source,casingOD:CAL.casingOD,notes:CAL.notes};
    s.tocCBL=tocResult?tocResult.tocDepth:null;
    s.lenBy={}; (R.lenBy||[]).forEach((v,i)=>{ if(v>0) s.lenBy[XT.F[i].key]=v; });
    // depth (m), CBL, BI, coverage, predicted, ratio, finding, runs agreeing (of 27)
    s.cols=['depth_m','cbl','bi','cov','pred','ratio','find','agree','ma_runs','db5','vote5','thr','press'];
    s.rows=allData.map(d=>[d.depth,d.cbl,d.bondIndex,d.xtCov,d.xtPred,d.xtRatio,d.xtFind==null?null:XT.F[d.xtFind].key,d.xtAgree,
      d.xtMaN,d.xt5db,d.xt5vote,d.xtThr,d.xtPress]);
    s.five=R.five||null; s.job=R.job||[]; s.press=R.press||null;
    s.pp=(R.pp||[]).map(p=>({from:p.from,to:p.to,len:p.len,v5:p.v5||null,maN:p.maN,press:p.press||null}));
    return s;
  });
  r.errors=errs; r.seconds=(Date.now()-t0)/1000;
  fs.writeFileSync(out, JSON.stringify(r));
  console.log(`${r.rows.length} depths in ${r.seconds.toFixed(1)} s, console errors: ${errs.length}`);
  await b.close();
})();
