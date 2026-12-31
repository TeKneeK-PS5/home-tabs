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
#include "at9js.h"
#include "patch.h"

#define VERSION "1.0.5"
#define PICS_MAX 900 /* a name: 0 other tab, 1 open tab, 2 to 99 its moving parts. Tab "fx": 0 the movement itself as JSON, 1 and up shared pictures */
#define PORT 8097
#ifdef HOST
#define SETTLE 3
#define GAP 6
#else
#define SETTLE 40 /* nexHEN gives up on a home screen that ends within 30 s of loading */
#define GAP 120 /* between two of our restarts: 42 s apart crashed a console while nexHEN was still attaching */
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
static bool g_moving; /* this home screen fetched the movement, so it may be playing it */
/* a layout being tried out: only in memory, so a home screen that cannot take it comes back without it */
static int g_pics; /* pictures the home screen took since the last change */
static char *g_try; static long g_try_until; static bool g_try_bad, g_try_sent, g_refused; /* refused: the home screen would not draw our text style */
static int pic_clean(long long also);
static void try_end(void) { free(g_try); g_try = NULL; }
static long g_check_at, g_check_off; /* when to look whether nexHEN loaded our script, and where its log was */
static bool g_app_open; /* a game or app is loaded, in front or paused. Looked at once a second */
static bool g_in_front; /* it is on the screen, so moving names rest */
static unsigned g_home; /* the PS5's number for the home screen, another one after each home screen restart */
static char g_open[16]; /* the app that keeps the home screen from restarting */

static long now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long)t.tv_sec; }

static long gap_left(void) { long n = g_restart_at ? GAP - (now() - g_restart_at) : 0; return n > 0 ? n : 0; }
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

/* ---- when the home screen crashes while names move ----
 * the console writes a small report for every crash; ours are the fresh ones that name the home screen */
