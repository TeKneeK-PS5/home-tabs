// node refuse.js <tabs.js> <folder with react and react-test-renderer>: a home screen that throws on a text size it does not know, as the PS5 does. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert'),q=n=>require(require('path').resolve(process.argv[3],'node_modules',n));
const React=q('react'),R=q('react-test-renderer');console.error=()=>{};
const View=p=>React.createElement("view",{style:p.style},p.children);
let noimg=false,noanim=false,open=false,loops=[],scene=null;
function run(style,known=[]){
 let hook,timers=[],logs=[],answer,urls=[],imgs=[],asked=0;
 const C=st=>({tabs:[{id:'game',name:'Miku'},{id:'media',name:'Watch'},{id:'t1',name:'Brew'}],apps:{},style:st});
 const HT={c:C(style),on:'',sizes:()=>known,ui:()=>{if(noimg)throw Error("not ready");return{Image:Img,View:View,Animated:noanim?undefined:Anim}},use(c){HT.c=c},set(v){HT.on=v}};
 const g={__homeTabs:HT,__nexhen:{react:()=>React,elements:f=>hook=f,log:(a,b)=>logs.push(b)},setTimeout:f=>timers.push(f),XMLHttpRequest:function(){this.open=(m,u)=>{this.u=u;u.includes('-fx-')?asked++:urls.push(u)};this.send=()=>{if(this.u.includes('-fx-')){if(!scene)return this.onerror();this.responseText=typeof scene==='string'?scene:JSON.stringify(scene);this.onload()}else if(answer){Object.assign(this,{getResponseHeader:h=>h==='X-Open'&&open?'1':null,status:200,responseText:JSON.stringify(answer)});this.onload()}else this.onerror()}}};
 g.globalThis=g;vm.createContext(g);vm.runInContext(fs.readFileSync(process.argv[2],'utf8'),g);
 class Value{constructor(x){this.x=x}setValue(x){this.x=x}interpolate(o){return{o}}}
 const Anim={Value,Image:p=>Img(p),View:p=>React.createElement('view',{style:p.style},p.children),timing:(v,o)=>({v,o}),loop:t=>{const l={t,on:0};loops.push(l);return{start(){l.on++},stop(){l.on--}}}};
 const Img=p=>{imgs.push(p);return React.createElement('text',{size:'pic '+p.source.uri.split('/').pop()},p.accessibilityLabel)};
 const el=(t,p)=>React.createElement(t,hook(t,p)||p);
 const Text=p=>{const s=Object.assign({},...[].concat(p.style).filter(Boolean));if(![20,27,36].includes(s.fontSize))throw Error(`Unsupported fontSize: ${s.fontSize}. Please use FontSizePS.`);if(s.fontFamily&&s.fontFamily!=='SST')throw Error('Unsupported fontFamily');return React.createElement('text',{size:s.fontSize,color:s.color},p.children)};
 const B=(s,sel)=>el('View',{key:s,name:'space-switcher-'+s,onPress(){},style:{},children:React.createElement(Text,{style:[{fontSize:36},sel?false:{opacity:.6}]},s)});
 const App=()=>el('Bar',{name:'space-switcher',children:[B('game',true),B('media',false)]});
 let r;R.act(()=>{r=R.create(React.createElement(App))});
 const see=()=>r.root.findAllByType('text').map(t=>[t.props.children,t.props.size]);
 const poll=st=>{answer=C(st);const f=timers.splice(0);R.act(()=>f.forEach(x=>x()))};
 return{scenes:()=>asked,views:()=>r.root.findAllByType('view').map(v=>v.props.style),see,poll,urls,logs,imgs,act:R.act};
}
const N=['Miku','Watch','Brew'],want=(h,s)=>A.deepStrictEqual(h.see(),N.map(n=>[n,s]));
let h=run({size:52});want(h,36);h.poll({size:52});A(h.urls.at(-1).endsWith('/live/bad'));   // refused at start: names stay, the app is told
h.poll({size:20});want(h,20);h.poll({size:20});A(h.urls.at(-1).endsWith('/live'));            // a good size works afterwards
h.poll({size:51});want(h,36);h.poll({font:'Nope'});want(h,36);h.poll({size:27});want(h,27);  // refused while running, twice, then fine
h=run({});want(h,36);h.poll({size:52});want(h,36);h=run({size:52},[20,27,36]);want(h,36);h.poll({size:29});want(h,27);A(!h.urls.at(-1).endsWith('bad'));h.poll({size:29});A(h.urls.at(-1).endsWith('/live'));// names as pictures: shown, and back to text for good when one fails to load
const pic={v:77,game:[200,90,10],media:[200,90,10],t1:[200,90,10]};h=run({size:29,pic},[20,27,36]);A.deepStrictEqual(h.see(),[['Miku','pic 77-game-1'],['Watch','pic 77-media-0'],['Brew','pic 77-t1-0']]);
h.act(()=>h.imgs[0].onLoad());A(h.logs.includes('name pictures shown'));h.act(()=>h.imgs[1].onError());want(h,27);h.poll({size:29,pic});h.poll({size:29,pic});want(h,27);A(h.urls.at(-1).endsWith('/live/bad'));
h.poll({pic:{...pic,v:78}});A.equal(h.see()[0][1],'pic 78-game-1');h.poll({});want(h,36);h.poll({});A(h.urls.at(-1).endsWith('/live'));noimg=true;h=run({pic});want(h,36);h.poll({pic});want(h,36);noimg=false;h.poll({pic});A.equal(h.see()[0][1],'pic 77-game-1');A(h.urls.at(-1).endsWith('/live'));
// moving names: the open tab plays the page's scene once every picture is there, rests while a game is open, and stays still without Animated
const going=()=>loops.filter(l=>l.on).length,mv={...pic,v:80,fx:1,game:[200,90,10,120]};
scene={game:[{p:'game-2',b:[1,2,30,40],d:1000,y:[[0,.5,1],[0,-9,0]],r:[[0,1],[-5,5]]},{b:[200,0,100,90],d:1000,h:[[0,1],[1,.5]],o:[[0,1],[1,.5]],k:[{p:'fx-1',b:[0,0,9,9],d:2500,s:[[0,1],[1,2]],x:[[0,1],[0,7]]}]}]};
loops=[];h=run({pic:mv});h.poll({pic:mv});A.deepStrictEqual(h.see().map(x=>x[1]),['pic 80-game-1','pic 80-game-2','pic 80-fx-1','pic 80-media-0','pic 80-t1-0']);A.equal(h.scenes(),1);
const im=n=>h.imgs.filter(p=>p.source.uri.endsWith(n)).at(-1),shown=()=>h.views().filter(v=>v.opacity===0||v.opacity===1).map(v=>v.opacity);
A.equal(going(),0);A.deepStrictEqual(shown(),[1,0]);h.act(()=>im('game-2').onLoad());A.equal(going(),0);h.act(()=>im('fx-1').onError());A.equal(going(),2);A.deepStrictEqual(shown(),[0,1]);
A(loops.every(l=>l.t.o.useNativeDriver&&l.t.o.easing(.3)===.3));A.deepStrictEqual(loops.map(l=>l.t.o.duration).sort(),[1000,2500]);
let q2=im('game-2').style;A.deepStrictEqual([q2.left,q2.top,q2.width,q2.height],[1,2,30,40]);A.deepStrictEqual([...q2.transform].map(t=>Object.keys(t)[0]),['translateY','rotate']);A.deepStrictEqual([...q2.transform[1].rotate.o.outputRange],['-5deg','5deg']);
A.deepStrictEqual([h.views()[0].marginLeft,h.views()[0].marginRight],[-10,110]);A(h.views().some(v=>v.transform&&v.transform[0].scaleY&&v.opacity.o));const kept=h.imgs.length;
open=true;h.poll({pic:mv});A.equal(going(),0);A.deepStrictEqual(shown(),[1,0],'the plain name while it rests');h.poll({pic:mv});A.equal(going(),0);open=false;h.poll({pic:mv});A.equal(going(),2);A.deepStrictEqual(shown(),[0,1]);A.equal(h.imgs.slice(kept).filter(p=>/fx-1|game-2/.test(p.source.uri)).length,0,'moving parts are never made anew');
h.poll({pic:{...pic,v:81}});A.equal(going(),0);A.equal(h.see().length,3);
scene=null;h=run({pic:mv});h.poll({pic:mv});A.equal(h.see().length,3,'no movement file, a still name');scene='{oops';h=run({pic:mv});h.poll({pic:mv});A.equal(h.see().length,3);
scene={media:[]};h=run({pic:mv});h.poll({pic:mv});A.equal(h.see().length,3);
scene={game:[{p:'game-2',b:[1,2,30,40],d:1000,y:[[0,1],[0,9]]}]};noanim=true;h=run({pic:mv});h.poll({pic:mv});A.deepStrictEqual(h.see().map(x=>x[1]),['pic 80-game-1','pic 80-media-0','pic 80-t1-0']);h.poll({pic:mv});A(h.urls.at(-1).endsWith('/live'));A(h.logs.includes('moving names refused'));console.log('PASS refuse');
