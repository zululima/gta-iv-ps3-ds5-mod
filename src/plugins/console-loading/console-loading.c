// SPDX-License-Identifier: AGPL-3.0-or-later
// GTA IV plugin: keep the loading screen paintings up while a new game loads, as the consoles do.
// The PC game shuts its loading screens down at the end of the load function (0x5c1980 in 1.2.0.59)
// and again in its caller at boot, then streams the world in for about 20 s behind the black "STARTING A NEW GAME..." screen,
// which SetLoadingRenderFunction (0x8da400) puts up every frame while the screen is faded out. This
// puts that shutdown off until the game first sets another render function than the painting
// slideshow (0x5cc170), as it does when it fades in, skips SetLoadingRenderFunction while the
// slideshow is up, and logs every render function change to console-loading.log beside the plugin.
// The load also stops the loading music at its end (0x5c1648), with no fade; that stop is put off
// with the shutdown and then fades the music out over 2.7 s, the game's own fade for that stop.
// At the start of the game the load is held at that stop, ticked as the game's own loading steps
// tick it, until 2.5 s before the boot list of screens has shown once, and the fade-in for what is
// left.

typedef unsigned long DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef void *HANDLE;
typedef struct { WORD year, month, weekday, day, hour, minute, second, ms; } SYSTEMTIME;

__declspec(dllimport) HANDLE __stdcall GetModuleHandleA(const char *);
__declspec(dllimport) DWORD __stdcall GetModuleFileNameA(HANDLE, char *, DWORD);
__declspec(dllimport) BOOL __stdcall VirtualProtect(void *, DWORD, DWORD, DWORD *);
__declspec(dllimport) HANDLE __stdcall CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL __stdcall WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
__declspec(dllimport) void __stdcall GetLocalTime(SYSTEMTIME *);
__declspec(dllimport) DWORD __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void __stdcall Sleep(DWORD);
__declspec(dllimport) DWORD __stdcall GetTickCount(void);

