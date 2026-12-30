/* Home Tabs - name, add and arrange the PS5 home screen's tabs from a page on your phone.
 * Needs nexHEN. SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#ifndef HOST
#include <sys/sysctl.h>
#include <sys/user.h>
#endif
#include "../third_party/sqlite3.h"
#include "page.h"
#include "fonts.h"
#include "patch.h"

#define VERSION "0.3.1"
#define PORT 8097
#ifdef HOST
#define SETTLE 3
#else
#define SETTLE 40 /* nexHEN gives up on a home screen that ends within 30 s of loading */
#endif

#ifndef TRY_SECONDS
#define TRY_SECONDS 15
#endif
static char g_root[256]; /* "" on the console; a folder in the tests */
static const char *full(const char *p, char *b, size_t n) { snprintf(b, n, "%s%s", g_root, p); return b; }
#define P(x) full(x, (char[512]){0}, 512)
#define LIVE_ELF "/user/data/nexHEN/assets/shellui.elf"
#define DIR_ "/data/home-tabs"
#define STOCK DIR_ "/stock.elf"
#define CONFIG DIR_ "/config.json"
#define OFF DIR_ "/off"
#define LOG_ DIR_ "/log.txt"
#define APP_DB "/system_data/priv/mms/app.db"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_note[256] = "Starting";
static bool g_works, g_stale, g_want_restart;
static long g_shell_seen, g_restart_at;
static bool g_gave_up;
static long g_live_at; /* when the home screen last asked for the layout */
static int g_shell;
/* a layout being tried out: only in memory, so a home screen that cannot take it comes back without it */
static int g_pics; /* pictures the home screen took since the last change */
static char *g_try; static long g_try_until; static bool g_try_bad, g_try_sent, g_refused; /* refused: the home screen would not draw our text style */
static int pic_clean(long long also);
static void try_end(void) { free(g_try); g_try = NULL; }
static long g_check_at, g_check_off; /* when to look whether nexHEN loaded our script, and where its log was */
static char g_open[16]; /* the app that keeps the home screen from restarting */

static long now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)t.tv_sec; }

static bool live_now(void) { return g_live_at && now() - g_live_at < 9; }

static void say(const char *f, ...)
{
    char m[400]; va_list a; va_start(a, f); vsnprintf(m, sizeof m, f, a); va_end(a);
    printf("[home-tabs] %s\n", m); fflush(stdout);
    struct stat st;
    FILE *o = fopen(P(LOG_), stat(P(LOG_), &st) == 0 && st.st_size > 100000 ? "w" : "a");
    if (o) { time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char d[32]; strftime(d, sizeof d, "%m-%d %H:%M:%S", &tm); fprintf(o, "%s %s\n", d, m); fclose(o); }
}
static void note(const char *s) { if (strcmp(g_note, s)) { snprintf(g_note, sizeof g_note, "%s", s); say("%s", s); } }

static char *slurp(const char *path, size_t *n, size_t max)
{
    int fd = open(path, O_RDONLY); struct stat st;
    if (fd < 0) return NULL;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || (size_t)st.st_size > max) { close(fd); return NULL; }
    char *b = malloc((size_t)st.st_size + 1); size_t u = 0;
    while (b && u < (size_t)st.st_size) { ssize_t r = read(fd, b + u, (size_t)st.st_size - u); if (r < 0 && errno == EINTR) continue; if (r <= 0) break; u += (size_t)r; }
    close(fd);
    if (b && u != (size_t)st.st_size) { free(b); return NULL; }
    if (b) { b[u] = 0; *n = u; }
    return b;
}
/* written beside and renamed, so nobody ever reads half a file */
static bool spill(const char *path, const char *b, size_t n)
{
    char tmp[600]; snprintf(tmp, sizeof tmp, "%s.ht-new", path);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0777); size_t u = 0;
    if (fd < 0) return false;
    while (u < n) { ssize_t r = write(fd, b + u, n - u); if (r < 0 && errno == EINTR) continue; if (r <= 0) break; u += (size_t)r; }
    bool ok = u == n && fsync(fd) == 0;
    ok = close(fd) == 0 && ok;
    chmod(tmp, 0777);
    if (ok && rename(tmp, path) == 0) return true;
    unlink(tmp);
    return false;
}

