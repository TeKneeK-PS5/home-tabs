if (!HT.on) remember(list.filter(function (t) { return !t || (!isLib(t) || t.titleId === LIBRARY_TITLES[space]) && rowOf(t.titleId, space) === space; }), space);
list = pick(list, space);
hiddenFirst[space] = list[0] !== source[0];
var homeTileLimit = function () { return TC.max || 36; };
if (!folders.length) return fitRow(list.slice(), space, TC.max || 36);