void *memset(void *d, int c, unsigned n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { BYTE *p = d; const BYTE *q = s; while (n--) *p++ = *q++; return d; }

#define LOADSCREEN_SHOWN 0x18b6f2e
#define RENDER_THREAD 0x11737d0
#define SLIDESHOW 0x5cc170
#define SHUTDOWN_RETURN 0x5cdeb2
#define LOAD_END_RETURN 0x5c1b58
#define BOOT_LOAD_RETURN 0x59d755
#define SHUTDOWN_FUNCTION 0x5cde90
#define STOP_TUNE_RETURN 0x5c164d
#define STOP_TUNE_FUNCTION 0x8e5850
#define FRONTEND_AUDIO 0x1176888
#define LOAD_TICK 0x5c31f0
#define SCREENS 0x19d3b60
#define SCREEN_SIZE 0x190
#define SCREEN_INDEX 0x18b6f38
#define SCREEN_COUNT 0x18b6f3c
#define FADE_IN_SHARE 2500

enum { SET_LOADING, SET_FUNCTION, CLEAR, RESUME, SHUTDOWN, STOP_TUNE, SITES };

static const struct { DWORD addr; const char *name; short code[10]; BYTE len, pop; } sites[SITES] = {
    { 0x8da400, "set-loading", { 0x83, 0xEC, 0x28, 0x83, 0x3D, -1, -1, -1, -1, 0x34 }, 10 },
    { 0x8da590, "set-function", { 0x83, 0xEC, 0x1C, 0x56, 0x8B, 0xF1 }, 6 },
    { 0x8da390, "clear", { 0x83, 0xEC, 0x10, 0x8B, 0xC4 }, 5 },
    { 0x5cdf50, "resume-slideshow", { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, 6 },
    { 0x5cdea0, "shutdown", { 0x56, 0xB9, -1, -1, -1, -1 }, 6 },
    { 0x8e5850, "stop-tune", { 0x56, 0x8B, 0xF1, 0x8B, 0x4E, 0x50 }, 6, 4 },
};

static DWORD base;
static HANDLE logFile = (HANDLE)-1;
static volatile long lock;
static int lines;
static volatile int deferred, tuneDeferred, started;
static DWORD holdUntil;
static BYTE stubs[SITES][48];
static struct { DWORD id, from, state[5], count; } seen[128];

static DWORD game(DWORD addr) { return addr - 0x400000 + base; }
static DWORD shown(DWORD v) { return v - base < 0x2000000 ? v - base + 0x400000 : v; }

static char *put(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *hex(char *p, DWORD v) { int i; for (i = 28; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(v >> i) & 15]; return p; }
static char *dec(char *p, DWORD v, int width) {
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < width);
    while (n) *p++ = t[--n];
    return p;
}

static void logLine(const char *s, char *end) { DWORD w; if (logFile != (HANDLE)-1) WriteFile(logFile, s, end - s, &w, 0); }
static int differs(const DWORD *a, const DWORD *b) { int i; for (i = 0; i < 5; i++) if (a[i] != b[i]) return 1; return 0; }

static char *stamp(char *p) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    p = dec(p, t.hour, 2); *p++ = ':'; p = dec(p, t.minute, 2); *p++ = ':'; p = dec(p, t.second, 2);
    *p++ = '.'; p = dec(p, t.ms, 3);
    p = put(p, " thread "); p = dec(p, GetCurrentThreadId(), 1);
    return p;
}

static void report(const char *what, long ms) {
    char buf[120], *p = buf;
    p = stamp(p); *p++ = ' '; p = put(p, what);
    if (ms >= 0) { p = put(p, " for "); p = dec(p, ms, 1); p = put(p, " ms"); }
    p = put(p, "\r\n");
    while (__sync_lock_test_and_set(&lock, 1)) ;
    logLine(buf, p);
    __sync_lock_release(&lock);
}

// The tick at which the list of screens, from the one up now, has shown once, less half a second, so
// the last one has faded out and the first has not come back
static DWORD listEnd(void) {
    long i = *(long *)game(SCREEN_INDEX), n = *(long *)game(SCREEN_COUNT);
    DWORD ms = 0;
    if (i < 0 || i >= n || n > 20) return GetTickCount() + 47500;
    for (; i < n; i++) ms += *(DWORD *)game(SCREENS + i * SCREEN_SIZE);
    if (ms > 180000) ms = 180000;
    return GetTickCount() + (ms > 500 ? ms - 500 : 0);
}

static void stopTune(void) {
    if (!tuneDeferred) return;
    tuneDeferred = 0;
    ((void (__fastcall *)(DWORD, int, int))game(STOP_TUNE_FUNCTION))(game(FRONTEND_AUDIO), 0, 1);
}

static int __cdecl hook(DWORD id, DWORD *frame) {
    DWORD *rt = (DWORD *)game(RENDER_THREAD);
    DWORD state[5], from = shown(frame[0]), i, slot = 128;
    const char *note = 0;
    int skip = 0, kept;
    state[0] = *(BYTE *)game(LOADSCREEN_SHOWN);
    state[1] = shown(rt[0xFE0 / 4]);
    state[2] = shown(rt[0xFD0 / 4]);
    state[3] = id == SET_FUNCTION ? shown(frame[1]) : 0;
    state[4] = id == SET_FUNCTION ? shown(frame[4]) : 0;
    kept = state[0] && (state[1] == SLIDESHOW || state[2] == SLIDESHOW);
    // A resume restarts the clock of the screen up now
    if (!started && state[0] && (id == RESUME || (kept && !holdUntil))) holdUntil = listEnd();
    if (id == SET_LOADING && kept && from != SHUTDOWN_RETURN) {
        skip = 1; note = " KEPT THE PAINTINGS";
    } else if (id == SHUTDOWN && (from == LOAD_END_RETURN || from == BOOT_LOAD_RETURN) && state[0]) {
        deferred = 1; skip = 1; note = " PUT OFF UNTIL THE GAME FADES IN";
    } else if (id == SHUTDOWN) {
        deferred = 0;
        stopTune();
    } else if (id == STOP_TUNE && from == STOP_TUNE_RETURN && kept) {
        long left = (long)(holdUntil - FADE_IN_SHARE - GetTickCount());
        if (!started && holdUntil && left > 0) {
            report("holding the load with the music on", left);
            while ((long)(holdUntil - FADE_IN_SHARE - GetTickCount()) > 0) {
                ((void (*)(void))game(LOAD_TICK))();
                Sleep(10);
            }
        }
        tuneDeferred = 1; skip = 1; note = " PUT OFF UNTIL THE GAME FADES IN";
    } else if (id == SET_FUNCTION && deferred && state[3] != SLIDESHOW) {
        long left = (long)(holdUntil - GetTickCount());
        deferred = 0;
        if (!started && holdUntil && left > 0) {
            report("holding the fade-in", left);
            Sleep(left);
        }
        started = 1;
        report("running the loading screen shutdown that was put off", -1);
        ((void (__fastcall *)(int))game(SHUTDOWN_FUNCTION))(0);
        stopTune();
        state[0] = *(BYTE *)game(LOADSCREEN_SHOWN);
        state[1] = shown(rt[0xFE0 / 4]);
        state[2] = shown(rt[0xFD0 / 4]);
        note = " after the shutdown";
    }

    while (__sync_lock_test_and_set(&lock, 1)) ;
    for (i = 0; i < 128; i++) {
        if (seen[i].count && seen[i].id == id && seen[i].from == from) { slot = i; break; }
        if (!seen[i].count && slot == 128) slot = i;
    }
    if (slot < 128 && seen[slot].count && !differs(seen[slot].state, state)) {
        if (++seen[slot].count % 1000) { __sync_lock_release(&lock); return skip; }
    } else if (slot < 128) {
        seen[slot].id = id; seen[slot].from = from; seen[slot].count = 1;
        memcpy(seen[slot].state, state, sizeof state);
    }
    if (lines++ < 6000) {
        char buf[200], *p = buf;
        p = stamp(p); *p++ = ' '; p = put(p, sites[id].name); p = put(p, " from "); p = hex(p, from);
        p = put(p, " shown "); p = dec(p, state[0], 1);
        p = put(p, " active "); p = hex(p, state[1]); p = put(p, " pending "); p = hex(p, state[2]);
        if (id == SET_FUNCTION) { p = put(p, " new "); p = hex(p, state[3]); *p++ = '/'; p = hex(p, state[4]); }
        if (slot < 128 && seen[slot].count > 1) { p = put(p, " repeat "); p = dec(p, seen[slot].count, 1); }
        if (note) p = put(p, note);
        p = put(p, "\r\n");
        logLine(buf, p);
    }
    __sync_lock_release(&lock);
    return skip;
}

static const char *install(int i) {
    BYTE *site = (BYTE *)game(sites[i].addr), *s = stubs[i];
    DWORD old, k = 0, n = sites[i].len, j;
    for (j = 0; j < n; j++)
        if (sites[i].code[j] >= 0 && site[j] != sites[i].code[j]) return " has other bytes: left alone\r\n";
    s[k++] = 0x60;                                                   // pushad
    s[k++] = 0x9C;                                                   // pushfd
    s[k++] = 0x8D; s[k++] = 0x44; s[k++] = 0x24; s[k++] = 0x24;      // lea eax, [esp+0x24]: the return address
    s[k++] = 0x50;                                                   // push eax
    s[k++] = 0x6A; s[k++] = (BYTE)i;                                 // push id
    s[k++] = 0xE8; *(DWORD *)(s + k) = (DWORD)hook - (DWORD)(s + k + 4); k += 4;
    s[k++] = 0x83; s[k++] = 0xC4; s[k++] = 0x08;                     // add esp, 8
    s[k++] = 0x85; s[k++] = 0xC0;                                    // test eax, eax
    s[k++] = 0x75; s[k++] = (BYTE)(2 + n + 5);                       // jnz skip
    s[k++] = 0x9D; s[k++] = 0x61;                                    // popfd, popad
    memcpy(s + k, site, n); k += n;
    s[k++] = 0xE9; *(DWORD *)(s + k) = (DWORD)(site + n) - (DWORD)(s + k + 4); k += 4;
    s[k++] = 0x9D; s[k++] = 0x61;                                    // skip: popfd, popad, ret
    if (sites[i].pop) { s[k++] = 0xC2; s[k++] = sites[i].pop; s[k++] = 0; } else s[k++] = 0xC3;
    VirtualProtect(s, sizeof stubs[i], 0x40, &old);
    VirtualProtect(site, n, 0x40, &old);
    site[0] = 0xE9; *(DWORD *)(site + 1) = (DWORD)s - (DWORD)(site + 5);
    for (j = 5; j < n; j++) site[j] = 0x90;
    VirtualProtect(site, n, old, &old);
    return " hooked\r\n";
}

BOOL __stdcall DllMain(HANDLE self, DWORD reason, void *reserved) {
    if (reason == 1) {
        char path[520], buf[120], *p;
        DWORD n = GetModuleFileNameA(self, path, 512);
        int i;
        base = (DWORD)GetModuleHandleA(0);
        if (n > 4 && n < 512) {
            path[n - 3] = 'l'; path[n - 2] = 'o'; path[n - 1] = 'g';
            logFile = CreateFileA(path, 0x40000000, 1, 0, 2, 0x80, 0);
        }
        p = put(buf, "console-loading: GTAIV.exe at "); p = hex(p, base); p = put(p, "\r\n"); logLine(buf, p);
        for (i = 0; i < SITES; i++) { p = put(buf, sites[i].name); p = put(p, install(i)); logLine(buf, p); }
    }
    return 1;
}
