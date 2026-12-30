/* Home Tabs, GPL-3. Runs in the page the PS5 opens under a highlighted app: its picture becomes the wallpaper of the tab the app is in */
(function (g) {
if (g.__nexhen) g.__nexhen.hub = function () {
var NX = g.__nexhen, B = g.__fbBatchedBridge, X = g.XMLHttpRequest, walls = {}, at = 0, waiting = null, said = {};
if (!NX || !X || g.__homeTabsHub) return;
g.__homeTabsHub = true;
function log(k, t) { if (!said[k]) { said[k] = true; NX.log("hub", t); } }
/* {titleId: picture} from the layout, asked again when it is a few seconds old */
function read(d) {
var c = d.c, w = c.walls || {}, own = {}, live = {game: 1, media: 1, "-": 1};
(c.tabs || []).forEach(function (t) { live[t.id] = 1; });
Object.keys(c.apps || {}).forEach(function (k) { String(c.apps[k]).split(" ").forEach(function (id) { own[id] = k; }); });
return function (id) {
var t = NX.has(own, id) ? own[id] : /^CUSA/.test(id) ? c.ps4 : !/^(PPSA[0-4]|CUSA|NPX|PCS|PLAS|PCJS|ELJ)/.test(id) ? c.brew : "";
if (!t || !live[t]) t = d.m.indexOf(id) < 0 ? "game" : "media";
return NX.has(w, t) && w[t] ? "/user/data/home-tabs/walls/" + t + ".png?ts=" + w[t] : "";
};
}
var find = null;
function ask() {
if (Date.now() - at < 3000) return;
at = Date.now();
waiting = new Promise(function (done) {
var x = new X();
x.onload = function () { try { find = x.status === 200 ? read(JSON.parse(x.responseText)) : null; } catch (e) { log("bad", "layout not read: " + e); } done(); };
x.onerror = x.ontimeout = function () { find = null; done(); };
x.timeout = 1500;
x.open("GET", "http://127.0.0.1:8097/hub");
x.send();
});
}
/* the same value, or a copy with our picture in it */
function swap(v, depth, how) {
if (typeof v === "string") {
var m = v.length < 200 && /^(?:file:\/\/)?\/user\/(?:app|appmeta)\/([A-Z]{4}\d{5})\/(?:sce_sys\/)?pic0\.\w+(?:\?.*)?$/.exec(v), to = m && find && find(m[1]);
if (m) log(how + !!to, how + (to ? " changed " : " left ") + v);
return to || v;
}
if (!v || typeof v !== "object" || depth > 5) return v;
var out = v;
Object.keys(v).forEach(function (k) {
var n = swap(v[k], depth + 1, how);
if (n !== v[k]) { if (out === v) out = Array.isArray(v) ? v.slice() : NX.copy(v); out[k] = n; }
});
return out;
}
/* the home screen has its own script */
setTimeout(function () { if (!g.__homeTabs) ask(); }, 0);
if (B && typeof B.enqueueNativeCall === "function") {
var send = B.enqueueNativeCall;
B.enqueueNativeCall = function () {
var a = arguments;
try { if (!g.__homeTabs) ask(); if (find && !g.__homeTabs) { a = [].slice.call(a); a[2] = swap(a[2], 0, "call"); } } catch (e) { a = arguments; log("call", "call failed: " + e); }
return send.apply(this, a);
};
} else log("none", "no bridge");
NX.watch("Database", function (exported) {
var D = exported.Database;
D && ["getItems", "getItems2", "getItemById"].forEach(function (k) {
var was = D[k];
if (typeof was !== "function") return;
D[k] = function () {
var r = was.apply(this, arguments);
if (g.__homeTabs || !r || typeof r.then !== "function") return r;
ask();
return r.then(function (v) { return waiting.then(function () { try { return find ? swap(v, 0, "row") : v; } catch (e) { return v; } }); });
};
});
});
};
})(typeof globalThis !== "undefined" ? globalThis : this);
