// node home.js <patched.elf> <layout.json>: runs the changed scripts in a small stand-in for the PS5 home screen. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert');
const d=fs.readFileSync(process.argv[2],'latin1'),C=JSON.parse(fs.readFileSync(process.argv[3],'utf8')),Y=C.style;
const m=d.indexOf('g.__nexhen = {}'),b=d.slice(d.lastIndexOf('\0',m)+1,d.indexOf('\0',m)),cut=[...b.matchAll(/\/\*\r?\nCopyright \(C\) 2026/g)].map(x=>x.index);
const parts=cut.map((x,i)=>b.slice(x,cut[i+1]));parts.forEach((p,i)=>new vm.Script(p,{filename:'part'+i}));
const src=['g.__nexhen = {}','NX.titleNames = ','patchListRecoil'].map(k=>parts.find(p=>p.includes(k))).join('\n');
const out=[],S=Symbol('el'),mk=(t,p)=>Object.freeze({$$typeof:S,type:t,key:null,ref:null,props:Object.freeze(p||{})}),ex={jsx:mk,jsxs:mk};
const React={Component:function(p){this.props=p},createElement:(t,p)=>mk(t,p),memo:x=>x,useState:v=>[v,()=>{}],useEffect:f=>f()};
const vals=new Map(),get=a=>a.read?a.read(get):vals.has(a)?vals.get(a):a.init,jotai={Provider:1,atom:(r,w)=>typeof r==='function'?{read:r,write:w}:{init:r,write(){}}};
const T=id=>({id:'exp-'+id,titleId:id,experienceName:id,hubUri:'pshome:gamehub?titleId='+id});
const G=['PPSA99318','THEM00001','PPSA01547','CUSA00486','PPSA98510','PPSA50011','PPSA14435','PPSA23801','PPSA77711','PPSA99477',...Array.from({length:12},(_,i)=>'PPSA0'+(2000+i)),'NPXS40071'].map(T);
const M=['PLDM00001','ELNA00001','PPSA99003','VTUN00001','PPSA99318','PPSA98260','PPSA06088','PPSA01665','NPXS40139'].map(T);
const base={game:{init:G,write(){}},media:{init:M,write(){}}},fam=s=>base[s]||{init:[],write(){}};fam.remove=fam.setShouldRemove=()=>{};
const list={default:fam},asked=[],loader={BROKEN_HUB_URI:'x',default:()=>({loadMany:k=>{asked.push(k);return Promise.resolve(k.map(q=>new Array(q.maxTiles).fill(0)))}})};
const mods={46:list,7:jotai,285:loader,980:{useSpaceFocus:()=>({focusSpaceDefaultPosition(){}})}},req=Object.assign(id=>mods[id],{m:{},c:{}});for(const k in mods){req.c[k]={i:k,l:true,exports:mods[k]};req.m[k]=1}
const dll=Object.assign(()=>({}),{c:{1:{exports:React},2:{exports:ex}}}),timers=[];let clock=1e6;
const w={console:{log:x=>out.push(x)},setTimeout:f=>timers.push(f),clearTimeout(){},setInterval:()=>0,base_dll:dll,__nexhenRequire:req,__nexhenHidePsn:true};w.Date={now:()=>clock};let answer={status:404,responseText:''},sent=0;w.XMLHttpRequest=function(){this.open=(m,u)=>A.equal(u,'http://127.0.0.1:8097/live');this.send=()=>{sent++;Object.assign(this,answer);answer==='down'?this.onerror():this.onload()}};w.globalThis=w;vm.createContext(w);vm.runInContext(src,w);
const H=w.__homeTabs,ids=s=>get(list.default(s)).map(t=>t.titleId),tabs=C.tabs.map(t=>t.id),own={};for(const k in C.apps)C.apps[k].split(' ').forEach(x=>own[x]=k);
const brew=x=>!/^(PPSA[0-4]|CUSA|NPX)/.test(x),want=(x,home)=>own[x]||(/^CUSA/.test(x)?C.ps4:brew(x)?C.brew:'')||home;
const V=id=>mk('RCTVirtualTextObject',{id}),press=[];
const B=(s,id,sel)=>ex.jsx('View',{name:'space-switcher-'+s,testID:s,focusable:true,style:{marginRight:64},onPress:()=>press.push(s),children:mk('Text',{style:[{fontSize:36,fontWeight:'bold'},sel?false:{fontWeight:'normal',opacity:.6}],children:V(id)})});
const draw=sel=>ex.jsxs('FocusLayerPS',{name:'space-switcher',children:[B('game','msgid_games',sel==='game'),B('media','msgid_media',sel==='media')]}).props.children.flatMap(k=>typeof k.type==='function'?k.type(k.props):[k]);
const text=k=>{const L=k.props.children;return L.type(L.props).props.own.props},shown=k=>{const c=text(k).children;return typeof c==='string'?c:'='+c.props.id};
const names=C.tabs.map(t=>t.name?(Y.caps?t.name.toUpperCase():t.name):t.id==='game'?'=msgid_games':'=msgid_media');
let bar=draw('game');A.deepEqual(bar.map(shown),names);
// every app sits in exactly the tab the layout says, and no app is lost
const every=[...new Set([...G,...M].map(t=>t.titleId))].filter(x=>!/^NPX/.test(x)),seen={};
for(const t of tabs){const i=tabs.indexOf(t);press.length=0;bar=draw(t==='media'?'media':'game');bar[i].props.onPress();A.equal(H.on,t==='game'||t==='media'?'':t);A.deepEqual(press,[t==='media'?'media':'game']);
 const row=ids(t==='media'?'media':'game');A.equal(new Set(row).size,row.length);
 const exp=every.filter(x=>want(x,M.some(m=>m.titleId===x)&&!G.some(m=>m.titleId===x)?'media':'game')===t||(!brew(x)&&want(x,'')===t));
 if(exp.length){for(const x of exp)A(row.includes(x)||row.length>=C.max-1,t+' misses '+x);for(const x of row)if(!/^NPX/.test(x))A(exp.includes(x)||want(x,t)===t,t+' has '+x)}row.forEach(x=>seen[x]=1);
 bar=draw(t==='media'?'media':'game');bar.forEach((k,n)=>{const st=text(k).style,lit=n===i;A.equal(st.fontSize,Y.size||36);A.equal(st.opacity,lit?undefined:Y.dim??.6,t+n);A.equal(st.fontWeight,lit?(Y.bold===false?'normal':'bold'):Y.boldAll?'bold':'normal');A.equal(st.color,lit?Y.on:Y.color);A.equal(st.fontFamily,Y.font);if(Y.gap!==undefined)A.equal(k.props.style.at(-1).marginRight,Y.gap)});
 console.log(t.padEnd(6),row.length,row.slice(0,6).join(' '))}
