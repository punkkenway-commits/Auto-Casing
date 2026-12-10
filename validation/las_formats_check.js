// LAS dialects through the same path as the Open button: LAS 1.2 / 2.0 / 3.0, wrapped,
// tab / comma / decimal-comma data, CRLF, UTF-16 and Windows code pages, descending depth,
// other NULL values, and CBL mnemonics from several vendors. An open-hole file with no
// CBL curve must be refused (with a dialog), never read with RHOB as the amplitude.
// Usage: node validation/las_formats_check.js
const {chromium}=require('playwright');
const N=300, rows=[]; for(let i=0;i<N;i++){ const z=1500+i*0.1524; rows.push([z, 40+20*Math.sin(i/9), 250+Math.random(), i<100?55-Math.random():3+Math.random()]); }
const hdr=(o={})=>[ '~VERSION INFORMATION', ' VERS.   '+(o.vers||'2.0')+' : CWLS LOG ASCII STANDARD', ' WRAP.   '+(o.wrap?'YES':'NO')+' : ONE LINE PER DEPTH STEP',
  '~WELL INFORMATION', ' STRT.'+(o.du||'M')+'  1500.0 :', ' STOP.'+(o.du||'M')+'  1545.6 :', ' STEP.'+(o.du||'M')+'  0.1524 :', ' NULL.  '+(o.nul||'-999.25')+' :', ' COMP.  '+(o.comp||'ACME')+' : COMPANY', ' WELL.  TEST-1 : WELL',
  '~CURVE INFORMATION', ' DEPT.'+(o.du||'M')+'  : Depth', ' GR.GAPI  : Gamma ray', ' TT.US  : Transit time', ' '+(o.cbl||'CBL')+'.'+(o.cblu||'MV')+'  : CBL amplitude', '~A'+(o.acols?'  DEPT  GR  TT  '+(o.cbl||'CBL'):'')];
const body=(o={})=>rows.map(r=>{ const v=r.map((x,j)=>j===0?x.toFixed(4):x.toFixed(3)); return o.sep?v.join(o.sep):v.join('  '); });
const V={};
V.base=hdr().concat(body()).join('\n');
V.crlf=hdr().concat(body()).join('\r\n');
V.wrap=hdr({wrap:1}).concat(rows.map(r=>r[0].toFixed(4)+'\n'+r.slice(1).map(x=>x.toFixed(3)).join(' '))).join('\n');
V.tabs=hdr().concat(body({sep:'\t'})).join('\n');
V.commaDelim=hdr().concat(body({sep:','})).join('\n');
V.acols=hdr({acols:1}).concat(body()).join('\n');
V.feet=hdr({du:'F'}).concat(rows.map(r=>[(r[0]/0.3048).toFixed(2),...r.slice(1).map(x=>x.toFixed(3))].join(' '))).join('\n');
V.descending=hdr().concat(body().reverse()).join('\n');
V.nullBig=hdr({nul:'-9999'}).concat(body()).join('\n');
V.lowercase=hdr().join('\n').toLowerCase()+'\n'+body().join('\n');
V.las12=hdr({vers:'1.20'}).concat(body()).join('\n');
V.las30=['~Version','VERS. 3.0 : CWLS LOG ASCII STANDARD -VERSION 3.0','WRAP. NO :','DLM . COMMA :','~Well','STRT.M 1500 :','STOP.M 1545.6 :','STEP.M 0.1524 :','NULL. -999.25 :','WELL. TEST-1 :',
  '~Log_Definition','DEPT.M : Depth','GR.GAPI : Gamma ray','TT.US : Transit time','CBL.MV : CBL amplitude','~Log_Data | Log_Definition'].concat(body({sep:','})).join('\n');