static const char DEFAULT_CONFIG[] =
    "{\"tabs\":[{\"id\":\"game\",\"name\":\"\"},{\"id\":\"media\",\"name\":\"\"},{\"id\":\"t1\",\"name\":\"Homebrew\"}],"
    "\"apps\":{},\"brew\":\"t1\",\"ps4\":\"\",\"max\":36,\"style\":{}}";
static char *config(void)
{
    size_t n; char *c = slurp(P(CONFIG), &n, 60000);
    if (c && json_object_ok(c, n)) return c;
    free(c);
    return strdup(DEFAULT_CONFIG);
}
static bool is_on(void) { return access(P(CONFIG), F_OK) == 0 && access(P(OFF), F_OK) != 0; }

/* ---- the home screen's process ---- */
static int shell_pid(void)
{
#ifdef HOST
    size_t n; char *t = slurp(P("/shell.pid"), &n, 64); int p = t ? atoi(t) : -1; free(t); return p;
#else
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}, found = -1; size_t size = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0)) return -1;
    size += size / 4;
    char *b = malloc(size);
    if (b && !sysctl(mib, 4, b, &size, NULL, 0))
        for (char *p = b; p < b + size;) {
            const struct kinfo_proc *k = (const struct kinfo_proc *)p;
            if (k->ki_structsize <= 0) break;
            p += k->ki_structsize;
            if (!strcmp(k->ki_comm, "SceShellUI")) found = k->ki_pid;
        }
    free(b);
    return found;
#endif
}
static bool shell_end(int pid)
{
#ifdef HOST
    char t[32]; snprintf(t, sizeof t, "%d", pid + 2); return spill(P("/shell.pid"), t, strlen(t));
#else
    return pid > 0 && kill(pid, SIGKILL) == 0;
#endif
}

/* ---- keeping the file changed ---- with g_lock held; true when the file was written */
static bool keep(void)
{
    char why[200] = ""; size_t n = 0, sn = 0; long room;
    char *live = slurp(P(LIVE_ELF), &n, 16 << 20), *stock = NULL, *want = NULL, *cfg = NULL;
    bool wrote = false;
    if (!live) { g_works = false; note("nexHEN has not been loaded on this console yet"); return false; }
    bool ours = patch_present(live, n);
    if (!ours) {
        if (!patch_supported(live, n, why, sizeof why)) { g_works = false; char m[250]; snprintf(m, sizeof m, "Left alone: %s", why); note(m); goto out; }
        char *old = slurp(P(STOCK), &sn, 16 << 20);
        if (!old || sn != n || memcmp(old, live, n)) { if (!spill(P(STOCK), live, n)) { free(old); g_works = false; note("The original could not be saved, so nothing was changed"); goto out; } say("saved nexHEN's original file"); }
        free(old);
    }
    stock = slurp(P(STOCK), &sn, 16 << 20);
    if (!stock || !patch_supported(stock, sn, why, sizeof why)) { g_works = false; note("The original nexHEN file is missing. Restart the PS5 and load nexHEN again"); goto out; }
    g_works = true;
    if (!is_on()) {
        if (ours) { wrote = spill(P(LIVE_ELF), stock, sn); note(wrote ? "Tabs are off" : "The original could not be put back"); }
        else note(g_gave_up ? "The home screen restarted by itself, so the tabs were turned off" : "Tabs are off");
        goto out;
    }
    cfg = config();
    want = patch_make(stock, sn, cfg, &room, why, sizeof why);
    if (!want) { note(why); goto out; }
    if (n == sn && !memcmp(live, want, n)) { note("Tabs are on"); goto out; }
    wrote = spill(P(LIVE_ELF), want, sn);
    note(wrote ? "Tabs are on" : "The file could not be written");
out:
    free(live); free(stock); free(want); free(cfg);
    return wrote;
}