#define REPORTS "/system_data/priv/error/history"
static bool shell_crashed(void)
{
    DIR *d = opendir(P(REPORTS)); struct dirent *e; bool yes = false; char f[600]; struct stat s; time_t t = time(NULL);
    while (d && !yes && (e = readdir(d))) {
        size_t n; char *b;
        snprintf(f, sizeof f, "%s/%s", P(REPORTS), e->d_name);
        if (e->d_name[0] == '.' || stat(f, &s) || !S_ISREG(s.st_mode) || s.st_size > 4000 || t - s.st_mtime > 60 || t - s.st_mtime < -60) continue;
        if ((b = slurp(f, &n, 4000))) { yes = strstr(b, "\"NPXS40087\"") && strstr(b, "CE-108262-9"); /* an app that would not start is filed under the same name */ free(b); }
    }
    if (d) closedir(d);
    return yes;
}
/* takes the movement out of the saved layout, so a crash cannot come back by itself; with g_lock held */
static bool g_calmed;
static bool calm_down(void)
{
    char *c = config(), *a = c ? strstr(c, ",\"fx\":1") : NULL; bool ok = false;
    if (a) { memmove(a, a + 7, strlen(a + 7) + 1); ok = spill(P(CONFIG), c, strlen(c)); }
    free(c);
    return ok;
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

#ifdef HOST
static void front(unsigned *id, unsigned *game, unsigned *home) /* the tests write the numbers in a file */
{
    *id = 0x4007; *game = *home = 0; FILE *f = fopen(P("/front"), "r");
    if (f) { if (fscanf(f, "%x %x %x", id, game, home) < 2) *id = *game = *home = 0; fclose(f); }
}
#else
int sceSystemServiceGetAppIdOfRunningBigApp(void);
int sceSystemServiceGetAppFocusedAppStatus(void *);
int sceKernelGetAppInfo(int pid, void *);
static void front(unsigned *id, unsigned *game, unsigned *home)
{
    static unsigned a[1024]; /* the first number is the app on the screen; the rest is not ours to read */
    memset(a, 0, sizeof a);
    *id = sceSystemServiceGetAppFocusedAppStatus(a) == 0 ? a[0] : 0;
    int g = g_app_open ? sceSystemServiceGetAppIdOfRunningBigApp() : 0;
    *game = g > 0 ? (unsigned)g : 0;
    memset(a, 0, sizeof a);
    *home = g_shell > 0 && sceKernelGetAppInfo(g_shell, a) == 0 ? a[0] : 0;
}
#endif
/* with a game paused behind the home screen this is false. When the console does not say, any loaded app counts */
static bool in_front(void)
{
    unsigned id, game, home; front(&id, &game, &home);
    if (home && home != g_home) say("the home screen is app %x", home);
    if (home) g_home = home;
    if (!g_app_open) { if (id && !g_home) g_home = id; return false; }
    if (!id) return true;
    return g_home ? id != g_home : !game || id == game;
}

#ifdef HOST
static void tell(const char *s) { say("notice: %s", s); }
#else
typedef struct { char unused[45]; char message[3075]; } notice_t;
int sceKernelSendNotificationRequest(int, notice_t *, size_t, int);
static void tell(const char *s) { static notice_t n; memset(&n, 0, sizeof n); snprintf(n.message, sizeof n.message, "%s", s); sceKernelSendNotificationRequest(0, &n, sizeof n, 0); }
#endif

#define THEME_ACTIVE "/data/ps5-theme/active" /* PS5 Themes names the theme here when it starts to apply one */
#define THEME_LIVE "/data/ps5-theme/live"     /* and writes this when all of it is in place */
static void first_line(const char *p, char *b, size_t n)
{
    FILE *f = fopen(p, "r"); b[0] = 0;
    if (f) { if (!fgets(b, (int)n, f)) b[0] = 0; fclose(f); }
    b[strcspn(b, "\r\n")] = 0;
}
/* true once for each theme the owner applies, when it is complete. The theme that was on when we started does not count,
 * and neither does the same one written again for a new home screen: that would restart it over and over */
static bool theme_applied(bool fresh_shell)
{
    static bool begun, due; static struct stat was; static char had[96];
    struct stat a, l; char id[96], live[128], want[128];
    if (stat(P(THEME_ACTIVE), &a)) memset(&a, 0, sizeof a);
    first_line(P(THEME_ACTIVE), id, sizeof id);
    bool moved = a.st_mtim.tv_sec != was.st_mtim.tv_sec || a.st_mtim.tv_nsec != was.st_mtim.tv_nsec || a.st_ino != was.st_ino || strcmp(id, had) != 0;
    if (moved) {
        due = begun && id[0] && (due || !fresh_shell || strcmp(id, had) != 0);
        was = a; snprintf(had, sizeof had, "%s", id);
    }
    begun = true;
    if (!due || stat(P(THEME_LIVE), &l) || l.st_mtime < a.st_mtime || time(NULL) - l.st_mtime < 2) return false;
    first_line(P(THEME_LIVE), live, sizeof live); snprintf(want, sizeof want, "theme\t%s", id);
    if (strcmp(live, want)) return false;
    due = false; return true;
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
                bool calmed = g_shell && g_moving && !g_try && is_on() && shell_crashed() && calm_down();
                if (calmed) { g_calmed = true; keep(); say("The home screen crashed while names were moving, so movement is off now"); }
                /* it ended soon after we restarted it: nexHEN gives up on it now, and so do we */
                if (!calmed && g_shell && g_restart_at && t - g_shell_seen < 60 && t - g_restart_at < 180 && !g_want_restart && is_on()) {
                    int fd = open(P(OFF), O_CREAT | O_WRONLY, 0666); if (fd >= 0) close(fd);
                    g_gave_up = true; keep(); keep();
                }
                if (g_shell && g_try) { try_end(); g_try_bad = true; say("The home screen ended while a layout was being tried"); }
                g_shell = pid; g_shell_seen = t; g_live_at = 0; g_home = 0; g_refused = g_moving = false;
            }
            if (g_check_at && t >= g_check_at && pid > 0 && t - g_shell_seen >= SETTLE) {
                g_check_at = 0;
                if (is_on() && loaded_without_us(pid)) { g_stale = g_want_restart = true; say("nexHEN was faster, so the home screen restarts once"); }
            }
            if (theme_applied(t - g_shell_seen < SETTLE) && !g_want_restart) {
                g_want_restart = true; say("a new theme is in place, so the home screen restarts once");
                tell(app_open() ? "New theme applied. Close the open app and the home screen restarts to show all of it." : "New theme applied. The home screen restarts to show all of it.");
            }
            if (g_want_restart || live_now()) { g_app_open = app_open(); g_in_front = in_front(); }
            if (g_want_restart && pid > 0 && t - g_shell_seen >= SETTLE && !gap_left() && !g_app_open) {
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
/* a busy console can be out of network memory for a moment: that is a wait, not the end of the page */
static bool send_all(int fd, const char *b, size_t n)
{
    int waits = 0;
    while (n) {
        ssize_t r = send(fd, b, n, MSG_NOSIGNAL);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0 && (errno == ENOBUFS || errno == ENOMEM) && waits++ < 250) { usleep(20000); continue; }
        if (r <= 0) return false;
        b += r; n -= (size_t)r; waits = 0;
    }
    return true;
}
static bool reply(int fd, int code, const char *type, const char *extra, const char *b, size_t n)
{
    char h[500]; int l = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n%s\r\n",
        code, code == 200 ? "OK" : "Error", type, n, extra ? extra : "Cache-Control: no-store\r\n");
    return send_all(fd, h, (size_t)l) && send_all(fd, b, n);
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
/* for the page under a highlighted app: the layout, and which apps the console counts as media */
static void api_hub(int fd)
{
    pthread_mutex_lock(&g_lock);
    char *c = !is_on() ? NULL : g_try && now() < g_try_until ? strdup(g_try) : config();
    pthread_mutex_unlock(&g_lock);
    if (!c) { reply_error(fd, 404, "off"); return; }
    sqlite3 *db = db_open(); sqlite3_stmt *q = NULL; buf_t b = {0};
    put(&b, "{\"c\":", 5); put(&b, c, strlen(c)); put(&b, ",\"m\":[", 6); free(c);
    if (db && sqlite3_prepare_v2(db, "SELECT titleId FROM tbl_contentinfo WHERE categoryType & 65536", -1, &q, NULL) == SQLITE_OK)
        for (int i = 0; sqlite3_step(q) == SQLITE_ROW;) { const char *id = (const char *)sqlite3_column_text(q, 0); if (id && title_ok(id)) putf(&b, "%s\"%s\"", i++ ? "," : "", id); }
    put(&b, "]}", 2);
    sqlite3_finalize(q); sqlite3_close(db);
    if (b.p) reply(fd, 200, "application/json", NULL, b.p, b.n);
    free(b.p);
}
static void api_icon(int fd, const char *id, bool own)
{
    char path[400] = ""; sqlite3 *db; sqlite3_stmt *q = NULL;
    if (!title_ok(id)) { reply_error(fd, 404, "no such app"); return; }
    snprintf(path, sizeof path, "%s/icons/%s.png", P(DIR_), id); /* our own icon for it, if there is one */
    if (!own || access(path, R_OK)) path[0] = 0;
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
    if (g_want_restart && gap_left() > left) left = gap_left();
    putf(&b, "{\"version\":\"" VERSION "\",\"works\":%s,\"on\":%s,\"stale\":%s,\"restarting\":%s,\"live\":%s,\"trying\":%ld,\"calmed\":%s,\"tryfailed\":%s,\"refused\":%s,\"pics\":%d,\"wait\":%ld,\"open\":\"%s\",\"room\":%ld,\"note\":", g_works ? "true" : "false", is_on() ? "true" : "false",
        g_stale ? "true" : "false", g_want_restart ? "true" : "false", live_now() ? "true" : "false", g_try && g_try_until > now() ? g_try_until - now() : 0L, g_calmed ? "true" : "false", g_try_bad ? "true" : "false", g_refused ? "true" : "false", g_pics, left > 0 ? left : 0, g_want_restart ? g_open : "", room);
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
    char *c = !is_on() ? NULL : g_try ? strdup(g_try) : config(); bool open = g_in_front;
    pthread_mutex_unlock(&g_lock);
    if (c) drop_list(c, PAGE_ONLY);
    if (c) reply(fd, 200, "application/json", open ? "Cache-Control: no-store\r\nX-Open: 1\r\n" : NULL, c, strlen(c)); else reply_error(fd, 404, "off");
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
    if (ok) { unlink(P(OFF)); try_end(); g_try_bad = g_calmed = false; g_gave_up = false; if (keep() && !live_now()) g_stale = true; if (g_stale) g_want_restart = true; g_pics = 0; pic_clean(-1); }
    pthread_mutex_unlock(&g_lock);
    free(stock); free(made);
    if (ok) api_state(fd); else reply_error(fd, 409, why);
}
/* ---- names drawn as pictures: /data/home-tabs/pic/<version>-<tab>-<0 to 99> ---- */
#define PICS "/data/home-tabs/pic"
static bool pic_ok(const char *s)
{
    int v = 0, t = 0;
    while (isdigit((unsigned char)*s)) { s++; v++; }
    if (v < 1 || v > 12 || *s++ != '-') return false;
    while (isdigit((unsigned char)*s) || islower((unsigned char)*s)) { s++; t++; }
    return t > 0 && t < 9 && s[0] == '-' && isdigit((unsigned char)s[1]) && (!s[2] || (s[1] != '0' && isdigit((unsigned char)s[2]) && !s[3]));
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
    bool moves = pic_ok(id) && !strcmp(strchr(id, '-'), "-fx-0");
    if (moves ? n < 2 || n > 390000 || b[0] != '{' || b[n - 1] != '}' : !pic_ok(id) || n < 33 || n > 390000 || memcmp(b, "\211PNG\r\n\032\n\0\0\0\rIHDR", 16)) { reply_error(fd, 400, "That is not a picture"); return; }
    unsigned w = 1, h = 1;
    if (!moves) { w = u[16] << 24 | u[17] << 16 | u[18] << 8 | u[19]; h = u[20] << 24 | u[21] << 16 | u[22] << 8 | u[23]; }
    if ((!w || !h || w > 4096 || h > 512)) { reply_error(fd, 400, "That picture is too big"); return; }
    pthread_mutex_lock(&g_lock);
    mkdir(P(PICS), 0777);
    bool ok = pic_clean(atoll(id)) < PICS_MAX;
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
    reply(fd, 200, b[0] == '{' ? "application/json" : "image/png", "Cache-Control: private, max-age=86400\r\n", b, k);
    free(b);
}
/* ---- the owner's own icons and fonts ---- */
#define UPLOAD_MAX (10u << 20)
#define OWN_FONTS "/data/home-tabs/fonts"
#define OWN_ICONS "/data/home-tabs/icons"
static bool font_ok(const char *s)
{
    size_t n = strlen(s);
    if (n < 4 || n > 43 || strncmp(s, "my-", 3)) return false;
    for (s += 3; *s; s++) if (!isalnum((unsigned char)*s) && *s != '-') return false;
    return true;
}
static void api_fonts(int fd)
{
    buf_t b = {0}; DIR *d = opendir(P(OWN_FONTS)); struct dirent *e; int i = 0;
    put(&b, "[", 1);
    while (d && (e = readdir(d))) if (font_ok(e->d_name)) putf(&b, "%s\"%s\"", i++ ? "," : "", e->d_name);
    if (d) closedir(d);
    put(&b, "]", 1);
    if (b.p) reply(fd, 200, "application/json", NULL, b.p, b.n);
    free(b.p);
}
static void api_font_put(int fd, const char *id, const char *b, size_t n)
{
    char f[400]; int have = 0; bool there = false;
    if (!font_ok(id) || n < 100 || (memcmp(b, "\0\1\0\0", 4) && memcmp(b, "OTTO", 4) && memcmp(b, "true", 4) && memcmp(b, "wOFF", 4) && memcmp(b, "wOF2", 4))) { reply_error(fd, 400, "That is not a font file"); return; }
    pthread_mutex_lock(&g_lock);
    mkdir(P(OWN_FONTS), 0777);
    DIR *d = opendir(P(OWN_FONTS)); struct dirent *e;
    while (d && (e = readdir(d))) if (font_ok(e->d_name)) { have++; if (!strcmp(e->d_name, id)) there = true; }
    if (d) closedir(d);
    bool room = there || have < 20, ok = false;
    if (room) { snprintf(f, sizeof f, "%s/%s", P(OWN_FONTS), id); ok = spill(f, b, n); }
    pthread_mutex_unlock(&g_lock);
    if (ok) api_fonts(fd); else reply_error(fd, room ? 500 : 409, room ? "The font could not be saved" : "There are 20 fonts already. Remove one first");
}
static void api_font_remove(int fd, const char *id)
{
    char f[400], used[80];
    if (!font_ok(id)) { reply_error(fd, 404, "no font"); return; }
    pthread_mutex_lock(&g_lock);
    char *c = config(); snprintf(used, sizeof used, "\"f\":\"%s\"", id);
    bool busy = strstr(c, used) != NULL; free(c);
    if (!busy) { snprintf(f, sizeof f, "%s/%s", P(OWN_FONTS), id); unlink(f); }
    pthread_mutex_unlock(&g_lock);
    if (busy) reply_error(fd, 409, "Your tabs use this font. Apply another one first"); else api_fonts(fd);
}
static void api_icon_put(int fd, const char *id, const char *b, size_t n)
{
    char f[400]; const unsigned char *u = (const unsigned char *)b;
    if (!title_ok(id) || n < 33 || memcmp(b, "\211PNG\r\n\032\n\0\0\0\rIHDR", 16)) { reply_error(fd, 400, "That is not a picture"); return; }
    if (n > 2u << 20 || u[16] || u[17] || u[18] != 2 || u[19] || u[20] || u[21] || u[22] != 2 || u[23]) { reply_error(fd, 400, "An icon must be 512 x 512"); return; }
    pthread_mutex_lock(&g_lock);
    mkdir(P(OWN_ICONS), 0777);
    snprintf(f, sizeof f, "%s/%s.png", P(OWN_ICONS), id); bool ok = spill(f, b, n);
    pthread_mutex_unlock(&g_lock);
    if (ok) reply(fd, 200, "application/json", NULL, "{}", 2); else reply_error(fd, 500, "The icon could not be saved");
}
/* ---- a wallpaper per tab: /data/home-tabs/walls/<tab>.png, always 1920 x 1080 ---- */
#define WALLS "/data/home-tabs/walls"
static bool tab_ok(const char *s)
{
    if (!strcmp(s, "game") || !strcmp(s, "media")) return true;
    size_t n = strlen(s);
    if (*s != 't' || n < 2 || n > 4) return false;
    for (s++; *s; s++) if (!isdigit((unsigned char)*s)) return false;
    return true;
}
static void api_wall_put(int fd, const char *id, const char *b, size_t n)
{
    char f[400]; static const char head[] = "\211PNG\r\n\032\n\0\0\0\rIHDR\0\0\7\200\0\0\4\70";
    if (!tab_ok(id) || n < 33 || memcmp(b, head, 24)) { reply_error(fd, 400, "A wallpaper must be a 1920 x 1080 PNG"); return; }
    pthread_mutex_lock(&g_lock);
    mkdir(P(WALLS), 0777);
    snprintf(f, sizeof f, "%s/%s.png", P(WALLS), id); bool ok = spill(f, b, n);
    pthread_mutex_unlock(&g_lock);
    if (ok) reply(fd, 200, "application/json", NULL, "{}", 2); else reply_error(fd, 500, "The wallpaper could not be saved");
}
static void api_wall(int fd, const char *id)
{
    char f[400]; size_t n = 0; snprintf(f, sizeof f, "%s/%s.png", P(WALLS), id);
    char *b = tab_ok(id) ? slurp(f, &n, UPLOAD_MAX) : NULL;
    if (b) reply(fd, 200, "image/png", "Cache-Control: private, max-age=86400\r\n", b, n); else reply_error(fd, 404, "no wallpaper");
    free(b);
}
/* ---- the menu music ----
 * It belongs to the theme that ProsperoThemes shows, so the owner's song goes into that theme's folder. The theme's
 * own file is kept in /data/home-tabs/music, and nothing of the system is touched. */
#define THEMES "/data/ps5-theme"
#define MUSIC "/data/home-tabs/music"
#define STOCK_MUSIC "/system_ex/vsh_asset/bgm_home.at9"
typedef struct { char id[80], now[600], mine[600], was[600], name[600]; bool folder, own; } music_t;
static void music_find(music_t *m)
{
    size_t n = 0, a = 0, b = 0; struct stat st; char *t = slurp(P(THEMES "/active"), &n, 200);
    memset(m, 0, sizeof *m);
    if (t) t[strcspn(t, "\r\n")] = 0;
    n = t ? strlen(t) : 0;
    for (size_t i = 0; i < n; i++) if (!isalnum((unsigned char)t[i]) && !(i && strchr("-_.", t[i]))) n = 0;
    if (n && n < sizeof m->id && !strstr(t, "..")) strcpy(m->id, t);
    free(t);
    if (!m->id[0]) return;
    snprintf(m->now, sizeof m->now, "%s/%s/files/system_ex/vsh_asset", P(THEMES "/themes"), m->id);
    m->folder = stat(m->now, &st) == 0 && S_ISDIR(st.st_mode);
    snprintf(m->now + strlen(m->now), sizeof m->now - strlen(m->now), "/bgm_home.at9");
    snprintf(m->mine, sizeof m->mine, "%s/%s.mine", P(MUSIC), m->id);
    snprintf(m->was, sizeof m->was, "%s/%s.was", P(MUSIC), m->id);
    snprintf(m->name, sizeof m->name, "%s/%s.name", P(MUSIC), m->id);
    char *x = slurp(m->mine, &a, 16 << 20), *y = x ? slurp(m->now, &b, 16 << 20) : NULL;
    m->own = x && y && a == b && !memcmp(x, y, a);
    free(x); free(y);
}
static void api_music(int fd)
{
    music_t m; buf_t b = {0}; size_t n = 0; char *name = NULL;
    pthread_mutex_lock(&g_lock); music_find(&m); if (m.own) name = slurp(m.name, &n, 400); pthread_mutex_unlock(&g_lock);
    put(&b, "{\"theme\":", 9); puts_json(&b, m.id);
    putf(&b, ",\"can\":%s,\"own\":%s,\"name\":", m.folder ? "true" : "false", m.own ? "true" : "false");
    puts_json(&b, name ? name : ""); put(&b, "}", 1); free(name);
    if (b.p) reply(fd, 200, "application/json", NULL, b.p, b.n);
    free(b.p);
}
/* the start of the console's music file: it tells the page which form of ATRAC9 to write */
static void api_music_head(int fd)
{
    char b[1024]; int f = open(P(STOCK_MUSIC), O_RDONLY); ssize_t n = f < 0 ? -1 : read(f, b, sizeof b);
    if (f >= 0) close(f);
    if (n > 100) reply(fd, 200, "application/octet-stream", NULL, b, (size_t)n); else reply_error(fd, 404, "The PS5's own music file could not be read");
}
static void api_music_put(int fd, const char *b, size_t n)
{
    music_t m; const char *why = NULL;
    if (n < 1000 || memcmp(b, "RIFF", 4) || memcmp(b + 8, "WAVEfmt ", 8) || memcmp(b + 44, "\xd2\x42\xe1\x47\xba\x36\x8d\x4d\x88\xfc\x61\x65\x4f\x8c\x83\x6c", 16)) { reply_error(fd, 400, "That is not music for the PS5"); return; }
    pthread_mutex_lock(&g_lock);
    music_find(&m);
    if (!m.folder) why = "Turn on a theme with ProsperoThemes first";
    else {
        mkdir(P(MUSIC), 0777);
        if (!m.own) { size_t k = 0; char *old = slurp(m.now, &k, 16 << 20); if ((!old && access(m.now, F_OK) == 0) || !spill(m.was, old ? old : "", k)) why = "The theme's own music could not be kept, so nothing was changed"; free(old); }
        unlink(m.name);
        if (!why && (!spill(m.mine, b, n) || !spill(m.now, b, n))) why = "The music could not be saved";
    }
    pthread_mutex_unlock(&g_lock);
    if (why) reply_error(fd, 409, why); else { say("menu music changed in the theme %s", m.id); api_music(fd); }
}
/* what to call the song on the page; sent right after it */
static void api_music_name(int fd, const char *b, size_t n)
{
    music_t m; bool ok = n > 0 && n <= 300 && !memchr(b, 0, n);
    pthread_mutex_lock(&g_lock);
    music_find(&m);
    ok = ok && m.own && spill(m.name, b, n);
    pthread_mutex_unlock(&g_lock);
    if (ok) api_music(fd); else reply_error(fd, 409, "The song's name could not be saved");
}
static void api_music_back(int fd)
{
    music_t m; size_t n = 0; bool ok = false;
    pthread_mutex_lock(&g_lock);
    music_find(&m);
    char *was = m.own ? slurp(m.was, &n, 16 << 20) : NULL;
    if (was) ok = n ? spill(m.now, was, n) : unlink(m.now) == 0;
    if (ok) { unlink(m.mine); unlink(m.name); }
    pthread_mutex_unlock(&g_lock);
    free(was);
    if (ok) api_music(fd); else reply_error(fd, 409, "The theme has its own music already");
}
static void api_font(int fd, const char *id)
{
    size_t n = 0; char f[400]; snprintf(f, sizeof f, "%s/%s", P(OWN_FONTS), id);
    char *b = font_ok(id) ? slurp(f, &n, UPLOAD_MAX) : NULL;
    if (b) { reply(fd, 200, "application/octet-stream", NULL, b, n); free(b); return; }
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
/* the page tells why it could not start. Kept short and plain, and only a few per run, so it cannot fill the log */
static void api_why(int fd, const char *b, size_t n)
{
    static int told; char m[361]; size_t i = 0;
    for (; i < n && i < sizeof m - 1; i++) m[i] = b[i] >= 32 && b[i] < 127 ? b[i] : ' ';
    m[i] = 0;
    pthread_mutex_lock(&g_lock); bool ok = told < 20; if (ok) told++; pthread_mutex_unlock(&g_lock);
    if (ok) say("the page could not start: %s", m);
    reply(fd, 200, "application/json", NULL, "{}", 2);
}
static void *serve(void *arg)
{
    int fd = (int)(intptr_t)arg; struct timeval tv = {10, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    size_t cap = 16000, n = 0, want = 0; char *r = calloc(1, cap + 1), *body = NULL;
    while (r && n < cap) {
        ssize_t k = recv(fd, r + n, cap - n, 0); if (k < 0 && errno == EINTR) continue; if (k <= 0) break;
        n += (size_t)k; r[n] = 0;
        if (!body && (body = strstr(r, "\r\n\r\n"))) { body += 4; const char *l = strcasestr(r, "\r\nContent-Length:"); want = l && l < body ? (size_t)strtoul(l + 17, NULL, 10) : 0; if (want > UPLOAD_MAX) { reply_error(fd, 413, "That file is too big. The limit is 10 MB"); body = NULL; break; }
            size_t at = (size_t)(body - r); if (at + want > cap) { char *g = realloc(r, at + want + 1); if (!g) { body = NULL; break; } r = g; cap = at + want; body = r + at; } }
        if (body && (size_t)(r + n - body) >= want) break;
    }
    char m[8] = "", u[200] = "";
    if (body && (size_t)(r + n - body) >= want && sscanf(r, "%7s %199s", m, u) == 2) {
        char keep_ = body[-1]; body[-1] = 0;
        bool host = host_ok(r), marked = strcasestr(r, "\r\nX-Home-Tabs: 1") != NULL; body[-1] = keep_; body[want] = 0;
        char *qm = strchr(u, '?'); if (qm) *qm = 0;
        if (!host) reply_error(fd, 403, "Open this page by the console's IP address");
        else if (!strcmp(m, "GET")) {
            if (!strcmp(u, "/")) { if (!reply(fd, 200, "text/html; charset=utf-8", NULL, (const char *)page_html, page_html_len)) say("the page did not go out whole: %s", strerror(errno)); }
            else if (!strcmp(u, "/api/state")) api_state(fd);
            else if (!strcmp(u, "/live") || !strcmp(u, "/live/bad")) api_live(fd, u[5] != 0);
            else if (!strcmp(u, "/hub")) api_hub(fd);
            else if (!strcmp(u, "/api/apps")) api_apps(fd);
            else if (!strncmp(u, "/icon/", 6)) api_icon(fd, u + 6, true);
            else if (!strncmp(u, "/plain/", 7)) api_icon(fd, u + 7, false);
            else if (!strcmp(u, "/api/fonts")) api_fonts(fd);
            else if (!strcmp(u, "/api/music")) api_music(fd);
            else if (!strcmp(u, "/api/music/head")) api_music_head(fd);
            else if (!strcmp(u, "/atrac9.js")) reply(fd, 200, "text/javascript", NULL, (const char *)at9_js, at9_js_len);
            else if (!strncmp(u, "/pic/", 5)) { if (strstr(u, "-fx-0")) { pthread_mutex_lock(&g_lock); g_moving = true; pthread_mutex_unlock(&g_lock); } api_pic(fd, u + 5); }
            else if (!strncmp(u, "/font/", 6)) api_font(fd, u + 6);
            else if (!strncmp(u, "/wall/", 6)) api_wall(fd, u + 6);
            else reply_error(fd, 404, "not here");
        } else if (!strcmp(m, "POST") && marked) {
            if (!strcmp(u, "/api/save")) api_save(fd, body, want);
            else if (!strcmp(u, "/api/why")) api_why(fd, body, want);
            else if (!strcmp(u, "/api/try")) api_try(fd, body, want);
            else if (!strcmp(u, "/api/off")) api_off(fd);
            else if (!strncmp(u, "/api/pic/", 9)) api_pic_put(fd, u + 9, body, want);
            else if (!strcmp(u, "/api/music")) api_music_put(fd, body, want);
            else if (!strcmp(u, "/api/music/name")) api_music_name(fd, body, want);
            else if (!strcmp(u, "/api/music/back")) api_music_back(fd);
            else if (!strncmp(u, "/api/icon/", 10)) api_icon_put(fd, u + 10, body, want);
            else if (!strncmp(u, "/api/wall/", 10)) api_wall_put(fd, u + 10, body, want);
            else if (!strncmp(u, "/api/font/", 10)) api_font_put(fd, u + 10, body, want);
            else if (!strncmp(u, "/api/unfont/", 12)) api_font_remove(fd, u + 12);
            else if (!strcmp(u, "/api/restart")) {
                char m[160]; pthread_mutex_lock(&g_lock); long n = g_want_restart ? 0 : gap_left(); if (!n) g_want_restart = true; pthread_mutex_unlock(&g_lock);
                snprintf(m, sizeof m, "The home screen only just restarted. Wait %ld more seconds, or it can crash while nexHEN is still loading.", n);
                if (n) reply_error(fd, 409, m); else api_state(fd);
            }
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
