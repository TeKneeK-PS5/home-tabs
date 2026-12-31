/* Home Tabs - puts the tab script into nexHEN's home screen part.
 * nexHEN keeps its home screen scripts as text inside shellui.elf. This edits the one for the home screen
 * and keeps its length by dropping indentation and blank lines, so nothing else in the file moves.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include "patch.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scripts.h" /* js/ as C arrays, made by the build */

typedef struct { char *p; size_t n, cap; } text_t;

static bool add(text_t *t, const char *s, size_t n)
{
    if (t->n + n + 1 > t->cap) {
        size_t cap = (t->n + n + 1) * 2;
        char *p = realloc(t->p, cap);
        if (!p) return false;
        t->p = p; t->cap = cap;
    }
    memcpy(t->p + t->n, s, n);
    t->n += n; t->p[t->n] = 0;
    return true;
}

/* the console has no memmem */
static const char *find(const char *h, size_t n, const char *s)
{
    size_t l = strlen(s); const char *e = h + n;
    while ((size_t)(e - h) >= l && (h = memchr(h, *s, (size_t)(e - h) - l + 1)) != NULL) { if (!memcmp(h, s, l)) return h; h++; }
    return NULL;
}

static int count(const char *h, size_t n, const char *s)
{
    int c = 0; const char *e = h + n;
    while ((h = find(h, (size_t)(e - h), s)) != NULL) { c++; h += strlen(s); }
    return c;
}

static const char ANCHOR_LIST[] = "function patchListRecoil(exports) {";
static const char *const ANCHORS[] = {
    "function onlyElsewhere(folder, space) {",
    "hiddenFirst[space] = isHidden(source[0]);",
    "remember(list, space);",
    "var extra = folderTitleCount();",
    "return Array.isArray(list) ? fold(list, param) : list;",
};
/* the line after the added rows code: a folder with nothing in the open tab is not shown there */
static const char GONE[] = "\nif (HT.on || folder.titles.every(function (t) { return rowOf(t, space) !== space; })) return true;";
/* names the added code uses */
static const char *const NEEDS[] = {"var LIBRARY_TITLES", "function fitRow(out, space, limit) {", "function isFolder(id)",
    "var lastFocus", "var setters", "function bump(value)", "var original = exports", "NX.elements(", "NX.react()"};

/* the home screen script: from its licence header to the next one, or the end of the text */
static bool part(const char *elf, size_t size, const char *anchor, size_t *start, size_t *length)
{
    if (count(elf, size, anchor) != 1) return false;
    const char *mid = find(elf, size, anchor), *s = NULL;
    for (const char *p = mid; p > elf && mid - p < 200000 && *p; p--)
        if (*p == '/' && p[1] == '*' && (!strncmp(p + 2, "\nCopyright", 10) || !strncmp(p + 2, "\r\nCopyright", 11))) { s = p; break; }
    if (!s) return false;
    const char *e = mid;
    for (; e < elf + size && *e; e++)
        if (*e == '/' && e + 13 < elf + size && e[1] == '*' && (!strncmp(e + 2, "\nCopyright", 10) || !strncmp(e + 2, "\r\nCopyright", 11))) break;
    *start = (size_t)(s - elf); *length = (size_t)(e - s);
    return true;
}
static bool home_part(const char *elf, size_t size, size_t *start, size_t *length)
{
    return part(elf, size, ANCHOR_LIST, start, length) && *length > 20000 && *length < 200000;
}

static bool whole_elf(const char *elf, size_t size)
{
    if (size < 64 || memcmp(elf, "\177ELF", 4)) return false;
    uint64_t shoff; uint16_t shent, shnum;
    memcpy(&shoff, elf + 40, 8); memcpy(&shent, elf + 58, 2); memcpy(&shnum, elf + 60, 2);
    return shoff + (uint64_t)shent * shnum <= size;
}

bool patch_present(const char *elf, size_t size) { return find(elf, size, "g.__homeTabs") != NULL; }

