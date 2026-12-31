// node tests/library.js <changed shellui.elf> [stock shellui.elf]: what a library tile opens, with nexHEN's own functions from the file. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert');
const part=e=>{const m=e.indexOf('function launchable(data)');A(m>0);const s=Math.max(e.lastIndexOf('/*\nCopyright',m),e.lastIndexOf('/*\r\nCopyright',m)),z=/\/\*\r?\nCopyright|\0/.exec(e.slice(m));return e.slice(s,m+z.index)};
const body=(t,i)=>{let d=0;i=t.indexOf('{',i);do{d+=t[i]==='{'?1:t[i]==='}'?-1:0;i++}while(d);return i},pick=(t,a)=>{const i=t.indexOf(a);return i<0?'':t.slice(i,body(t,i))},val=(t,n)=>new RegExp('var '+n+' ?= ?(.*?);\\s').exec(t)[0];
const e=fs.readFileSync(process.argv[2],'latin1');A.equal(e.length,fs.statSync(process.argv[3]||process.argv[2]).size,'the file keeps its size');
const make=t=>{new vm.Script(t);const g=/A\.getItems ?= ?function ?\(ctx, ?fields, ?offset, ?limit\)/.exec(t)[0];
 return vm.runInNewContext('(function(NX,once,A,getItems,current,report,describeItems,listFields){'+['LAUNCH_URI','STORE_HUB','TITLE_ID','FOLDER_ID'].map(n=>val(t,n)).join('')+pick(t,'function webTile(')+pick(t,'function launchable(')+pick(t,g)+';return launchable})')};
const load=t=>{let raw;const DB={},N={copy:o=>Object.assign({},o),args:()=>''},f=make(t)(N,()=>{},DB,function(){return raw},()=>null,()=>{},0,0);return{f,items:v=>{raw=v;return DB.getItems(1,['a'],0,15)}}};
(async()=>{
 const n=load(part(e)),row={titleId:'PLDM00001',hubAppUri:'psmediahub:main?titleId=PLDM00001',deeplinkUri:'http://127.0.0.1:8084/',spaceType:'media'},was=JSON.stringify(row);
 const app={titleId:'PPSA98260',hubAppUri:'psmediahub:main?titleId=PPSA98260',deeplinkUri:'psgm:play?id=PPSA98260'},game={titleId:'PPSA01547',hubAppUri:'pshome:gamehub?titleId=PPSA01547',deeplinkUri:'psgm:play?id=PPSA01547'};
 let o=n.f(row);A.equal(o.hubAppUri,row.deeplinkUri);A(!('tileDeeplinkUri' in o));A.equal(n.f(o),o,'done once');A.equal(n.f({...row,tileDeeplinkUri:'x',deeplinkUri:'https://a.b/'}).tileDeeplinkUri,'https://a.b/');
 const got={ctxId:4,items:[game,row,app,null],offset:0},r=await n.items(Promise.resolve(got));
 A.deepEqual(Object.keys(r),Object.keys(got));A.equal(r.ctxId,4);A.equal(r.items[0],game);A.equal(r.items[1].hubAppUri,row.deeplinkUri);A.equal(r.items[2],app);A.equal(r.items[3],null);A.equal(JSON.stringify(row),was,'the PS5 keeps its own copy');
 for(const v of [null,undefined,{},{items:null}])A.equal(await n.items(Promise.resolve(v)),v);A.equal(n.items(7),7);await A.rejects(n.items(Promise.reject(new Error('x'))));
 const same=[null,undefined,5,{},app,game,{...row,deeplinkUri:null},{...row,deeplinkUri:undefined},{titleId:'PLDM00001',deeplinkUri:'http://a/'}];for(const x of same)A.equal(n.f(x),x);
 if(process.argv[3]){const s=load(part(fs.readFileSync(process.argv[3],'latin1')));for(const x of [...same,{titleId:'PPSA01547',tileDeeplinkUri:'psgamehub:main',deeplinkUri:'psgm:play?id=PPSA01547'}])A.deepEqual({v:n.f(x)},{v:s.f(x)});A.equal(s.f(row),row,'nexHEN alone leaves them')}
 console.log('PASS library')})().catch(e=>{console.log('FAIL library',e.stack.slice(0,900));process.exit(1)});
