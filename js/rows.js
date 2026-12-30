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
if (w) { trace("wall|" + tab, "wallpaper for " + tab + ", was " + NX.show(t.bgImagePath, 90)); to.bgImagePath = path(t.bgImagePath, "walls/" + tab, w); }
drawn[tab + t.id] = {from: t, v: v, w: w, to: to};
return to;
}
function pick(list, space) {
var want = wanted(space), out = list.filter(function (t) {
return t && (t.titleId === LIBRARY_TITLES[space] || isFolder(t.id) || rowOf(t.titleId, space) === want);
});
trace("pick|" + want, want + " tab: " + list.length + " in, " + out.length + " out");
return (out.length ? out : list).map(function (t) { return icon(t, want); });
}
function gather(list, more, space) {
if (!Array.isArray(more)) return list;
var want = wanted(space), have = {}, cut = list.length;
list.forEach(function (t, i) { if (t) { have[t.titleId] = true; if (t.titleId === LIBRARY_TITLES[space]) cut = i; } });
more = more.filter(function (t) { return t && have[t.titleId] !== true && rowOf(t.titleId, "") === want; });
return more.length ? list.slice(0, cut).concat(more, list.slice(cut)) : list;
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