bool patch_supported(const char *elf, size_t size, char *why, size_t whylen)
{
    size_t at, n;
    if (!whole_elf(elf, size)) { snprintf(why, whylen, "nexHEN's file is not complete"); return false; }
    if (patch_present(elf, size)) { snprintf(why, whylen, "the file is changed already"); return false; }
    if (!home_part(elf, size, &at, &n)) { snprintf(why, whylen, "this nexHEN version has no home screen script Home Tabs knows"); return false; }
    for (size_t i = 0; i < sizeof(ANCHORS) / sizeof(*ANCHORS); i++)
        if (count(elf + at, n, ANCHORS[i]) != 1) { snprintf(why, whylen, "this nexHEN version is different (mark %d)", (int)i + 1); return false; }
    for (size_t i = 0; i < sizeof(NEEDS) / sizeof(*NEEDS); i++)
        if (!find(elf + at, n, NEEDS[i]) && !find(elf, size, NEEDS[i])) { snprintf(why, whylen, "this nexHEN version is different (name %d)", (int)i + 1); return false; }
    if (memchr(elf + at, '`', n)) { snprintf(why, whylen, "this nexHEN version is different (text)"); return false; }
    return true;
}

static bool swap(text_t *t, const char *old, const char *with, size_t withlen)
{
    const char *p = find(t->p, t->n, old);
    if (!p) return false;
    size_t at = (size_t)(p - t->p), o = strlen(old);
    text_t out = {0};
    bool ok = add(&out, t->p, at) && add(&out, with, withlen) && add(&out, t->p + at + o, t->n - at - o);
    free(t->p); *t = out;
    return ok;
}

static bool trim(text_t *t) { while (t->n && (t->p[t->n - 1] == '\n' || t->p[t->n - 1] == ' ')) t->p[--t->n] = 0; return true; }

/* one line without the spaces beside punctuation. Lines with a slash or backslash (patterns, comments) stay as they are,
 * and so does everything in quotes; + and - are left out, because "a + +b" needs its spaces */
static bool add_line(text_t *out, const char *s, size_t n)
{
    static const char free_[] = "=(){},;:?&|<>!";
    char q = 0; bool ok = true; size_t from = 0;
    if (!memchr(s, '/', n) && !memchr(s, '\\', n))
        for (size_t i = 0; i < n && ok; i++) {
            if (q) { if (s[i] == q) q = 0; }
            else if (s[i] == '"' || s[i] == '\'') q = s[i];
            else if (s[i] == ' ' && i && i + 1 < n && (strchr(free_, s[i - 1]) || strchr(free_, s[i + 1]))) { ok = add(out, s + from, i - from); from = i + 1; }
        }
    return ok && add(out, s + from, n - from) && add(out, "\n", 1);
}

/* the licence header stays as it is; below it, indentation and blank lines go */
static bool squeeze(text_t *out, const text_t *t)
{
    const char *body = find(t->p, t->n, "*/");
    size_t head = body ? (size_t)(body - t->p) + 2 : 0;
    bool ok = add(out, t->p, head) && add(out, "\n", 1);
    for (size_t i = head; ok && i < t->n;) {
        while (i < t->n && (t->p[i] == ' ' || t->p[i] == '\t')) i++;
        size_t e = i;
        while (e < t->n && t->p[e] != '\n') e++;
        size_t z = e;
        while (z > i && (t->p[z - 1] == '\r' || t->p[z - 1] == ' ')) z--;
        if (z > i) ok = add_line(out, t->p + i, z - i);
        i = e + 1;
    }
    return ok;
}

/* rewrites one script section at its own length: squeezed, then our text behind it */
static bool append_part(char *made, size_t size, const char *anchor, const char *ours, size_t len)
{
    size_t at, n; text_t t = {0}, out = {0};
    if (!part(made, size, anchor, &at, &n)) return false;
    bool ok = add(&t, made + at, n) && squeeze(&out, &t) && add(&out, ours, len) && out.n + 2 <= n;
    if (ok) { memset(made + at, ' ', n); memcpy(made + at, out.p, out.n); made[at + n - 1] = '\n'; }
    free(t.p); free(out.p);
    return ok;
}
/* the page under a highlighted app is its own program. nexHEN runs its core and its names script in it: our script goes
 * behind the core, which has room, and is started by the names script, which only runs there and in the quick menu.
 * Without them a tab's wallpaper only shows until that page opens */
