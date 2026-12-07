// SPDX-License-Identifier: AGPL-3.0-or-later
// GTA IV plugin: rumble as the PS3's DualShock 3 gives it. Its small motor only turns on or off and
// its large motor has 256 strengths (Linux drivers/hid/hid-sony.c, struct sixaxis_rumble), while the
// PC game sends both motors 65536 strengths through xinput9_1_0!XInputSetState, which it looks up
// with GetProcAddress at run time rather than importing it. It also logs, with the time, each
// change of rumble, each change of what xinput9_1_0!XInputGetState gives the game from the pad
// (buttons, L2 and R2 past the press threshold, sticks out of their dead zones) and each change of
// its result, where 1167 means the game sees no pad. A pad whose packet number stays the same for
// 2 s while something on it is held gets a line with its whole state, and another when it moves.
// With two pads connected the game sent every rumble to its pad 0 while the player used pad 1, and
// its phone ignored the D-pad of both, so the game sees one pad only: the one last pressed, as its
// pad 0, with the others unplugged.

typedef unsigned long DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef void *HANDLE;
typedef struct { WORD left; WORD right; } XINPUT_VIBRATION;   // left: large motor, right: small
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; short lx, ly, rx, ry; } XINPUT_STATE;
typedef struct { WORD year, month, weekday, day, hour, minute, second, ms; } SYSTEMTIME;
typedef DWORD(__stdcall *SetStateFn)(DWORD, XINPUT_VIBRATION *);
typedef DWORD(__stdcall *GetStateFn)(DWORD, XINPUT_STATE *);
typedef void *(__stdcall *GetProcFn)(HANDLE, const char *);

__declspec(dllimport) HANDLE __stdcall GetModuleHandleA(const char *);
__declspec(dllimport) DWORD __stdcall GetModuleFileNameA(HANDLE, char *, DWORD);
__declspec(dllimport) BOOL __stdcall VirtualProtect(void *, DWORD, DWORD, DWORD *);
__declspec(dllimport) HANDLE __stdcall CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL __stdcall WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
__declspec(dllimport) int __stdcall lstrcmpiA(const char *, const char *);
__declspec(dllimport) void __stdcall GetLocalTime(SYSTEMTIME *);
__declspec(dllimport) DWORD __stdcall GetTickCount(void);

void *memset(void *d, int c, unsigned n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { BYTE *p = d; const BYTE *q = s; while (n--) *p++ = *q++; return d; }

static SetStateFn real;
static GetStateFn realGet;
static GetProcFn realGetProc;
static HANDLE logFile = (HANDLE)-1;
static volatile long logged;
static XINPUT_VIBRATION lastRumble, sentRumble;
static DWORD gamePad;   // the real pad the game sees as its pad 0
static int rumbleLines;
static DWORD lastResult[4] = { 2, 2, 2, 2 }, lastInput[4], lastPacket[4], packetAt[4], stalled[4];

static void put(const char *s) {
    DWORD n = 0, w;
    while (s[n]) n++;
    if (logFile != (HANDLE)-1) WriteFile(logFile, s, n, &w, 0);
}

static char *put2(char *p, const char *s) { while (*s) *p++ = *s++; return p; }

static char *num(char *p, unsigned v) {
    char t[12]; int i = 0;
    do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (i) *p++ = t[--i];
    return p;
}

static char *two(char *p, unsigned v, int width) {
    char t[12]; int i = 0;
    do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v || i < width);
    while (i) *p++ = t[--i];
    return p;
}

static char *hex(char *p, DWORD v) {
    int i;
    for (i = 16; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(v >> i) & 15];
    return p;
}

static char *stamp(char *p) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    p = two(p, t.hour, 2); *p++ = ':'; p = two(p, t.minute, 2); *p++ = ':'; p = two(p, t.second, 2);
    *p++ = '.'; p = two(p, t.ms, 3); *p++ = ' ';
    return p;
}

static void end(char *line, char *p) {
    if (logged++ > 3000) return;
    *p++ = '\r'; *p++ = '\n'; *p = 0;
    put(line);
}

static DWORD __stdcall SetState(DWORD user, XINPUT_VIBRATION *v) {
    XINPUT_VIBRATION ps3;
    if (user > 3) return real(user, v);
    if (user) return 1167;
    if (!v) return real(gamePad, v);
    ps3.left = v->left & 0xFF00;
    ps3.right = v->right ? 0xFFFF : 0;
    if ((v->left != lastRumble.left || v->right != lastRumble.right) && rumbleLines++ < 1500) {
        char line[80], *p = stamp(line);
        lastRumble = *v;
        p = put2(p, "pad "); p = num(p, gamePad); p = put2(p, " rumble ");
        p = num(p, v->left); *p++ = ' '; p = num(p, v->right); *p++ = ' '; *p++ = '>'; *p++ = ' ';
        p = num(p, ps3.left); *p++ = ' '; p = num(p, ps3.right);
        end(line, p);
    }
    sentRumble = ps3;
    return real(gamePad, &ps3);
}

static void take(DWORD pad) {
    XINPUT_VIBRATION off = { 0, 0 };
    char line[80], *p = stamp(line);
    if (real && (sentRumble.left || sentRumble.right)) {
        real(gamePad, &off);
        real(pad, &sentRumble);
    }
    gamePad = pad;
    p = put2(p, "pad "); p = num(p, pad); p = put2(p, " is now the game's pad 0");
    end(line, p);
}

static int outside(short v, short deadZone) { return v > deadZone || v < -deadZone; }

static char *signedNum(char *p, int v) {
    if (v < 0) { *p++ = '-'; v = -v; }
    return num(p, (unsigned)v);
}

