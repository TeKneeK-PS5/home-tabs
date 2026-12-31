// node js/small.js <folder with terser>: writes tabs.min.js and rows.min.js, because space in nexHEN's file is tight. GPL-3.0-or-later
const fs=require('fs'),p=require('path'),{minify}=require(p.resolve(process.argv[2]||'.','node_modules/terser')),f=n=>p.join(__dirname,n),read=n=>fs.readFileSync(f(n),'utf8').replace(/\r/g,'');
(async()=>{
 fs.writeFileSync(f('tabs.min.js'),(await minify(read('tabs.js'),{ecma:5,compress:{passes:4},format:{comments:/GPL/}})).code+'\n');
 fs.writeFileSync(f('hub.min.js'),(await minify(read('hub.js'),{ecma:5,compress:{passes:4},format:{comments:/GPL/}})).code+'\n');
 // rows.js ends with the first line of the nexHEN function it goes in front of; its own names are used by fold.js
 const r=read('rows.js').trimEnd(),at=r.lastIndexOf('\n'),m=(await minify(r.slice(0,at).replace('@CONFIG@','__CONFIG__'),{ecma:5,compress:{unused:false,passes:4}})).code;
 fs.writeFileSync(f('rows.min.js'),m.replace('__CONFIG__','@CONFIG@')+'\n'+r.slice(at+1)+'\n');
})();