static void add_hub(char *made, size_t size)
{
    static const char start[] = "(function(g){g.__nexhen&&g.__nexhen.hub&&g.__nexhen.hub()})(typeof globalThis!==\"undefined\"?globalThis:this);\n";
    if (append_part(made, size, "var NX = g.__nexhen = {};", (const char *)js_hub, js_hub_len))
        append_part(made, size, "NX.titleNames = function () {", start, sizeof start - 1);
}

/* a tile that is only a web address has nothing to start: in the libraries it opens a page with a Start button that ends
 * in an error. Such a tile gets its address as the page to open, in the list the library reads and where nexHEN decides
 * what a press opens. Without these marks, or without the space, the libraries stay as they are */
static void add_links(char *made, size_t size)
{
    static const char mark[] = "function launchable(data) {", list[] = "report(\"items|raw\", what + \" passed through\", raw, describeItems);";
    static const char ours[] = "function webTile(d) {\n"
        "if (!d || !/^https?:/.test(d.deeplinkUri)) return d;\nvar out = d;\n"
        "[\"hubAppUri\", \"tileDeeplinkUri\"].forEach(function (k) {\n"
        "if (typeof d[k] !== \"string\" || d[k] === d.deeplinkUri) return;\n"
        "if (out === d) out = NX.copy(d);\nout[k] = d.deeplinkUri;\n});\n"
        "if (out !== d) once(\"web\", \"web tiles open their page\");\nreturn out;\n}\n"
        "function launchable(data) {\ndata = webTile(data);\n";
    static const char read[] = "if (raw && typeof raw.then === \"function\") raw = raw.then(function (r) {\n"
        "return r && Array.isArray(r.items) ? Object.assign({}, r, {items: r.items.map(webTile)}) : r;\n});\n"
        "report(\"items|raw\", what + \" passed through\", raw, describeItems);";
    size_t at, n; text_t t = {0}, out = {0};
    if (!part(made, size, mark, &at, &n) || count(made + at, n, list) != 1) return;
    if (add(&t, made + at, n) && swap(&t, mark, ours, sizeof ours - 1) && swap(&t, list, read, sizeof read - 1) && squeeze(&out, &t) && out.n + 2 <= n) {
        memset(made + at, ' ', n); memcpy(made + at, out.p, out.n); made[at + n - 1] = '\n';
    }
    free(t.p); free(out.p);
}

static char *make(const char *elf, size_t size, const char *config, long *room, char *why, size_t whylen)
{
    size_t at, n;
    *room = 0;
    if (!patch_supported(elf, size, why, whylen) || !home_part(elf, size, &at, &n)) return NULL;
    text_t t = {0}, rows = {0}, out = {0};
    char *made = NULL;
    bool ok = add(&t, elf + at, n) && add(&rows, (const char *)js_rows, js_rows_len) && swap(&rows, "@CONFIG@", config, strlen(config)) && trim(&rows) && add(&rows, GONE, sizeof(GONE) - 1)
        && swap(&t, ANCHORS[0], rows.p, rows.n) && swap(&t, ANCHORS[1], "", 0) && swap(&t, ANCHORS[2], (const char *)js_fold, js_fold_len)
        && swap(&t, ANCHORS[3], "var extra = folderTitleCount() + 100;", 37);
    static const char last[] = "if (Array.isArray(list)) list = gather(list, get(original(param === SPACE ? \"media\" : SPACE)), param);\n"
                               "return Array.isArray(list) ? fold(list, param) : list;";
    ok = ok && swap(&t, ANCHORS[4], last, sizeof(last) - 1);
    if (!ok) { snprintf(why, whylen, "out of memory"); goto done; }

    ok = squeeze(&out, &t) && add(&out, (const char *)js_tabs, js_tabs_len);
    if (!ok) { snprintf(why, whylen, "out of memory"); goto done; }
    *room = (long)n - (long)out.n - 2;
    if (*room < 0) { snprintf(why, whylen, "The layout is %ld characters too long. Use fewer or shorter tab names.", -*room); goto done; }
    made = malloc(size);
    if (!made) { snprintf(why, whylen, "out of memory"); goto done; }
    memcpy(made, elf, size);
    memset(made + at, ' ', n);
    memcpy(made + at, out.p, out.n);
    made[at + n - 1] = '\n';
    add_hub(made, size);
    add_links(made, size);
done:
    free(t.p); free(rows.p); free(out.p);
    return made;
}