static void logState(DWORD user, const char *what, DWORD ms, XINPUT_STATE *s) {
    char line[160], *p = stamp(line);
    p = put2(p, "pad "); p = num(p, user); p = put2(p, what); p = num(p, ms);
    p = put2(p, " ms: input "); p = hex(p, lastInput[user]);
    p = put2(p, " left stick "); p = signedNum(p, s->lx); *p++ = ' '; p = signedNum(p, s->ly);
    p = put2(p, " right stick "); p = signedNum(p, s->rx); *p++ = ' '; p = signedNum(p, s->ry);
    p = put2(p, " L2 "); p = num(p, s->lt); p = put2(p, " R2 "); p = num(p, s->rt);
    end(line, p);
}

static DWORD watch(DWORD user, XINPUT_STATE *s) {
    DWORD r = realGet(user, s), input, now;
    char line[80], *p;
    if (r != lastResult[user]) {
        lastResult[user] = r;
        p = stamp(line); p = put2(p, "pad "); p = num(p, user); p = put2(p, " read result "); p = num(p, r);
        end(line, p);
    }
    if (r) return r;
    input = s->buttons | (s->lt > 30 ? 0x10000 : 0) | (s->rt > 30 ? 0x20000 : 0)
          | (outside(s->lx, 7849) || outside(s->ly, 7849) ? 0x40000 : 0)
          | (outside(s->rx, 8689) || outside(s->ry, 8689) ? 0x80000 : 0);
    if (input != lastInput[user]) {
        if ((input & ~lastInput[user]) && user != gamePad) take(user);
        lastInput[user] = input;
        p = stamp(line); p = put2(p, "pad "); p = num(p, user); p = put2(p, " input "); p = hex(p, input);
        end(line, p);
    }
    now = GetTickCount();
    if (s->packet != lastPacket[user]) {
        if (stalled[user]) logState(user, " moved again after ", now - packetAt[user], s);
        stalled[user] = 0;
        lastPacket[user] = s->packet;
        packetAt[user] = now;
    } else if (!stalled[user] && input && now - packetAt[user] >= 2000) {
        stalled[user] = 1;
        logState(user, " sent the same packet for ", now - packetAt[user], s);
    }
    return r;
}

static DWORD __stdcall GetState(DWORD user, XINPUT_STATE *s) {
    XINPUT_STATE pads[4];
    DWORD results[4], i;
    if (user > 3 || !s) return realGet(user, s);
    if (user) return 1167;
    for (i = 0; i < 4; i++) results[i] = watch(i, &pads[i]);
    for (i = 0; results[gamePad] && i < 4; i++)
        if (!results[i]) take(i);
    if (results[gamePad]) return results[gamePad];
    *s = pads[gamePad];
    return 0;
}

typedef struct { DWORD OriginalFirstThunk, TimeDateStamp, ForwarderChain, Name, FirstThunk; } ImportDesc;

static int same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

static void *__stdcall GetProc(HANDLE module, const char *name) {
    void *f = realGetProc(module, name);
    if (f && ((DWORD)name >> 16) && same(name, "XInputSetState")) {
        real = (SetStateFn)f;
        put("the game looked up XInputSetState: rumble now goes through this plugin\r\n");
        return (void *)SetState;
    }
    if (f && ((DWORD)name >> 16) && same(name, "XInputGetState")) {
        realGet = (GetStateFn)f;
        put("the game looked up XInputGetState: what the pad gives the game is logged\r\n");
        return (void *)GetState;
    }
    return f;
}

static int hook(void) {
    BYTE *base = (BYTE *)GetModuleHandleA(0);
    BYTE *nt = base + *(DWORD *)(base + 0x3C);
    DWORD rva = *(DWORD *)(nt + 0x80);            // optional header data directory 1: imports
    ImportDesc *d;
    for (d = (ImportDesc *)(base + rva); d->Name; d++) {
        DWORD *names, *slots;
        if (lstrcmpiA((char *)(base + d->Name), "kernel32.dll") != 0 || !d->OriginalFirstThunk) continue;
        names = (DWORD *)(base + d->OriginalFirstThunk);
        slots = (DWORD *)(base + d->FirstThunk);
        for (; *names; names++, slots++) {
            DWORD old;
            if (*names & 0x80000000) continue;
            if (!same((char *)(base + *names + 2), "GetProcAddress")) continue;
            realGetProc = (GetProcFn)*slots;
            VirtualProtect(slots, 4, 0x04, &old);
            *slots = (DWORD)GetProc;
            VirtualProtect(slots, 4, old, &old);
            return 1;
        }
    }
    return 0;
}

BOOL __stdcall DllMain(HANDLE self, DWORD reason, void *reserved) {
    if (reason == 1) {
        char path[520];
        DWORD n = GetModuleFileNameA(self, path, 512);
        if (n > 4 && n < 512) {
            path[n - 3] = 'l'; path[n - 2] = 'o'; path[n - 1] = 'g';
            logFile = CreateFileA(path, 0x40000000, 1, 0, 2, 0x80, 0);   // GENERIC_WRITE, CREATE_ALWAYS
        }
        put(hook() ? "waiting for the game to look up XInputSetState (small motor on or off, large motor in 256 steps)\r\n"
                   : "GetProcAddress not found in GTAIV.exe's imports: rumble left as the game sends it\r\n");
        put("rumble lines: pad, then what the game sends, large small > sent to the pad\r\n");
        put("the game sees one pad, the one last pressed, as its pad 0\r\n");
        put("input lines, bits in hex: 1 up, 2 down, 4 left, 8 right, 10 options, 20 share, 40 L3, 80 R3,\r\n"
            "  100 L1, 200 R1, 1000 cross, 2000 circle, 4000 square, 8000 triangle, 10000 L2, 20000 R2,\r\n"
            "  40000 left stick, 80000 right stick\r\n");
    }
    return 1;
}