#define DAEMON_LOG "/user/data/nexHEN/logs/daemon.txt"
#define SHELL_LOG "/user/data/nexHEN/logs/shellui.txt"
static long file_size(const char *p) { struct stat st; return stat(p, &st) == 0 ? (long)st.st_size : 0; }
/* nexHEN put a home screen script into this process, but its log has no word from ours */
static bool loaded_without_us(int pid)
{
    size_t n, k; char want[64]; snprintf(want, sizeof want, "Injected into SceShellUI pid %d\n", pid);
    char *d = slurp(P(DAEMON_LOG), &n, 8 << 20), *l = slurp(P(SHELL_LOG), &k, 32 << 20);
    bool in = d && strstr(d, want) != NULL;
    size_t off = l && (long)k >= g_check_off ? (size_t)g_check_off : 0;
    bool ours = l && strstr(l + off, " tabs, react ") != NULL;
    free(d); free(l);
    return in && !ours;
}
/* a game or app is open: ending the home screen now could take it down */
static bool app_open(void)
{
    DIR *d = opendir(P("/mnt/sandbox")); struct dirent *e; g_open[0] = 0;
    while (d && !g_open[0] && (e = readdir(d)))
        if (strlen(e->d_name) >= 9 && isupper((unsigned char)e->d_name[0]) && isdigit((unsigned char)e->d_name[8]) && strncmp(e->d_name, "NPXS", 4))
            snprintf(g_open, sizeof g_open, "%.9s", e->d_name);
    if (d) closedir(d);
    return g_open[0] != 0;
}

static void *watch(void *unused)
{
    (void)unused;
    struct stat was = {0}; long started = now(), tick = -1;
    for (;;) {
        struct stat st;
        bool have = stat(P(LIVE_ELF), &st) == 0;
        if (have && (st.st_mtim.tv_sec != was.st_mtim.tv_sec || st.st_mtim.tv_nsec != was.st_mtim.tv_nsec || st.st_size != was.st_size || st.st_ino != was.st_ino)) {
            pthread_mutex_lock(&g_lock);
            long log = file_size(P(SHELL_LOG));
            if (keep() && is_on()) { g_check_at = now() + SETTLE + 5; g_check_off = log; }
            pthread_mutex_unlock(&g_lock);
            if (stat(P(LIVE_ELF), &was)) memset(&was, 0, sizeof was);
        }
        if (!have && !was.st_size) { pthread_mutex_lock(&g_lock); note("nexHEN has not been loaded on this console yet"); pthread_mutex_unlock(&g_lock); }
        long t = now();
        if (t != tick) {
            tick = t;
            int pid = shell_pid();
            /* when a home screen crashes, the console's own cleanup can take this empty system folder with it,
             * and no home screen starts without it */
            struct stat u, b;
            if (stat(P("/user"), &u) == 0 && S_ISDIR(u.st_mode) && stat(P("/user/bgft"), &b) != 0 && errno == ENOENT && mkdir(P("/user/bgft"), 0770) == 0) {
                chmod(P("/user/bgft"), 0770); say("put the missing folder /user/bgft back");
            }
            pthread_mutex_lock(&g_lock);
            if (pid > 0 && pid != g_shell) {
                /* it ended soon after we restarted it: nexHEN gives up on it now, and so do we */
                if (g_shell && g_restart_at && t - g_shell_seen < 60 && t - g_restart_at < 180 && !g_want_restart && is_on()) {
                    int fd = open(P(OFF), O_CREAT | O_WRONLY, 0666); if (fd >= 0) close(fd);
                    g_gave_up = true; keep(); keep();
                }
                if (g_shell && g_try) { try_end(); g_try_bad = true; say("The home screen ended while a layout was being tried"); }
                g_shell = pid; g_shell_seen = t; g_live_at = 0; g_refused = false;
            }
            if (g_check_at && t >= g_check_at && pid > 0 && t - g_shell_seen >= SETTLE) {
                g_check_at = 0;
                if (is_on() && loaded_without_us(pid)) { g_stale = g_want_restart = true; say("nexHEN was faster, so the home screen restarts once"); }
            }
            if (g_want_restart && pid > 0 && t - g_shell_seen >= SETTLE && !app_open()) {
                g_want_restart = false;
                if (shell_end(pid)) { g_restart_at = t; g_open[0] = 0; g_stale = false; g_check_at = 0; say("home screen restarted"); g_shell = 0; }
                else note("The home screen could not be restarted");
            }
            pthread_mutex_unlock(&g_lock);
        }
        usleep(t - started < 300 ? 30000 : 500000);
    }
    return NULL;
}

