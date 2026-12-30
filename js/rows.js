var TC = @CONFIG@;
var OWN, LIVE;
function layout(c) {
TC = c; OWN = {}; LIVE = {game: true, media: true};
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
function icon(t) {
var v = t && TC.icons && NX.has(TC.icons, t.titleId) && TC.icons[t.titleId], p = v && t.iconPath, u = p && (p.uri || p), k = drawn[t && t.id];
if (typeof u !== "string" || isFolder(t.id)) return t;
if (k && k.from === t && k.v === v) return k.to;
var to = NX.copy(t), n = u.replace(/\/user\/.*$/, "/user/data/home-tabs/icons/" + t.titleId + ".png?ts=" + v);
trace("icon|" + t.titleId, "own icon for " + t.titleId + ", was " + u);
to.iconPath = p.uri ? Object.assign({}, p, {uri: n}) : n;
drawn[t.id] = {from: t, v: v, to: to};
return to;
}
function pick(list, space) {
var want = wanted(space), out = list.filter(function (t) {
return t && (t.titleId === LIBRARY_TITLES[space] || isFolder(t.id) || rowOf(t.titleId, space) === want);
});
trace("pick|" + want, want + " tab: " + list.length + " in, " + out.length + " out");
return (out.length ? out : list).map(icon);
}
function gather(list, more, space) {
if (!Array.isArray(more)) return list;
var want = wanted(space), have = {}, cut = list.length;
list.forEach(function (t, i) { if (t) { have[t.titleId] = true; if (t.titleId === LIBRARY_TITLES[space]) cut = i; } });
more = more.filter(function (t) { return t && have[t.titleId] !== true && rowOf(t.titleId, "") === want; });
return more.length ? list.slice(0, cut).concat(more, list.slice(cut)) : list;
}
var HT = g.__homeTabs = {c: TC, on: "", img: function () { return nativeModule().Image; }, sizes: function () {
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