A(every.every(x=>seen[x]),'an app is in no tab');
// L1/R1 walk the tabs in their order and stop at the ends
const kp=ex.jsx('FocusLayerPS',{name:'home',onLKeyDown:()=>press.push('L'),onRKeyDown:()=>press.push('R')}).props;
let now=0;bar=draw(tabs[0]==='media'?'media':'game');bar[0].props.onPress();const at=()=>tabs[now]==='media'?'media':'game';
const hit=k=>{clock+=1000;draw(at());press.length=0;kp[k]()};
for(const[k,s]of[['onRKeyDown',1],['onLKeyDown',-1]])for(let i=0;i<tabs.length;i++){hit(k);const to=now+s;if(tabs[to]){now=to;A.deepEqual(press,[at()]);A.equal(H.on,/^t/.test(tabs[now])?tabs[now]:'')}else A.deepEqual(press,[])}
const anim={interpolate:c=>({_parent:anim,c})},st={};for(let i=0;i<14;i++)st['fadeIn'+i]={opacity:anim.interpolate({old:i})};const last=C.max-1;
A.deepEqual([...ex.jsx('Title',{animatedStyles:st,experience:{},index:last}).props.animatedStyles['fadeIn'+last].opacity.c.inputRange],[last-1,last,last+1]);
loader.default().loadMany([{id:'game',maxTiles:14}]);A.equal(asked[0][0].maxTiles,114);timers.forEach(f=>f());
// a new layout arrives while the home screen runs
const run=()=>timers.splice(0).forEach(f=>f());run();A(sent>0);const N={tabs:[{id:'media',name:'M'},{id:'t9',name:'Nine'},{id:'game',name:''}],apps:{t9:'PPSA01547 PPSA06088'},brew:'',ps4:'t9',max:40,style:{size:20,gap:11}};
answer={status:200,responseText:JSON.stringify(C)};run();A.equal(out.some(x=>/layout changed/.test(x)),d.includes('"apps":{},')&&!!Object.keys(C.apps).length,'same layout is not a change');
answer={status:200,responseText:JSON.stringify(N)};run();A(out.some(x=>/layout changed, 3 tabs/.test(x)));A.equal(H.on,'');bar=draw('game');A.deepEqual(bar.map(shown),['M','Nine','=msgid_games']);A.equal(text(bar[1]).style.fontSize,20);A.equal(bar[1].props.style.at(-1).marginRight,11);
bar[1].props.onPress();A.equal(H.on,'t9');const nine=ids('game');for(const x of['PPSA01547','PPSA06088','CUSA00486'])A(nine.includes(x));A(!nine.includes('PPSA99318'));A(ids('game').length===nine.length);
answer={status:200,responseText:'{bad'};run();answer={status:500,responseText:''};run();answer='down';run();A.equal(ids('game').length,nine.length);answer={status:200,responseText:JSON.stringify({...N,tabs:N.tabs.filter(t=>t.id!=='t9')})};run();A.equal(H.on,'','a removed tab closes');
const own1=x=>({...T(x),iconPath:{uri:'file:///user/app/'+x+'/sce_sys/icon0.png?ts=5',w:1}}),I1=own1('THEM00001'),I2=own1('PPSA99318');base.game.init=[I1,I2,...G.slice(2)];
answer={status:200,responseText:JSON.stringify({...N,tabs:N.tabs.slice(0,1).concat({id:'game',name:''}),brew:'',apps:{game:'THEM00001 PPSA99318'},icons:{THEM00001:7}})};run();
{const r=()=>get(list.default('game')),a=r().find(t=>t.titleId==='THEM00001');A.deepEqual({...a.iconPath},{uri:'file:///user/data/home-tabs/icons/THEM00001.png?ts=7',w:1});A.equal(r().find(t=>t.titleId==='THEM00001'),a,'the same tile each time');A.equal(I1.iconPath.uri.slice(-4),'ts=5');A.equal(r().find(t=>t.titleId==='PPSA99318'),I2)}
const bad=out.filter(x=>/failed|not patched|could not/.test(x)&&!/viewer|options|selected|layout not used/.test(x));A(!bad.length,bad.join('\n'));console.log(out.find(x=>/ tabs, react /.test(x)),'\nPASS',process.argv[3]);