/* ---- the page ---- */
typedef struct { char *p; size_t n, cap; } buf_t;
static void put(buf_t *b, const char *s, size_t n)
{
    if (b->n + n + 1 > b->cap) { size_t c = (b->n + n + 1) * 2; char *p = realloc(b->p, c); if (!p) return; b->p = p; b->cap = c; }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
static void putf(buf_t *b, const char *f, ...) { char m[1000]; va_list a; va_start(a, f); int n = vsnprintf(m, sizeof m, f, a); va_end(a); if (n > 0) put(b, m, (size_t)n < sizeof m ? (size_t)n : sizeof m - 1); }
static void puts_json(buf_t *b, const char *s)
{
    put(b, "\"", 1);
    for (; s && *s; s++) { unsigned char c = (unsigned char)*s; if (c == '"' || c == '\\') { put(b, "\\", 1); put(b, s, 1); } else if (c < 32) putf(b, "\\u%04x", c); else put(b, s, 1); }
    put(b, "\"", 1);
}
static bool send_all(int fd, const char *b, size_t n) { while (n) { ssize_t r = send(fd, b, n, MSG_NOSIGNAL); if (r < 0 && errno == EINTR) continue; if (r <= 0) return false; b += r; n -= (size_t)r; } return true; }
static void reply(int fd, int code, const char *type, const char *extra, const char *b, size_t n)
{
    char h[500]; int l = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n%s\r\n",
        code, code == 200 ? "OK" : "Error", type, n, extra ? extra : "Cache-Control: no-store\r\n");
    if (send_all(fd, h, (size_t)l)) send_all(fd, b, n);
}
static void reply_error(int fd, int code, const char *m) { buf_t b = {0}; put(&b, "{\"error\":", 9); puts_json(&b, m); put(&b, "}", 1); if (b.p) reply(fd, code, "application/json", NULL, b.p, b.n); free(b.p); }

