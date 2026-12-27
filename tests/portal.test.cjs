const {chromium}=require('playwright');
const fs=require('fs');const path=require('path');const assert=require('node:assert/strict');const http=require('node:http');
const root=path.resolve(__dirname,'..');
const fixture={name:'RouterDock',version:'0.1.0',hostname:'routerdock-demo',connected:true,ip:'192.0.2.42',rssi:-42,heap:101376,uptime:86400,portal:false,ssid:'Home · 2.4G',routerHost:'192.0.2.1',routerPort:80,tokenConfigured:true,passwordConfigured:true,refreshMs:2000,brightness:220,csrf:'fixture-session-token'};
let saved,scanStarted=false,scanPending=false;
const app=http.createServer((req,res)=>{res.setHeader('Content-Type',req.url==='/'?'text/html; charset=utf-8':'application/json');if(req.url==='/')return res.end(fs.readFileSync(path.join(root,'firmware/web/index.html')));if(req.url==='/api/status')return res.end(JSON.stringify(fixture));if(req.url==='/api/scan'){if(req.method==='POST'){scanStarted=true;res.statusCode=202;return res.end('{"ok":true}');}return res.end(JSON.stringify({ready:scanStarted&&!scanPending,running:false,networks:[{ssid:'Home · 2.4G',rssi:-42,open:false},{ssid:'Guest <safe>',rssi:-65,open:true}]}));}if(req.url==='/api/config'){let data='';req.on('data',b=>data+=b);return req.on('end',()=>{saved=JSON.parse(data);assert.equal(req.headers['x-csrf-token'],fixture.csrf);res.end('{"ok":true}');});}res.statusCode=404;res.end('{}');});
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
 if(process.env.SCREENSHOTS){await page.screenshot({path:path.join(root,'docs/assets/settings-desktop.png'),fullPage:true});await page.setViewportSize({width:390,height:844});assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);await page.screenshot({path:path.join(root,'docs/assets/settings-mobile.png'),fullPage:true});}console.log('PASS: bilingual portal, scan/select/open-network, retained blank secrets, CSRF submission, save feedback, responsive layout, no browser errors (fixture API).');}finally{await browser.close();app.close();}})().catch(e=>{console.error(e);app.close();process.exitCode=1;});
