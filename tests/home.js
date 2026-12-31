// node home.js <patched.elf> <layout.json>: runs the changed scripts in a small stand-in for the PS5 home screen. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert');
const d=fs.readFileSync(process.argv[2],'latin1'),C=JSON.parse(fs.readFileSync(process.argv[3],'utf8')),Y=C.style;if(Y.look)Y.look={}; // the app sends the layout without the page's own settings
const m=d.search(/g\.__nexhen ?= ?\{\}/),b=d.slice(d.lastIndexOf('\0',m)+1,d.indexOf('\0',m)),cut=[...b.matchAll(/\/\*\r?\nCopyright \(C\) 2026/g)].map(x=>x.index);
const parts=cut.map((x,i)=>b.slice(x,cut[i+1]));parts.forEach((p,i)=>new vm.Script(p,{filename:'part'+i}));
const src=[/g\.__nexhen ?= ?\{\}/,/NX\.titleNames ?= ?/,/patchListRecoil/].map(k=>parts.find(p=>k.test(p))).join('\n');
const out=[],S=Symbol('el'),mk=(t,p)=>Object.freeze({$$typeof:S,type:t,key:null,ref:null,props:Object.freeze(p||{})}),ex={jsx:mk,jsxs:mk};
const React={Component:function(p){this.props=p},createElement:(t,p)=>mk(t,p),memo:x=>x,useState:v=>[typeof v==='function'?v():v,()=>{}],useEffect:f=>f()};
const vals=new Map(),get=a=>a.read?a.read(get):vals.has(a)?vals.get(a):a.init,jotai={Provider:1,atom:(r,w)=>typeof r==='function'?{read:r,write:w}:{init:r,write(){}}};
const T=id=>({id:'exp-'+id,titleId:id,experienceName:id,hubUri:'pshome:gamehub?titleId='+id});
const G=['PPSA99318','THEM00001','PPSA01547','CUSA00486','PPSA98510','PPSA50011','PPSA14435','PPSA23801','PPSA77711','PPSA99477',...Array.from({length:12},(_,i)=>'PPSA0'+(2000+i)),'NPXS40071'].map(T);
const M=['PLDM00001','ELNA00001','PPSA99003','VTUN00001','PPSA99318','PPSA98260','PPSA06088','PPSA01665','NPXS40139'].map(T);
const base={game:{init:G,write(){}},media:{init:M,write(){}}},fam=s=>base[s]||{init:[],write(){}};fam.remove=fam.setShouldRemove=()=>{};
const list={default:fam},asked=[],loader={BROKEN_HUB_URI:'x',default:()=>({loadMany:k=>{asked.push(k);return Promise.resolve(k.map(q=>new Array(q.maxTiles).fill(0)))}})};
const mods={46:list,7:jotai,285:loader,980:{useSpaceFocus:()=>({focusSpaceDefaultPosition(){}})}},req=Object.assign(id=>mods[id],{m:{},c:{}});for(const k in mods){req.c[k]={i:k,l:true,exports:mods[k]};req.m[k]=1}
const dll=Object.assign(()=>({}),{c:{1:{exports:React},2:{exports:ex}}}),timers=[];let clock=1e6;
const w={console:{log:x=>out.push(x)},setTimeout:f=>timers.push(f),clearTimeout(){},setInterval:()=>0,base_dll:dll,__nexhenRequire:req,__nexhenHidePsn:true,...(process.argv[4]?{__nexhenFolders:[{name:'Retro',titles:['PPSA99318','PPSA01665'],icon:''},{name:'Mixed',titles:['PPSA02003','PPSA99477'],icon:''}]}:{})};w.Date={now:()=>clock};let answer={status:404,responseText:''},sent=0;w.XMLHttpRequest=function(){this.open=(m,u)=>A.equal(u,'http://127.0.0.1:8097/live');this.send=()=>{sent++;Object.assign(this,answer);answer==='down'?this.onerror():this.onload()}};w.globalThis=w;vm.createContext(w);vm.runInContext(src,w);
if(process.argv[4]){const H=w.__homeTabs,run=()=>timers.splice(0).forEach(f=>f()),show=s=>get(list.default(s)).map(t=>/^nexhen-folder-/.test(t.id)?'['+t.experienceName+']':t.titleId);
 base.game.init=['PPSA99318','PPSA01547','PPSA01665','PPSA02003','PPSA99477','NPXS40071'].map(T);base.media.init=['ELNA00001','NPXS40139'].map(T);
 const F={tabs:[{id:'game',name:''},{id:'t1',name:'One'},{id:'t2',name:'Two'},{id:'media',name:''}],apps:{t1:'PPSA99318 PPSA01665 PPSA99477',t2:'PPSA01547'},brew:'',ps4:'',max:36,style:{},walls:{t1:3}};answer={status:200,responseText:JSON.stringify(F)};for(let i=0;i<4;i++)run();
 H.set('');A.deepEqual(show('game'),['[Mixed]','NPXS40071']);H.set('t1');A.deepEqual(show('game').filter(x=>x!=='NPXS40071'),['[Retro]','[Mixed]']);A.equal(get(list.default('game'))[0].bgImagePath.uri,'/user/data/home-tabs/walls/t1.png?ts=3');H.set('t2');A.deepEqual(show('game').filter(x=>x!=='NPXS40071'),['PPSA01547']);A.deepEqual(show('media'),['ELNA00001','NPXS40139']);
 const many=Array.from({length:30},(_,i)=>'PPSA0'+(3000+i));base.game.init=[...many,'PPSA99318','NPXS40071'].map(T);F.apps={};answer={status:200,responseText:JSON.stringify(F)};run();run();H.set('');A(show('game').length>30,'a long row stays long with folders: '+show('game').length);console.log('folders PASS');process.exit(0)}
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
// hidden apps are in no tab, a tab's wallpaper is on all its tiles and only there, and nexHEN's folders work in every tab
{const bg=x=>({...T(x),bgImagePath:{uri:'/user/app/'+x+'/sce_sys/pic0.dds?ts=',k:1}});base.game.init=['PPSA99318','PPSA01547','PPSA01665','PPSA02003','PPSA02004','NPXS40071'].map(bg);base.media.init=[bg('PLDM00001'),{...T('ELNA00001'),bgImagePath:null},bg('NPXS40139')];
 const W={tabs:[{id:'game',name:''},{id:'t1',name:'One'},{id:'media',name:''}],apps:{'-':'PPSA01547 PLDM00001',t1:'PPSA99318 PPSA01665'},brew:'',ps4:'',max:36,style:{},walls:{t1:5,media:6}},set=x=>{answer={status:200,responseText:JSON.stringify(x)};run()};
 set(W);const r=s=>get(list.default(s)),uri=(s,x)=>r(s).find(t=>t.titleId===x).bgImagePath.uri;
 H.set('');A.deepEqual(ids('game'),['PPSA02003','PPSA02004','NPXS40071']);A.equal(uri('game','PPSA02003'),'/user/app/PPSA02003/sce_sys/pic0.dds?ts=');A.deepEqual(ids('media'),['ELNA00001','NPXS40139']);A.equal(uri('media','ELNA00001'),'/user/data/home-tabs/walls/media.png?ts=6');
 H.set('t1');A.deepEqual(ids('game').filter(x=>!/^NPX/.test(x)),['PPSA99318','PPSA01665']);A.deepEqual({...r('game')[0].bgImagePath},{uri:'/user/data/home-tabs/walls/t1.png?ts=5',k:1});A.equal(r('game')[0],r('game')[0],'the same tile each time');
 set({...W,walls:{}});H.set('t1');A.equal(uri('game','PPSA99318'),'/user/app/PPSA99318/sce_sys/pic0.dds?ts=');
 // the owner's first apps lead their own tab only, in the owner's order; one that is hidden, elsewhere or gone does nothing
 set({...W,first:'PPSA01665 PPSA02004 PPSA01547 PPSA77777 PPSA99318'});H.set('t1');A.deepEqual(ids('game').filter(x=>!/^NPX/.test(x)),['PPSA01665','PPSA99318']);H.set('');A.deepEqual(ids('game'),['PPSA02004','PPSA02003','NPXS40071']);A.deepEqual(ids('media'),['ELNA00001','NPXS40139']);
 // each library in the tabs ticked for it, both in one tab too; a tab with nothing else keeps its own, and a tab that is gone does not count
 const GL='NPXS40071',AL='NPXS40139',lib=(l,o={})=>{set({...W,lib:l,...o});return[['','game'],['t1','game'],['','media']].map(([t,s])=>{H.set(t);const r=ids(s);A.equal(new Set(r).size,r.length);return(r.includes(GL)?'G':'')+(r.includes(AL)?'A':'')}).join()};
 for(const l of[undefined,'t1',{game:'t7'},{}])A.equal(lib(l),'G,G,A');
 A.equal(lib({game:'t1',media:'t1'}),',GA,');H.set('');A.deepEqual(ids('game'),['PPSA02003','PPSA02004']);A.deepEqual(ids('media'),['ELNA00001']);
 A.equal(lib({game:'t1',media:'t1 media'}),',GA,A');A.equal(lib({game:'game media'}),'G,,GA');A.equal(lib({media:'game t1 media'}),'GA,GA,A');A.equal(lib({game:'-',media:'-'}),',,');
 {const keep=base.game.init;base.game.init=[...Array.from({length:20},(_,i)=>bg('PPSA0'+(3000+i))),bg(GL)];
  set({...W,lib:{game:'game'}});H.set('');let l=ids('game');A.equal(l.indexOf(GL),8,'a long row has its library ninth');A.equal(l.length,21);A.equal(new Set(l).size,21);A.equal(l[7],'PPSA03007');A.equal(l[9],'PPSA03008');
  set({...W,lib:{media:'game media'}});l=ids('game');A.deepEqual([l.indexOf(AL),l.indexOf(GL)].sort(),[7,8],'both are in the first nine');A.equal(l.length,22);A.equal(new Set(l).size,22);base.game.init=keep}
 // tiles of the PS5's other row take turns with this row's own, so none waits at the end of a long row or is cut off there
 {const kg=base.game.init,km=base.media.init;base.game.init=[...Array.from({length:50},(_,i)=>bg('PPSA9'+(3000+i))),bg(GL)];base.media.init=['PLDM00001','HOUS00001','HTAB00001'].map(bg);
  set({...W,apps:{},brew:'t1'});H.set('t1');const l=ids('game');A.deepEqual(l.slice(0,7),['PPSA93000','PLDM00001','PPSA93001','HOUS00001','PPSA93002','HTAB00001','PPSA93003']);A(l.length<=36);A.equal(new Set(l).size,l.length);
  set({...W,apps:{},brew:'t1',first:'HTAB00001 PLDM00001'});H.set('t1');A.deepEqual(ids('game').slice(0,4),['HTAB00001','PLDM00001','PPSA93000','PPSA93001']);base.game.init=kg;base.media.init=km}
 A.equal(lib({game:'t1'},{apps:{'-':'PPSA02003 PPSA02004 PPSA01547 PPSA99318 PPSA01665'}}),'G,G,A');H.set('');A.deepEqual(ids('game'),[GL])}
if(!process.argv[4]){const{execFileSync:x}=require('child_process');console.log(String(x(process.execPath,[__filename,process.argv[2],process.argv[3],'folders'])).trim().split('\n').pop())}
const bad=out.filter(x=>/failed|not patched|could not/.test(x)&&!/viewer|options|selected|layout not used/.test(x));A(!bad.length,bad.join('\n'));console.log(out.find(x=>/ tabs, react /.test(x)),'\nPASS',process.argv[3]);