static sqlite3 *db_open(void)
{
    sqlite3 *db = NULL;
    if (sqlite3_open_v2(P(APP_DB), &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) { sqlite3_close(db); return NULL; }
    sqlite3_busy_timeout(db, 3000);
    return db;
}
static bool title_ok(const char *s) { if (strlen(s) != 9) return false; for (int i = 0; i < 9; i++) if (i < 4 ? !isupper((unsigned char)s[i]) : !isdigit((unsigned char)s[i])) return false; return true; }

static void api_apps(int fd)
{
    sqlite3 *db = db_open(); sqlite3_stmt *q = NULL; buf_t b = {0};
    if (!db || sqlite3_prepare_v2(db, "SELECT titleId, titleName, categoryType FROM tbl_contentinfo WHERE titleId NOT LIKE 'NPXS%' OR titleId IN ('NPXS40074','NPXS40075') ORDER BY titleName COLLATE NOCASE", -1, &q, NULL) != SQLITE_OK) { sqlite3_close(db); reply_error(fd, 500, "The app list could not be read"); return; }
    put(&b, "[", 1);
    for (int i = 0; sqlite3_step(q) == SQLITE_ROW;) {
        const char *id = (const char *)sqlite3_column_text(q, 0), *name = (const char *)sqlite3_column_text(q, 1);
        if (!id || !title_ok(id)) continue;
        putf(&b, "%s{\"id\":\"%s\",\"media\":%s,\"name\":", i++ ? "," : "", id, sqlite3_column_int64(q, 2) & 0x10000 ? "true" : "false");
        puts_json(&b, name && *name ? name : id); put(&b, "}", 1);
    }
    put(&b, "]", 1);
    sqlite3_finalize(q); sqlite3_close(db);
    if (b.p) reply(fd, 200, "application/json", NULL, b.p, b.n);
    free(b.p);
}
static void api_icon(int fd, const char *id)
{
    char path[400] = ""; sqlite3 *db; sqlite3_stmt *q = NULL;
    if (!title_ok(id)) { reply_error(fd, 404, "no such app"); return; }
    snprintf(path, sizeof path, "%s/icons/%s.png", P(DIR_), id); /* our own icon for it, if there is one */
    if (access(path, R_OK)) path[0] = 0;
    size_t l = 0, n = 0; char *b = path[0] ? slurp(path, &n, 8 << 20) : NULL;
    if (b) goto send;
    if ((db = db_open()) && sqlite3_prepare_v2(db, "SELECT icon0Info FROM tbl_contentinfo WHERE titleId = ?1", -1, &q, NULL) == SQLITE_OK) {
        sqlite3_bind_text(q, 1, id, -1, SQLITE_STATIC);
        if (sqlite3_step(q) == SQLITE_ROW && sqlite3_column_text(q, 0)) snprintf(path, sizeof path, "%s", sqlite3_column_text(q, 0));
    }
    sqlite3_finalize(q); sqlite3_close(db);
    char *x = strchr(path, '?'); if (x) *x = 0;
    l = strlen(path);
    if (l > 4 && !strcmp(path + l - 4, ".dds")) strcpy(path + l - 4, ".png");
    if (l > 4 && !strcmp(path + l - 4, ".png") && !strstr(path, "..")) b = slurp(P(path), &n, 8 << 20);
    if (!b) { snprintf(path, sizeof path, "/user/appmeta/%s/icon0.png", id); b = slurp(P(path), &n, 8 << 20); }
send:;
    const char *type = !b || n < 16 ? NULL : !memcmp(b, "\211PNG", 4) ? "image/png" : !memcmp(b, "\377\330\377", 3) ? "image/jpeg" : !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4) ? "image/webp" : NULL;
    if (type) reply(fd, 200, type, "Cache-Control: private, max-age=600\r\n", b, n); else reply_error(fd, 404, "no picture");
    free(b);
}
static void api_state(int fd)
{
    buf_t b = {0}; char why[200] = ""; size_t sn; long room = 0;
    pthread_mutex_lock(&g_lock);
    char *c = config(), *stock = slurp(P(STOCK), &sn, 16 << 20);
    if (stock) free(patch_make(stock, sn, c, &room, why, sizeof why));
    long left = g_want_restart ? SETTLE - (now() - g_shell_seen) : 0;
    putf(&b, "{\"version\":\"" VERSION "\",\"works\":%s,\"on\":%s,\"stale\":%s,\"restarting\":%s,\"live\":%s,\"trying\":%ld,\"tryfailed\":%s,\"refused\":%s,\"pics\":%d,\"wait\":%ld,\"open\":\"%s\",\"room\":%ld,\"note\":", g_works ? "true" : "false", is_on() ? "true" : "false",
        g_stale ? "true" : "false", g_want_restart ? "true" : "false", live_now() ? "true" : "false", g_try && g_try_until > now() ? g_try_until - now() : 0L, g_try_bad ? "true" : "false", g_refused ? "true" : "false", g_pics, left > 0 ? left : 0, g_want_restart ? g_open : "", room);
    puts_json(&b, g_note); put(&b, ",\"config\":", 10); put(&b, c, strlen(c)); put(&b, "}", 1);
    pthread_mutex_unlock(&g_lock);
    free(c); free(stock);
    if (b.p) reply(fd, 200, "application/json", NULL, b.p, b.n);
    free(b.p);
}
/* the home screen's own question; only the console itself gets the count */
static void api_live(int fd, bool bad)
{
    struct sockaddr_in a; socklen_t l = sizeof a;
    pthread_mutex_lock(&g_lock);
    if (getpeername(fd, (struct sockaddr *)&a, &l) == 0 && a.sin_addr.s_addr == htonl(INADDR_LOOPBACK)) { g_live_at = now(); g_refused = bad; if (bad && g_try && g_try_sent) { try_end(); g_try_bad = true; } }
    if (g_try && now() >= g_try_until) try_end();
    if (g_try) g_try_sent = true;
    char *c = !is_on() ? NULL : g_try ? strdup(g_try) : config();
    pthread_mutex_unlock(&g_lock);
    if (c) reply(fd, 200, "application/json", NULL, c, strlen(c)); else reply_error(fd, 404, "off");
    free(c);
}
static void api_save(int fd, const char *body, size_t n)
{
    char why[200] = ""; size_t sn; long room = 0;
    if (n > 50000 || !json_object_ok(body, n) || !strstr(body, "\"game\"") || !strstr(body, "\"media\"")) { reply_error(fd, 400, "That layout is not valid"); return; }
    pthread_mutex_lock(&g_lock);
    char *stock = slurp(P(STOCK), &sn, 16 << 20), *made = stock ? patch_make(stock, sn, body, &room, why, sizeof why) : NULL;
    bool ok = made != NULL;
    if (!stock) snprintf(why, sizeof why, "%s", g_note);
    if (ok && !spill(P(CONFIG), body, n)) { ok = false; snprintf(why, sizeof why, "The layout could not be saved"); }
    if (ok) { unlink(P(OFF)); try_end(); g_try_bad = false; g_gave_up = false; if (keep() && !live_now()) g_stale = true; if (g_stale) g_want_restart = true; g_pics = 0; pic_clean(-1); }
    pthread_mutex_unlock(&g_lock);
    free(stock); free(made);
    if (ok) api_state(fd); else reply_error(fd, 409, why);
}
/* ---- names drawn as pictures: /data/home-tabs/pic/<version>-<tab>-<0 or 1> ---- */
#define PICS "/data/home-tabs/pic"
static bool pic_ok(const char *s)
{
    int v = 0, t = 0;
    while (isdigit((unsigned char)*s)) { s++; v++; }
    if (v < 1 || v > 12 || *s++ != '-') return false;
    while (isdigit((unsigned char)*s) || islower((unsigned char)*s)) { s++; t++; }
    return t > 0 && t < 9 && s[0] == '-' && (s[1] == '0' || s[1] == '1') && !s[2];
}
static long long pic_version(const char *cfg) { const char *p = cfg ? strstr(cfg, "\"pic\":{\"v\":") : NULL; return p ? atoll(p + 11) : -1; }
/* keeps the pictures of the saved layout, the tried one and one more; called with the lock held */
static int pic_clean(long long also)
{
    char *c = config(), dir[300]; long long a = pic_version(c), b = pic_version(g_try); int left = 0;
    free(c); snprintf(dir, sizeof dir, "%s", P(PICS));
    DIR *d = opendir(dir); struct dirent *e;
    while (d && (e = readdir(d))) {
        if (!pic_ok(e->d_name)) continue;
        long long v = atoll(e->d_name); char f[600]; snprintf(f, sizeof f, "%s/%s", dir, e->d_name);
        if (v != a && v != b && v != also) unlink(f); else left++;
    }
    if (d) closedir(d);
    return left;
}
static void api_pic_put(int fd, const char *id, const char *b, size_t n)
{
    char f[400]; const unsigned char *u = (const unsigned char *)b;
    if (!pic_ok(id) || n < 33 || memcmp(b, "\211PNG\r\n\032\n\0\0\0\rIHDR", 16)) { reply_error(fd, 400, "That is not a picture"); return; }
    unsigned w = u[16] << 24 | u[17] << 16 | u[18] << 8 | u[19], h = u[20] << 24 | u[21] << 16 | u[22] << 8 | u[23];
    if (!w || !h || w > 4096 || h > 512) { reply_error(fd, 400, "That picture is too big"); return; }
    pthread_mutex_lock(&g_lock);
    mkdir(P(PICS), 0777);
    bool ok = pic_clean(atoll(id)) < 60;
    if (ok) { snprintf(f, sizeof f, "%s/%s", P(PICS), id); ok = spill(f, b, n); }
    pthread_mutex_unlock(&g_lock);
    if (ok) reply(fd, 200, "application/json", NULL, "{}", 2); else reply_error(fd, 500, "The picture could not be saved");
}
static bool from_here(int fd) { struct sockaddr_in a; socklen_t l = sizeof a; return getpeername(fd, (struct sockaddr *)&a, &l) == 0 && a.sin_addr.s_addr == htonl(INADDR_LOOPBACK); }
static void api_pic(int fd, const char *id)
{
    char f[400]; size_t n = 0, k = 0; char *b = NULL;
    if (pic_ok(id)) { snprintf(f, sizeof f, "%s/%s", P(PICS), id); b = slurp(f, &n, 1 << 20); k = n; }
    if (!b) { reply_error(fd, 404, "no picture"); return; }
    if (from_here(fd)) g_pics++;
    reply(fd, 200, "image/png", "Cache-Control: private, max-age=86400\r\n", b, k);
    free(b);
}
static void api_font(int fd, const char *id)
{
    for (size_t i = 0; i < sizeof(FONTS) / sizeof(*FONTS); i++)
        if (!strcmp(id, FONTS[i].name)) { reply(fd, 200, "font/woff2", "Cache-Control: private, max-age=86400\r\n", (const char *)FONTS[i].data, FONTS[i].size); return; }
    reply_error(fd, 404, "no font");
}
/* shows a layout for TRY_SECONDS without saving it */
static void api_try(int fd, const char *body, size_t n)
{
    if (n == 0) { pthread_mutex_lock(&g_lock); try_end(); g_try_bad = false; pthread_mutex_unlock(&g_lock); api_state(fd); return; }
    if (n > 50000 || !json_object_ok(body, n) || !strstr(body, "\"game\"") || !strstr(body, "\"media\"")) { reply_error(fd, 400, "That layout is not valid"); return; }
    pthread_mutex_lock(&g_lock);
    bool ok = is_on() && live_now() && !g_want_restart;
    if (ok) { try_end(); g_try = strdup(body); g_try_until = now() + TRY_SECONDS; g_try_bad = g_try_sent = false; g_pics = 0; ok = g_try != NULL; }
    pthread_mutex_unlock(&g_lock);
    if (ok) api_state(fd); else reply_error(fd, 409, "Apply your tabs first and leave the PS5 on its home screen, then try again");
}
static void api_off(int fd)
{
    pthread_mutex_lock(&g_lock);
    try_end();
    int f = open(P(OFF), O_CREAT | O_WRONLY, 0666); if (f >= 0) close(f);
    if (keep()) g_stale = g_want_restart = true;
    pthread_mutex_unlock(&g_lock);
    api_state(fd);
}
/* only pages opened by address: stops other websites from reaching this one through a made-up name */
static bool host_ok(const char *req)
{
    const char *h = strcasestr(req, "\r\nHost:"); if (!h) return false;
    for (h += 7; *h == ' '; h++) {}
    if (!strncmp(h, "localhost", 9) && (h[9] == ':' || h[9] == '\r' || !h[9])) return true;
    for (; *h && *h != '\r' && *h != ':'; h++) if (!isdigit((unsigned char)*h) && *h != '.') return false;
    return true;
}
static void *serve(void *arg)
{
    int fd = (int)(intptr_t)arg; struct timeval tv = {10, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    size_t cap = 400000, n = 0, want = 0; char *r = calloc(1, cap + 1), *body = NULL;
    while (r && n < cap) {
        ssize_t k = recv(fd, r + n, cap - n, 0); if (k < 0 && errno == EINTR) continue; if (k <= 0) break;
        n += (size_t)k; r[n] = 0;
        if (!body && (body = strstr(r, "\r\n\r\n"))) { body += 4; const char *l = strcasestr(r, "\r\nContent-Length:"); want = l && l < body ? (size_t)strtoul(l + 17, NULL, 10) : 0; if (want > 390000) { body = NULL; break; } }
        if (body && (size_t)(r + n - body) >= want) break;
    }
    char m[8] = "", u[200] = "";
    if (body && (size_t)(r + n - body) >= want && sscanf(r, "%7s %199s", m, u) == 2) {
        char keep_ = body[-1]; body[-1] = 0;
        bool host = host_ok(r), marked = strcasestr(r, "\r\nX-Home-Tabs: 1") != NULL; body[-1] = keep_; body[want] = 0;
        char *qm = strchr(u, '?'); if (qm) *qm = 0;
        if (!host) reply_error(fd, 403, "Open this page by the console's IP address");
        else if (!strcmp(m, "GET")) {
            if (!strcmp(u, "/")) reply(fd, 200, "text/html; charset=utf-8", NULL, (const char *)page_html, page_html_len);
            else if (!strcmp(u, "/api/state")) api_state(fd);
            else if (!strcmp(u, "/live") || !strcmp(u, "/live/bad")) api_live(fd, u[5] != 0);
            else if (!strcmp(u, "/api/apps")) api_apps(fd);
            else if (!strncmp(u, "/icon/", 6)) api_icon(fd, u + 6);
            else if (!strncmp(u, "/pic/", 5)) api_pic(fd, u + 5);
            else if (!strncmp(u, "/font/", 6)) api_font(fd, u + 6);
            else reply_error(fd, 404, "not here");
        } else if (!strcmp(m, "POST") && marked) {
            if (!strcmp(u, "/api/save")) api_save(fd, body, want);
            else if (!strcmp(u, "/api/try")) api_try(fd, body, want);
            else if (!strcmp(u, "/api/off")) api_off(fd);
            else if (!strncmp(u, "/api/pic/", 9)) api_pic_put(fd, u + 9, body, want);
            else if (!strcmp(u, "/api/restart")) { pthread_mutex_lock(&g_lock); g_want_restart = true; pthread_mutex_unlock(&g_lock); api_state(fd); }
            else if (!strcmp(u, "/api/quit")) { reply(fd, 200, "application/json", NULL, "{}", 2); say("leaving"); close(fd); usleep(200000); _exit(0); }
            else reply_error(fd, 404, "not here");
        } else reply_error(fd, 403, "not allowed");
    }
    free(r); shutdown(fd, SHUT_RDWR); close(fd);
    return NULL;
}
/* a copy that runs already is asked to leave, so a newer one can take over */
static void replace_old(int port)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    int fd = socket(AF_INET, SOCK_STREAM, 0); char b[64];
    if (fd >= 0 && !connect(fd, (struct sockaddr *)&a, sizeof a)) {
        static const char q[] = "POST /api/quit HTTP/1.1\r\nHost: 127.0.0.1\r\nX-Home-Tabs: 1\r\nContent-Length: 0\r\n\r\n";
        send_all(fd, q, sizeof q - 1); recv(fd, b, sizeof b, 0); usleep(600000);
    }
    if (fd >= 0) close(fd);
}
#ifndef HOST
typedef struct { char head[45]; char message[3075]; } notice_t;
int sceKernelSendNotificationRequest(int, notice_t *, size_t, int);
#endif
int main(void)
{
    const char *e = getenv("HT_ROOT"), *ep = getenv("HT_PORT"); int port = ep ? atoi(ep) : PORT, one = 1;
#ifdef HOST
    if (e) snprintf(g_root, sizeof g_root, "%s", e);
#else
    (void)e;
#endif
    signal(SIGPIPE, SIG_IGN);
    mkdir(P(DIR_), 0777);
    replace_old(port);
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_ANY)};
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 16)) { say("port %d: %s", port, strerror(errno)); return 1; }
    say("Home Tabs " VERSION " on port %d", port);
    g_shell = shell_pid(); g_shell_seen = now();
    pthread_t t; pthread_create(&t, NULL, watch, NULL);
#ifndef HOST
    notice_t no; memset(&no, 0, sizeof no);
    snprintf(no.message, sizeof no.message, "Home Tabs is ready. On your phone, open this PS5's IP address with :%d", port);
    sceKernelSendNotificationRequest(0, &no, sizeof no, 0);
#endif
    for (;;) {
        int fd = accept(s, NULL, NULL);
        if (fd < 0) { if (errno != EINTR) usleep(200000); continue; }
        pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 1 << 20);
        if (pthread_create(&t, &at, serve, (void *)(intptr_t)fd)) close(fd);
        pthread_attr_destroy(&at);
    }
}
