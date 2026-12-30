
/* Home Tabs, GPL-3 */
(function (g) {
var NX = g.__nexhen, HT = g.__homeTabs;
if (!NX || !HT) return;
var C, S, NAME, ORDER, PRE = "space-switcher-", MAX = 62;
var broken = {}, said = {}, hear = [], faded = [], raw = {}, current = "game", moved = 0, bad = 0, late = 0, R = NX.react();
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
function Safe(p) { R.Component.call(this, p); this.state = {}; }
if (R && R.Component) {
Safe.prototype = Object.create(R.Component.prototype);
Safe.getDerivedStateFromError = function () { bad = 1; log("bad", "text style refused"); return {no: 1}; };
Safe.prototype.render = function () { return this.props[this.state.no ? "plain" : "own"]; };
}
function Label(p) {
listen();
var text = p.text, base = text.props.style, name = NAME[p.tab];
var lit = p.lit && (p.tab === "media" || (HT.on || "game") === p.tab);
function make(more) {
if (name) more.children = more.accessibilityLabel = name;
return Object.assign({}, text, {props: Object.assign({}, text.props, more)});
}
var art = S.pic && S.pic[p.tab], v = art && S.pic.v, own, Img;
if (art) try { Img = HT.img(); } catch (e) { }
if (art && !Img) { late = 1; art = 0; }
if (art && broken[v]) { bad = 1; art = 0; }
/* a name drawn as a picture: it takes the room of the text line, its glow hangs over */
if (art) own = R.createElement(Img, {source: {uri: "http://127.0.0.1:8097/pic/" + v + "-" + p.tab + "-" + (lit ? 1 : 0)},
style: {width: art[0], height: art[1], marginHorizontal: -art[2], marginVertical: (48 - art[1]) / 2, opacity: lit ? 1 : typeof S.dim === "number" ? S.dim : 0.6},
accessibilityLabel: name,
onLoad: function () { log("shown" + v, "name pictures shown"); },
onError: function () { log("broken" + v, "name pictures failed"); if (!broken[v]) { broken[v] = bad = 1; tell(); } }});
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