for(const m of ['CBLF','AMP3FT','CBL_AMP','CBLAMP','E1','AMP','CBAMP','BOND','A3FT','CBL3','AMPL','SA','CBLC','AMP3']) V['mnem_'+m]=hdr({cbl:m}).concat(body()).join('\n');
V.commaDecimal=hdr().concat(rows.map(r=>r.map((x,j)=>(j===0?x.toFixed(4):x.toFixed(3)).replace('.',',')).join('  '))).join('\n');
V.las30space=['~Version','VERS . 3.0 : CWLS','WRAP . NO :','DLM . SPACE :','~Well','NULL . -999.25 :','~Log_Definition','DEPT .M : Depth {F}','GR .GAPI : Gamma {F}','CBL .MV : Amp {F}','~Log_Data | Log_Definition'].concat(rows.map(r=>[r[0].toFixed(4),r[1].toFixed(2),r[3].toFixed(2)].join(' '))).join('\n');
V.las30core=['~Version','VERS. 3.0 :','DLM. COMMA :','~Well','NULL. -999.25 :','~Core_Definition','CDEP.M : core depth','PORC.% : porosity','~Core_Data | Core_Definition','1500.1,12','1501.2,14','~Log_Definition','DEPT.M : Depth','CBL.MV : Amp','~Log_Data | Log_Definition'].concat(rows.map(r=>[r[0].toFixed(4),r[3].toFixed(2)].join(','))).join('\n');
V.unknownMV=hdr({cbl:'XYZAMP'}).join('\n').replace(' TT.US  : Transit time',' FOO.   : something\n TT.US  : Transit time')+'\n'+rows.map(r=>[r[0].toFixed(4),r[1].toFixed(2),'7',r[2].toFixed(2),r[3].toFixed(2)].join(' ')).join('\n');
V.noCBLopenhole=['~VERSION INFORMATION',' VERS. 2.0 :',' WRAP. NO :','~WELL INFORMATION',' NULL. -999.25 :','~CURVE INFORMATION',' DEPT.M :',' GR.GAPI :',' RHOB.G/C3 :',' DT.US/F :','~A'].concat(rows.map(r=>[r[0].toFixed(3),r[1].toFixed(2),'2.4','90'].join(' '))).join('\n');
const enc={};
enc.utf16=Buffer.concat([Buffer.from([0xFF,0xFE]),Buffer.from(V.base,'utf16le')]).toString('base64');
enc.cp1256=Buffer.from(hdr({comp:'شركة'}).join('\n').replace('شركة','\xd4\xd1\xdf\xc9')+'\n'+body().join('\n'),'latin1').toString('base64');
enc.utf8bom=Buffer.concat([Buffer.from([0xEF,0xBB,0xBF]),Buffer.from(V.base,'utf8')]).toString('base64');
(async()=>{ const b=await chromium.launch(); const pg=await b.newPage();
  await pg.goto('file://'+require('path').resolve(__dirname,'..','Cement_Evaluation_Workstation.html')); await pg.waitForTimeout(800);
  const run=async(name,payload,isB64)=>{
    const r=await pg.evaluate(async([name,payload,isB64])=>{
      allData=[]; let msg=''; const o=window.showStatus; window.showStatus=(m,e)=>{ if(e) msg=m; };
      try{
        const bytes=isB64?Uint8Array.from(atob(payload),c=>c.charCodeAt(0)):new TextEncoder().encode(payload);
        const f=new File([bytes], name+'.las');
        processFile(f);
        await new Promise(r=>setTimeout(r,1500));
      }catch(e){ msg='THROW '+e.message; }
      window.showStatus=o;
      const cm=curveMapping||{};
      const dlg=document.getElementById('loadNotice'); const dtxt=dlg?dlg.innerText.replace(/\s+/g,' ').slice(0,160):null; const btns=dlg?dlg.querySelectorAll('button[data-c]').length:0; if(dlg) dlg.remove();
      return {dialog:dtxt, pick:btns, rows:allData.length, cbl:cm.cblCurve?cm.cblCurve.name+(cm.cblCurve.fallback?' (fallback)':''):null, depth0:allData[0]&&allData[0].depth.toFixed(1), cbl0:allData[0]&&allData[0].cbl.toFixed(2), err:msg};
    },[name,payload,isB64]);
    console.log(name.padEnd(16), JSON.stringify(r));
    const want=name==='noCBLopenhole'?0:300; tally.n++; if(r.rows===want && (want>0 ? Math.abs(+r.cbl0-54.5)<1 : !!r.err)) tally.ok++; else tally.bad.push(name);
  };
  const tally={n:0,ok:0,bad:[]};
  for(const k in V) await run(k,V[k],false);
  for(const k in enc) await run(k,enc[k],true);
  console.log('\nread as expected: '+tally.ok+' of '+tally.n+(tally.bad.length?'  FAILED: '+tally.bad.join(', '):''));
  await b.close(); })();
