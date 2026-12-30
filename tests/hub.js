// node tests/hub.js <changed shellui.elf> <layout.json>: runs nexHEN's core and names scripts from the file as the page under an app would. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert'),e=fs.readFileSync(process.argv[2],'latin1'),L=JSON.parse(fs.readFileSync(process.argv[3]));
const part=a=>{const m=e.indexOf(a);A(m>0,a);const s=Math.max(e.lastIndexOf('/*\nCopyright',m),e.lastIndexOf('/*\r\nCopyright',m)),z=/\/\*\r?\nCopyright|\0/.exec(e.slice(m));return e.slice(s,m+z.index)};
const core=part('__nexhen={}'),names=part('NX.titleNames=function');
const t0=L.tabs.find(t=>!['game','media'].includes(t.id))||L.tabs[0];
async function run({off,bridge=true,home,walls={[t0.id]:77,media:5},apps={[t0.id]:'PPSA99318 PPSA11019'}}){
 const sent=[],logs=[],rows=[{titleId:'PPSA99318',pic0Info:'/user/app/PPSA99318/sce_sys/pic0.dds?ts=1',icon0Info:'/user/app/PPSA99318/sce_sys/icon0.png',conceptId:7}];
 class X{open(m,u){A.equal(u,'http://127.0.0.1:8097/hub')}send(){setTimeout(()=>{this.status=off?404:200;this.responseText=JSON.stringify({c:{...L,walls,apps,ps4:'',brew:''},m:['PPSA98260']});this.onload()},5)}}
 const DB={getItems:async()=>rows,getItems2:async()=>rows,getItemById:async()=>rows[0],createAdapter(){}},cache={5:{l:true,exports:{Database:DB}}},req=()=>{};req.c=cache;req.m=cache;
 const g={console:{log:s=>logs.push(s)},XMLHttpRequest:X,setTimeout,clearTimeout,setInterval,clearInterval,Promise,Date,__nexhenRequire:req,HermesInternal:{}};g.globalThis=g;if(home)g.__homeTabs={};
 const raw=function(...a){sent.push(a);return 'r'+this.k};if(bridge)g.__fbBatchedBridge={k:1,enqueueNativeCall:raw};
 vm.createContext(g);vm.runInContext(core,g);vm.runInContext(names,g);await new Promise(r=>setTimeout(r,40));
 const call=(...a)=>{const r=g.__fbBatchedBridge.enqueueNativeCall(...a);A.equal(r,'r1');return sent[sent.length-1]};return{g,call,DB,rows,logs}}
(async()=>{
 const own='/user/data/home-tabs/walls/'+t0.id+'.png?ts=77',p=(id,f='pic0.dds?ts=9',d='app')=>`/user/${d}/${id}/${d==='app'?'sce_sys/':''}${f}`;
 let c=await run({}),fn=()=>1,a=[{source:{uri:p('PPSA99318')},n:[1,p('PPSA11019','pic0.png','appmeta')]},fn],copy=JSON.stringify(a),o=c.call(3,4,a,fn,null);
 A.equal(o[2][0].source.uri,own);A.equal(o[2][0].n[1],own);A.equal(o[2][1],fn);A.equal(o[3],fn);A.equal(JSON.stringify(a),copy);
 for(const v of [...(t0.id==='game'?[]:[p('PPSA99000')]),p('PPSA99318','pic1.dds'),p('PPSA99318','icon0.png'),'/system_ex/x/pic0.dds','PPSA99318']){const b=[v];A.equal(c.call(1,1,b)[2],b)}
 A.equal(c.call(1,1,[p('PPSA98260')])[2][0],'/user/data/home-tabs/walls/'+(t0.id==='media'?t0.id+'.png?ts=77':'media.png?ts=5'));
 const loop=[{}];loop[0].me=loop;c.call(1,1,loop);
 let r=await c.DB.getItems2(0,'x');A.equal(r[0].pic0Info,own);A.equal(r[0].icon0Info,c.rows[0].icon0Info);A(c.rows[0].pic0Info.includes('sce_sys'));A.equal((await c.DB.getItemById(0,'PPSA99318')).pic0Info,own);
 for(const q of [{off:1},{walls:{}},{home:1}]){c=await run(q);const b=[p('PPSA99318')];A.equal(c.call(1,1,b)[2],b,JSON.stringify(q));A.equal((await c.DB.getItems())[0].pic0Info,c.rows[0].pic0Info)}
 c=await run({bridge:false});A.equal((await c.DB.getItems())[0].pic0Info,own);
 console.log('PASS hub')})().catch(e=>{console.log('FAIL hub',e.stack.slice(0,900));process.exit(1)});
