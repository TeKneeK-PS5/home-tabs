if (!HT.on) remember(list.filter(function (t) { return !t || rowOf(t.titleId, space) === space; }), space);
list = pick(list, space);
hiddenFirst[space] = list[0] !== source[0];
if (!folders.length || HT.on && space === SPACE) return fitRow(list.slice(), space, TC.max || 36);
