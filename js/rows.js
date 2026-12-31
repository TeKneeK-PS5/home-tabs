var TC = @CONFIG@;
var OWN, LIVE;
function layout(c) {
TC = c; OWN = {}; LIVE = {game: true, media: true, "-": true};
(c.tabs || []).forEach(function (t) { LIVE[t.id] = true; });
Object.keys(c.apps || {}).forEach(function (k) { String(c.apps[k]).split(" ").forEach(function (id) { if (id) OWN[id] = k; }); });
}
layout(TC);
function rowOf(id, home) {
if (typeof id !== "string") return home;
var t = NX.has(OWN, id) ? OWN[id] : /^CUSA/.test(id) ? TC.ps4 : !/^(PPSA[0-4]|CUSA|NPX|PCS|PLAS|PCJS|ELJ)/.test(id) ? TC.brew : "";
return t && LIVE[t] === true ? t : home;
}
/* the PS5 has two libraries, each its own tile. Without a choice each is in the tabs of its own row */
var LIBS = {NPXS40071: "game", NPXS40139: "media"};
function isLib(t) { return !!t && NX.has(LIBS, t.titleId); }
function libIn(id, want) {
var k = LIBS[id], s = TC.lib && TC.lib[k];
s = typeof s === "string" ? s.split(" ").filter(function (t) { return LIVE[t] === true; }) : [];
return s.length ? s.indexOf(want) !== -1 : (k === "media") === (want === "media");
}
function inTab(t, want, home) { return t && (isLib(t) ? libIn(t.titleId, want) : isFolder(t.id) || rowOf(t.titleId, home) === want); }
function wanted(space) { return space === SPACE && HT.on || space; }
var drawn = {};
function mine(map, id) { return map && typeof id === "string" && NX.has(map, id) && map[id]; }
/* our own copy of a path the PS5 gave us, or of one it did not */
function path(p, name, v) {
var u = p && (p.uri || p), n = (typeof u === "string" ? u : "/user/").replace(/\/user\/.*$/, "/user/data/home-tabs/" + name + ".png?ts=" + v);
return p && !p.uri ? n : Object.assign({}, p, {uri: n});
}
/* a tile with the owner's icon and the wallpaper of the tab it is in */
function icon(t, tab) {
if (!t || isFolder(t.id)) return t;
var v = t.iconPath && mine(TC.icons, t.titleId), w = mine(TC.walls, tab), k = drawn[tab + t.id];
if (!v && !w) return t;
if (k && k.from === t && k.v === v && k.w === w) return k.to;
var to = NX.copy(t);
if (v) to.iconPath = path(t.iconPath, "icons/" + t.titleId, v);
if (w) to.bgImagePath = path(t.bgImagePath, "walls/" + tab, w);
drawn[tab + t.id] = {from: t, v: v, w: w, to: to};
return to;
}
function pick(list, space) {
var want = wanted(space), out = list.filter(function (t) { return inTab(t, want, space); });
trace("pick|" + want, want + " tab " + list.length + ">" + out.length);
/* a row is never empty: without apps it keeps its library */
if (!out.length) out = list.filter(function (t) { return t && t.titleId === LIBRARY_TITLES[space]; });
if (!out.length) out = list.slice();
/* libraries go last, but the PS5 was seen to leave its library out of a long row, so none is past the ninth place */
var libs = out.filter(isLib), rest = out.filter(function (t) { return !isLib(t); }), at = 9 - libs.length, lead = [];
/* the owner's first apps, in their order */
String(TC.first || "").split(" ").forEach(function (id) { rest.forEach(function (t) { if (t && t.titleId === id) lead.push(t); }); });
rest = lead.concat(rest.filter(function (t) { return lead.indexOf(t) === -1; }));
out = rest.slice(0, at).concat(libs, rest.slice(at));
return out.map(function (t) { return icon(t, want); });
}
function gather(list, more, space) {
if (!Array.isArray(more)) return list;
var want = wanted(space), have = {}, out = [];
list.forEach(function (t) { if (t) have[t.titleId] = true; });
more = more.filter(function (t) { return t && have[t.titleId] !== true && inTab(t, want, ""); });
/* one of each in turn: both lists have the last used apps first, and at the end of a long row nobody finds them */
list.forEach(function (t) { out.push(t); if (more.length && inTab(t, want, space)) out.push(more.shift()); });
return out.concat(more);
}
var HT = g.__homeTabs = {c: TC, on: "", ui: function () { return nativeModule(); }, sizes: function () {
var f = (requireQuiet(5) || {}).FontSizePS || (nativeModule() || {}).FontSizePS || {};
return Object.keys(f).map(function (k) { return f[k]; }).filter(function (v) { return typeof v === "number"; });
}, use: function (c) {
layout(c); HT.c = c;
HT.set(LIVE[HT.on] === true ? HT.on : "");
}, set: function (v) {
HT.on = v;
if (lastFocus && lastFocus.item) lastFocus = {item: lastFocus.item, index: 0};
for (var i = 0; i < setters.length; i++) setters[i](bump);
}};
function onlyElsewhere(folder, space) {
