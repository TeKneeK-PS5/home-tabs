// node refuse.js <tabs.js> <folder with react and react-test-renderer>: a home screen that throws on a text size it does not know, as the PS5 does. GPL-3.0-or-later
const fs=require('fs'),vm=require('vm'),A=require('assert'),q=n=>require(require('path').resolve(process.argv[3],'node_modules',n));
const React=q('react'),R=q('react-test-renderer');console.error=()=>{};
let noimg=false;
function run(style,known=[]){
 let hook,timers=[],logs=[],answer,urls=[],imgs=[];
 const C=st=>({tabs:[{id:'game',name:'Miku'},{id:'media',name:'Watch'},{id:'t1',name:'Brew'}],apps:{},style:st});
 const HT={c:C(style),on:'',sizes:()=>known,img:()=>{if(noimg)throw Error("not ready");return Img},use(c){HT.c=c},set(v){HT.on=v}};
 const g={__homeTabs:HT,__nexhen:{react:()=>React,elements:f=>hook=f,log:(a,b)=>logs.push(b)},setTimeout:f=>timers.push(f),XMLHttpRequest:function(){this.open=(m,u)=>urls.push(u);this.send=()=>{if(answer){Object.assign(this,{status:200,responseText:JSON.stringify(answer)});this.onload()}else this.onerror()}}};
 g.globalThis=g;vm.createContext(g);vm.runInContext(fs.readFileSync(process.argv[2],'utf8'),g);
 const Img=p=>{imgs.push(p);return React.createElement('text',{size:'pic '+p.source.uri.split('/').pop()},p.accessibilityLabel)};
 const el=(t,p)=>React.createElement(t,hook(t,p)||p);
 const Text=p=>{const s=Object.assign({},...[].concat(p.style).filter(Boolean));if(![20,27,36].includes(s.fontSize))throw Error(`Unsupported fontSize: ${s.fontSize}. Please use FontSizePS.`);if(s.fontFamily&&s.fontFamily!=='SST')throw Error('Unsupported fontFamily');return React.createElement('text',{size:s.fontSize,color:s.color},p.children)};
 const B=(s,sel)=>el('View',{key:s,name:'space-switcher-'+s,onPress(){},style:{},children:React.createElement(Text,{style:[{fontSize:36},sel?false:{opacity:.6}]},s)});
 const App=()=>el('Bar',{name:'space-switcher',children:[B('game',true),B('media',false)]});
 let r;R.act(()=>{r=R.create(React.createElement(App))});
 const see=()=>r.root.findAllByType('text').map(t=>[t.props.children,t.props.size]);
 const poll=st=>{answer=C(st);const f=timers.splice(0);R.act(()=>f.forEach(x=>x()))};
 return{see,poll,urls,logs,imgs,act:R.act};
}
const N=['Miku','Watch','Brew'],want=(h,s)=>A.deepStrictEqual(h.see(),N.map(n=>[n,s]));
let h=run({size:52});want(h,36);h.poll({size:52});A(h.urls.at(-1).endsWith('/live/bad'));   // refused at start: names stay, the app is told
h.poll({size:20});want(h,20);h.poll({size:20});A(h.urls.at(-1).endsWith('/live'));            // a good size works afterwards
h.poll({size:51});want(h,36);h.poll({font:'Nope'});want(h,36);h.poll({size:27});want(h,27);  // refused while running, twice, then fine
h=run({});want(h,36);h.poll({size:52});want(h,36);h=run({size:52},[20,27,36]);want(h,36);h.poll({size:29});want(h,27);A(!h.urls.at(-1).endsWith('bad'));h.poll({size:29});A(h.urls.at(-1).endsWith('/live'));// names as pictures: shown, and back to text for good when one fails to load
const pic={v:77,game:[200,90,10],media:[200,90,10],t1:[200,90,10]};h=run({size:29,pic},[20,27,36]);A.deepStrictEqual(h.see(),[['Miku','pic 77-game-1'],['Watch','pic 77-media-0'],['Brew','pic 77-t1-0']]);
h.act(()=>h.imgs[0].onLoad());A(h.logs.includes('name pictures shown'));h.act(()=>h.imgs[1].onError());want(h,27);h.poll({size:29,pic});h.poll({size:29,pic});want(h,27);A(h.urls.at(-1).endsWith('/live/bad'));
h.poll({pic:{...pic,v:78}});A.equal(h.see()[0][1],'pic 78-game-1');h.poll({});want(h,36);h.poll({});A(h.urls.at(-1).endsWith('/live'));noimg=true;h=run({pic});want(h,36);h.poll({pic});want(h,36);noimg=false;h.poll({pic});A.equal(h.see()[0][1],'pic 77-game-1');A(h.urls.at(-1).endsWith('/live'));console.log('PASS refuse');