/* empties one list in the layout: "apps":{...} becomes "apps":{} */
bool drop_list(char *s, const char *key)
{
    char *a = strstr(s, key); bool in = false;
    if (!a) return false;
    char *e = a += strlen(key);
    for (; *e && (in || *e != '}'); e++) { if (*e == '\\' && e[1]) e++; else if (*e == '"') in = !in; }
    memmove(a, e, strlen(e) + 1);
    return true;
}
/* long app and icon lists do not have to fit: the home screen gets them from the app a moment after it starts */
char *patch_make(const char *elf, size_t size, const char *config, long *room, char *why, size_t whylen)
{
    static const char *const KEYS[] = {"\"apps\":{", "\"icons\":{", "\"walls\":{"};
    char *s = strdup(config);
    if (!s) { *room = 0; snprintf(why, whylen, "out of memory"); return NULL; }
    drop_list(s, PAGE_ONLY);
    char *made = make(elf, size, s, room, why, whylen);
    for (int i = 0; !made && *room < 0 && i < 3; i++)
        if (drop_list(s, KEYS[i])) { made = make(elf, size, s, room, why, whylen); if (made) why[0] = 0; }
    free(s);
    return made;
}

/* ---- JSON check ---- */
typedef struct { const char *p, *e; int depth; } js_t;
static void ws(js_t *j) { while (j->p < j->e && (*j->p == ' ' || *j->p == '\n' || *j->p == '\r' || *j->p == '\t')) j->p++; }
static bool str(js_t *j)
{
    if (j->p >= j->e || *j->p != '"') return false;
    for (j->p++; j->p < j->e; j->p++) {
        unsigned char c = (unsigned char)*j->p;
        if (c == '"') { j->p++; return true; }
        if (c < 32 || c > 126) return false;
        if (c == '\\') {
            if (++j->p >= j->e) return false;
            if (*j->p == 'u') {
                for (int i = 0; i < 4; i++) if (++j->p >= j->e || !strchr("0123456789abcdefABCDEF", *j->p) || !*j->p) return false;
            } else if (!*j->p || !strchr("\"\\/bfnrt", *j->p)) return false;
        }
    }
    return false;
}
static bool value(js_t *j)
{
    ws(j);
    if (j->p >= j->e || ++j->depth > 8) return false;
    char c = *j->p; bool ok = false;
    if (c == '"') ok = str(j);
    else if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        j->p++; ws(j);
        if (j->p < j->e && *j->p == close) { j->p++; ok = true; }
        else for (;;) {
            if (c == '{') { ws(j); if (!str(j)) break; ws(j); if (j->p >= j->e || *j->p++ != ':') break; }
            if (!value(j)) break;
            ws(j);
            if (j->p >= j->e) break;
            char d = *j->p++;
            if (d == close) { ok = true; break; }
            if (d != ',') break;
        }
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        if (c == '-') j->p++;
        const char *s = j->p; int dots = 0;
        while (j->p < j->e && ((*j->p >= '0' && *j->p <= '9') || (*j->p == '.' && !dots++))) j->p++;
        ok = j->p > s && *s != '.' && j->p[-1] != '.' && !(*s == '0' && j->p - s > 1 && s[1] != '.');
    } else {
        const char *w[] = {"true", "false", "null"};
        for (int i = 0; i < 3 && !ok; i++) {
            size_t l = strlen(w[i]);
            if ((size_t)(j->e - j->p) >= l && !memcmp(j->p, w[i], l)) { j->p += l; ok = true; }
        }
    }
    j->depth--;
    return ok;
}
bool json_object_ok(const char *text, size_t length)
{
    js_t j = {text, text + length, 0};
    ws(&j);
    if (j.p >= j.e || *j.p != '{' || !value(&j)) return false;
    ws(&j);
    return j.p == j.e && !strstr(text, "*/") && !strstr(text, "__proto__");
}
