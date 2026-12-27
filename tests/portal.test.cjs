const {chromium}=require('playwright');
const fs=require('fs');const path=require('path');const assert=require('node:assert/strict');const http=require('node:http');
const root=path.resolve(__dirname,'..');
const fixture={name:'RouterDock',version:'0.1.0',hostname:'routerdock-demo',connected:true,ip:'192.0.2.42',rssi:-42,heap:101376,uptime:86400,portal:false,ssid:'Home · 2.4G',routerHost:'192.0.2.1',routerPort:80,tokenConfigured:true,passwordConfigured:true,refreshMs:2000,brightness:220,csrf:'fixture-session-token'};
let saved,scanStarted=false,scanPending=false,statusReply,configStatus=200,configReply='{"ok":true}',scanStartReply='{"ok":true}',scanStartStatus=202,scanPollReply,scanGets=0,configPosts=0;
const app=http.createServer((req,res)=>{res.setHeader('Content-Type',req.url==='/'?'text/html; charset=utf-8':'application/json');if(req.url==='/')return res.end(fs.readFileSync(path.join(root,'firmware/web/index.html')));if(req.url==='/api/status')return res.end(JSON.stringify(statusReply===undefined?fixture:statusReply));if(req.url==='/api/scan'){if(req.method==='POST'){scanStarted=true;res.statusCode=scanStartStatus;return res.end(scanStartReply);}scanGets++;if(scanPollReply!==undefined)return res.end(scanPollReply);return res.end(JSON.stringify({ready:scanStarted&&!scanPending,running:false,networks:[{ssid:'Home · 2.4G',rssi:-42,open:false},{ssid:'Guest <safe>',rssi:-65,open:true}]}));}if(req.url==='/api/config'){let data='';req.on('data',b=>data+=b);return req.on('end',()=>{configPosts++;saved=JSON.parse(data);assert.equal(req.headers['x-csrf-token'],fixture.csrf);res.statusCode=configStatus;res.end(configReply);});}res.statusCode=404;res.end('{}');});
(async()=>{await new Promise(r=>app.listen(0,'127.0.0.1',r));const browser=await chromium.launch({headless:true,...(process.env.CHROMIUM?{executablePath:process.env.CHROMIUM}:{})});try{const page=await browser.newPage({viewport:{width:1280,height:1100},deviceScaleFactor:1});const errors=[];page.on('pageerror',e=>errors.push(e.message));await page.goto(`http://127.0.0.1:${app.address().port}`);await page.waitForFunction(()=>document.getElementById('ssid').value.length>0);assert.equal(await page.locator('#wifiPassword').inputValue(),'');assert.equal(await page.locator('#routerToken').inputValue(),'');await page.locator('#lang').click();assert.equal(await page.locator('h1').innerText(),'Your router. Within reach.');await page.locator('#scan').click();await page.waitForFunction(()=>document.querySelectorAll('#networks option').length===3);await page.locator('#networks').selectOption('Guest <safe>');assert.equal(await page.locator('#ssid').inputValue(),'Guest <safe>');assert.equal(await page.locator('#openNetwork').isChecked(),true);await page.locator('#networks').selectOption(fixture.ssid);await page.locator('#save').click();await page.waitForFunction(()=>document.getElementById('message').textContent.includes('Saved'));assert.equal(saved.ssid,fixture.ssid);assert.equal(saved.routerToken,'');assert.equal(saved.openNetwork,false);assert.deepEqual(errors,[]);await page.reload();await page.waitForFunction(()=>document.getElementById('ssid').value.length>0);
 // Simulate a saved open network and a user entering a new secured SSID.
 fixture.passwordConfigured=false;await page.reload();await page.waitForFunction(()=>document.getElementById('ssid').value.length>0);
 assert.equal(await page.locator('#openNetwork').isChecked(),true);
 await page.locator('#ssid').fill('Fixture private network');await page.locator('#wifiPassword').fill('fixture-password');
 await page.locator('#save').click();await page.waitForFunction(()=>document.getElementById('message').textContent.includes('Saved'));
 assert.equal(saved.openNetwork,false,'new manual SSID must not inherit open-network setting');
 assert.equal(saved.wifiPassword,'fixture-password');
 // A newly selected open network must not carry a password typed for another SSID.
 fixture.passwordConfigured=true;await page.reload();await page.waitForFunction(()=>document.getElementById('ssid').value.length>0);
 await page.locator('#wifiPassword').fill('fixture-other-password');await page.locator('#scan').click();
 await page.waitForFunction(()=>document.querySelectorAll('#networks option').length===3);
 await page.locator('#networks').selectOption('Guest <safe>');
 assert.equal(await page.locator('#wifiPassword').inputValue(),'');
 assert.equal(await page.locator('#wifiPassword').isDisabled(),true);
 await page.locator('#networks').selectOption(fixture.ssid);
 assert.equal(await page.locator('#wifiPassword').isEnabled(),true);
 // Response may be idle but not ready; stale cached networks are not results.
 scanPending=true;await page.evaluate(()=>{const timer=window.setTimeout;window.setTimeout=(f,ms,...args)=>timer(f,ms===1000?5:ms,...args);});
 await page.locator('#scan').click();await page.waitForFunction(()=>!document.getElementById('scan').disabled);
 assert.match(await page.locator('#message').innerText(),/timed out/i);
 assert.equal(await page.locator('#networks option').count(),1);
 assert.deepEqual(errors,[]);
 // HTTP 2xx must not be mistaken for confirmation of a settings write.
 await page.reload();await page.waitForFunction(()=>!document.getElementById('save').disabled);
 await page.locator('#ssid').fill('Fixture retry network');
 await page.locator('#wifiPassword').fill('fixture-retry-password');
 for(const [status,body,expected] of [
  [200,'{"ok":false,"error":"Fixture save rejected"}',/Fixture save rejected/],
  [200,'{}',/not confirmed/],
  [200,'null',/not confirmed/],
  [200,'[]',/not confirmed/],
  [202,'{"ok":"true"}',/not confirmed/],
  [200,'not JSON',/not confirmed/],
  [400,'{"error":"Fixture validation rejected"}',/Fixture validation rejected/],
  [500,'not JSON',/HTTP 500/],
 ]){
  configStatus=status;configReply=body;
  await page.locator('#save').click();await page.waitForFunction(()=>!document.getElementById('save').disabled&&document.getElementById('message').classList.contains('warn'));
  assert.match(await page.locator('#message').innerText(),expected);
  assert.equal(await page.locator('#ssid').inputValue(),'Fixture retry network');
  assert.equal(await page.locator('#wifiPassword').inputValue(),'fixture-retry-password');
 }
 configStatus=200;configReply='{"ok":true}';
 await page.locator('#save').click();await page.waitForFunction(()=>document.getElementById('message').textContent.includes('Saved'));
 assert.equal(await page.locator('#save').isDisabled(),true);
 // Missing initial settings or CSRF cannot enable a write or scan.
 for(const bad of [{},null,{...fixture,csrf:''},{...fixture,routerPort:'80'}]){
  statusReply=bad;await page.reload();await page.waitForFunction(()=>document.getElementById('message').classList.contains('warn'));
  assert.match(await page.locator('#message').innerText(),/not confirmed/);
  assert.equal(await page.locator('#save').isDisabled(),true);
  assert.equal(await page.locator('#scan').isDisabled(),true);
  const before=configPosts;
  await page.evaluate(()=>document.getElementById('settings').dispatchEvent(new Event('submit',{cancelable:true})));
  await page.waitForTimeout(50);
  assert.equal(configPosts,before);
  assert.equal(await page.locator('#ssid').inputValue(),'');
 }
 statusReply=undefined;await page.reload();await page.waitForFunction(()=>!document.getElementById('scan').disabled);
 // A rejected/invalid scan-start acknowledgement must not poll GET.
 scanPending=false;
 for(const [status,reply] of [[503,'{"ok":false,"error":"Fixture scan rejected"}'],[202,'{}']]){
  scanStartStatus=status;scanStartReply=reply;const before=scanGets;
  await page.locator('#scan').click();await page.waitForFunction(()=>!document.getElementById('scan').disabled&&document.getElementById('message').classList.contains('warn'));
  assert.equal(scanGets,before);
  assert.equal(await page.locator('#networks option').count(),1);
 }
 // An accepted scan can fail later. The API's explicit negative result must
 // not be presented as an empty successful scan; retries remain available.
 scanStartStatus=202;scanStartReply='{"ok":true}';
 for(const reason of ['Wi-Fi scan failed. Retry.','Wi-Fi scan timed out. Retry.']){
  scanPollReply=JSON.stringify({ok:false,running:false,ready:false,networks:[],error:reason});
  await page.locator('#scan').click();await page.waitForFunction(()=>!document.getElementById('scan').disabled);
  assert.equal(await page.locator('#message').innerText(),reason);
  assert.equal(await page.locator('#networks option').count(),1);
 }
 scanPollReply=JSON.stringify({running:false,ready:true,networks:[]});
 await page.locator('#scan').click();await page.waitForFunction(()=>!document.getElementById('scan').disabled);
 assert.match(await page.locator('#message').innerText(),/No networks found/);
 scanPollReply=undefined;await page.locator('#scan').click();await page.waitForFunction(()=>document.querySelectorAll('#networks option').length===3);
 assert.deepEqual(errors,[]);
 if(process.env.SCREENSHOTS){await page.screenshot({path:path.join(root,'docs/assets/settings-desktop.png'),fullPage:true});await page.setViewportSize({width:390,height:844});assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);await page.screenshot({path:path.join(root,'docs/assets/settings-mobile.png'),fullPage:true});}console.log('PASS: bilingual portal, scan/select/open-network, retained blank secrets, CSRF submission, save acknowledgement/retry, invalid status, rejected scan start/poll, genuine empty result and retry, responsive layout, no browser errors (fixture API).');}finally{await browser.close();app.close();}})().catch(e=>{console.error(e);app.close();process.exitCode=1;});
