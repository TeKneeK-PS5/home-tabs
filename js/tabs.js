
/* Home Tabs, GPL-3 */
(function (g) {
var NX = g.__nexhen, HT = g.__homeTabs;
if (!NX || !HT) return;
var C, S, NAME, ORDER, PRE = "space-switcher-", MAX = 62;
var still = false, broken = {}, said = {}, hear = [], faded = [], raw = {}, current = "game", moved = 0, bad = 0, late = 0, R = NX.react();
function read() {
C = HT.c; S = C.style || {}; NAME = {}; ORDER = [];
(C.tabs || []).forEach(function (t) { ORDER.push(t.id); NAME[t.id] = S.caps ? String(t.name).toUpperCase() : t.name; });
}
read();
function tell() { hear.slice().forEach(function (f) { f({}); }); }
function log(key, text) {
if (said[key]) return;
said[key] = true;
NX.log("tabs", text);
}
function choose(v) {
if (HT.on === v) return;
try { HT.set(v); } catch (e) { NX.log("tabs", "switching failed: " + e); }
tell();
}
function go(id, self, args) {
var media = id === "media", press = media ? raw.media : raw.game;
choose(media || id === "game" ? "" : id);
return press && press.apply(self, args);
}
function isElement(v) { return !!v && typeof v === "object" && !!v.$$typeof && !!v.props; }
/* the PS5 only draws the text sizes on its own list and throws on any other */
var sizes = [];
function near(want) {
if (!sizes.length) {
try { sizes = HT.sizes(); } catch (e) { }
if (sizes.length) log("sizes", "text sizes " + sizes.join(" "));
}
return sizes.reduce(function (a, b) { return Math.abs(b - want) < Math.abs(a - want) ? b : a; }, sizes.length ? sizes[0] : want);
}
function dress(base, lit) {
var s = Object.assign({}, base);
if (S.size) s.fontSize = near(S.size);
if (S.italic) s.fontStyle = "italic";
if (S.spacing) s.letterSpacing = S.spacing;
if (S.font) s.fontFamily = S.font;
s.fontWeight = lit ? S.bold === false ? "normal" : "bold" : S.boldAll ? "bold" : "normal";
if (lit ? S.on : S.color) s.color = lit ? S.on : S.color;
if (!lit) s.opacity = typeof S.dim === "number" ? S.dim : 0.6;
return s;
}
function listen() {
var st = R.useState(null);
R.useEffect(function () {
hear.push(st[1]);
return function () { var at = hear.indexOf(st[1]); if (at !== -1) hear.splice(at, 1); };
}, []);
}
/* shows "own", or "plain" when the PS5 throws on it */
function guard(told) {
function Safe(p) { R.Component.call(this, p); this.state = {}; }
if (!R || !R.Component) return Safe;
Safe.prototype = Object.create(R.Component.prototype);
Safe.getDerivedStateFromError = function () { told(); return {no: 1}; };
Safe.prototype.render = function () { return this.props[this.state.no ? "plain" : "own"]; };
return Safe;
}
var Safe = guard(function () { bad = 1; log("bad", "text style refused"); });
var Calm = guard(function () { log("calm", "moving names refused"); });
/* what moves in the open tab comes from the page: {tab: [{p: picture, b: [left, top, width, height], d: ms, o x y r s: [[times], [values]], c: clip, k: [inside]}]} */
var scenes = {};
function scene(v) {
var s = scenes[v], x;
if (s) return s.d;
scenes = {};
s = scenes[v] = {};
x = new X();
x.onload = function () {
try { s.d = JSON.parse(x.responseText); setTimeout(tell, 0); } catch (e) { log("scene", "movement not used"); }
};
x.onerror = x.ontimeout = function () { setTimeout(function () { if (scenes[v] === s) { scenes = {}; tell(); } }, 5000); };
x.timeout = 5000;
x.open("GET", "http://127.0.0.1:8097/pic/" + v + "-fx-0");
x.send();
}
/* plays it. The still name stays until every picture is there, and everything rests while a game is open. The home screen draws its
bar again and again, so the moving parts are made once and kept: making them anew each time brought the home screen down */
function Move(p) {
var A = p.ui.Animated, all = R.useState(function () { return {v: {}, n: 0, got: 0}; })[0], done = R.useState(false);
function there() { if (++all.got === all.n) done[1](true); }
function once() { var is; return function () { if (!is) { is = 1; there(); } }; }
function make(l, i) {
var b = l.b, turn = [], st = {position: "absolute", left: b[0], top: b[1], width: b[2], height: b[3]}, f;
/* what stays the same needs no clock, and a clock nobody uses would run on for good */
function at(k) {
var o = k === "r" ? l[k][1].map(function (n) { return n + "deg"; }) : l[k][1];
if (o.every(function (n) { return n === o[0]; })) return o[0];
f = 1;
return (all.v[l.d] || (all.v[l.d] = new A.Value(0))).interpolate({inputRange: l[k][0], outputRange: o});
}
if (l.x) turn.push({translateX: at("x")});
if (l.y) turn.push({translateY: at("y")});
if (l.r) turn.push({rotate: at("r")});
if (l.s) turn.push({scale: at("s")});
if (l.h) turn.push({scaleY: at("h")});
if (turn.length) st.transform = turn;
if (l.o) st.opacity = at("o");
if (!l.p) return R.createElement(f ? A.View : p.ui.View, {key: i, style: st}, l.k.map(make));
all.n++;
f = f ? A.Image : p.img;
return R.createElement(f, {key: i, style: st, source: {uri: "http://127.0.0.1:8097/pic/" + p.v + "-" + l.p}, onLoad: f = once(), onError: f});
}
if (!all.kids) all.kids = p.scene.map(make);
R.useLayoutEffect(function () {
if (p.still || !done[0]) return undefined;
var runs = Object.keys(all.v).map(function (d) {
var run = A.loop(A.timing(all.v[d], {toValue: 1, duration: +d, easing: function (t) { return t; }, useNativeDriver: true}));
run.start();
return run;
});
return function () { runs.forEach(function (r) { r.stop(); }); };
}, [p.still, done[0]]);
/* while it rests the plain name shows, not parts frozen halfway */
var on = done[0] && !p.still;
return R.createElement(p.ui.View, {style: p.box}, [
R.createElement(p.ui.View, {key: 0, style: {opacity: on ? 0 : 1}}, p.plain),
R.createElement(p.ui.View, {key: 1, style: {position: "absolute", left: 0, top: 0, width: p.box.width, height: p.box.height, opacity: on ? 1 : 0}}, all.kids)]);
}
function Label(p) {
listen();
var text = p.text, base = text.props.style, name = NAME[p.tab];
var lit = p.lit && (p.tab === "media" || (HT.on || "game") === p.tab);
function make(more) {
if (name) more.children = more.accessibilityLabel = name;
return Object.assign({}, text, {props: Object.assign({}, text.props, more)});
}
var art = S.pic && S.pic[p.tab], v = art && S.pic.v, own, Img, U;
if (art) try { U = HT.ui(); Img = U.Image; } catch (e) { }
if (art && !Img) { late = 1; art = 0; }
if (art && broken[v]) { bad = 1; art = 0; }
/* a name drawn as a picture: it takes the room of the text line, its glow hangs over */
if (art) {
var box = {width: art[0], height: art[1], marginHorizontal: -art[2], marginVertical: (48 - art[1]) / 2}, move = lit && S.pic.fx && scene(v), pic = function (style) {
return R.createElement(Img, {key: "p", source: {uri: "http://127.0.0.1:8097/pic/" + v + "-" + p.tab + "-" + (lit ? 1 : 0)}, style: style, accessibilityLabel: name,
onLoad: function () { log("shown" + v, "name pictures shown"); },
onError: function () { log("broken" + v, "name pictures failed"); if (!broken[v]) { broken[v] = bad = 1; tell(); } }}); };
if (lit && art[3] && S.pic.fx) box = {width: art[0], height: art[1], marginLeft: -art[2], marginRight: art[3] - art[2], marginVertical: box.marginVertical};
own = pic(Object.assign({opacity: lit ? 1 : typeof S.dim === "number" ? S.dim : 0.6}, box));
if (move && move[p.tab]) own = R.createElement(Calm, {key: "m" + v, plain: own, own: R.createElement(Move, {ui: U, img: Img, v: v, scene: move[p.tab], plain: pic({width: art[0], height: art[1]}), box: box, still: still})});
}
else own = make({style: dress(Array.isArray(base) ? base[0] : base, lit)});
return R.createElement(Safe, {key: JSON.stringify(S) + !!art, plain: make({}), own: own});
}
function button(props, space) {
var text = props.children, press = props.onPress;
if (!isElement(text) || text.type === Label || !text.props.style || typeof press !== "function") return null;
var s = text.props.style, lit = !(Array.isArray(s) && s[1] && s[1].opacity < 1);
if (lit) current = space;
raw[space] = press;
var next = Object.assign({}, props, {children: R.createElement(Label, {text: text, tab: space, lit: lit}),
onPress: function () { return go(space, this, arguments); }});
return next;
}
function bar(props) {
var kids = props.children, own = {}, out = [];
if (!Array.isArray(kids)) return null;
for (var i = 0; i < kids.length; i++) {
var n = isElement(kids[i]) && String(kids[i].props.name);
if (!n) { if (kids[i]) out.push(kids[i]); continue; }
if (n.indexOf(PRE) !== 0) { out.push(kids[i]); continue; }
own[n.slice(PRE.length)] = kids[i];
}
var game = own.game, label = game && game.props.children;
if (!own.media || !isElement(label) || label.type !== Label) return null;
return Object.assign({}, props, {children: [R.createElement(Tabs, {key: "tabs", own: own, game: game, label: label})].concat(out)});
}
function Tabs(p) {
listen();
log("bar" + ORDER, "tabs shown: " + ORDER.join(", "));
return ORDER.map(function (id) {
var b = p.own[id], more = {};
if (typeof S.gap === "number") more.style = [p.game.props.style, {marginRight: S.gap}];
if (!b) {
b = p.game;
more.name = PRE + id;
more.testID = "screen-home-space-switcher-" + id;
more.onPress = function () { return go(id, this, arguments); };
more.children = R.createElement(Label, Object.assign({}, p.label.props, {tab: id}));
}
return Object.assign({}, b, {key: id, ref: p.own[id] ? b.ref : null, props: Object.assign({}, b.props, more)});
});
}
var last = "", X = g.XMLHttpRequest;
function pull() {
var x = new X(), done = false;
function next(ms) { if (!done) { done = true; setTimeout(pull, ms); } }
x.onload = function () {
try {
var open = !!x.getResponseHeader && x.getResponseHeader("X-Open") === "1";
if (open !== still) { still = open; if (S.pic && S.pic.fx) tell(); }
if (x.status === 200 && x.responseText !== last) {
var c = JSON.parse(x.responseText);
if (last || JSON.stringify(c) !== JSON.stringify(HT.c)) { bad = 0; HT.use(c); read(); tell(); NX.log("tabs", "layout changed, " + ORDER.length + " tabs"); }
last = x.responseText;
} else if (late) { late = 0; tell(); }
} catch (e) { log("pull", "layout not used: " + e); }
next(2000);
};
x.onerror = x.ontimeout = function () { log("quiet", "the app does not answer"); next(15000); };
x.timeout = 5000;
x.open("GET", "http://127.0.0.1:8097/live" + (bad ? "/bad" : ""));
x.send();
}
function longer(styles) {
for (var i = 0; i < faded.length; i++) if (faded[i][0] === styles) return faded[i][1];
var first = styles.fadeIn0 && styles.fadeIn0.opacity, focus = first && first._parent, out = styles;
if (focus && typeof focus.interpolate === "function") {
out = Object.assign({}, styles);
for (var n = 0; n < MAX; n++)
out["fadeIn" + n] = {opacity: focus.interpolate({inputRange: [n - 1, n, n + 1], outputRange: [0, 1, 0], extrapolate: "clamp"})};
}
faded.unshift([styles, out]);
faded.length = Math.min(faded.length, 6);
return out;
}
function tile(p) {
if (typeof p.index !== "number" || !p.experience) return null;
var next = null, bars = p.barContainerStyle, key = "barOpacity" + p.index;
if (p.animatedStyles) next = Object.assign({}, p, {animatedStyles: longer(p.animatedStyles)});
if (bars && !bars[key]) {
bars = Object.assign({}, bars);
bars[key] = {opacity: 0};
next = Object.assign({}, next || p, {barContainerStyle: bars});
}
return next;
}
function shoulder(step, press) {
var out = function () {
if (Date.now() - moved < 300) return undefined;
var at = ORDER.indexOf(current === "media" ? "media" : HT.on || "game");
if (at === -1 || !raw.game || !raw.media) return press.apply(this, arguments);
var to = ORDER[at + step];
if (!to) return undefined;
moved = Date.now();
return go(to, this, arguments);
};
out.tabs = true;
return out;
}
function keys(p) {
var next = null;
["onLKeyDown", "onRKeyDown"].forEach(function (k, i) {
if (typeof p[k] !== "function" || p[k].tabs) return;
next = next || Object.assign({}, p);
next[k] = shoulder(i ? 1 : -1, p[k]);
});
return next;
}
if (R && R.Component && ORDER.indexOf("game") !== -1 && ORDER.indexOf("media") !== -1) NX.elements(function (type, p) {
var n = p.name;
if (typeof n !== "string" || n.indexOf("space-switcher") !== 0) return tile(p) || keys(p);
if (n === "space-switcher") return bar(p);
n = n.slice(PRE.length);
return n === "game" || n === "media" ? button(p, n) : null;
});
if (R && X) setTimeout(pull, 3000);
NX.log("tabs", "ready, " + ORDER.length + " tabs, react " + !!R);
})(typeof globalThis !== "undefined" ? globalThis : this);
