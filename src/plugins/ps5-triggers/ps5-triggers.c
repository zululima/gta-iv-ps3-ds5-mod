// SPDX-License-Identifier: AGPL-3.0-or-later
// GTA IV plugin: adaptive trigger effects for the DualSense's guns, in the manner of PS5 games.
// After each CGame::Process (the call at 0x5c2a41 in 1.2.0.59) it reads the player's state through
// the game's script natives and sends the two trigger effects to gta-iv-triggers on Linux, a UDP
// datagram to 127.0.0.1:47612, when they change, at each shot of a gun with a click and every
// 500 ms. Each change goes to ps5-triggers.log beside the plugin.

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
__declspec(dllimport) DWORD __stdcall GetTickCount(void);
__declspec(dllimport) int __stdcall WSAStartup(WORD, void *);
__declspec(dllimport) DWORD __stdcall socket(int, int, int);
__declspec(dllimport) int __stdcall sendto(DWORD, const char *, int, int, const void *, int);

void *memset(void *d, int c, unsigned n) { BYTE *p = d; while (n--) *p++ = (BYTE)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { BYTE *p = d; const BYTE *q = s; while (n--) *p++ = *q++; return d; }
int _fltused;

#define GAME_PROCESS_CALL 0x5c2a41
#define GET_NATIVE 0x86fce0

typedef struct { void *ret; DWORD argc; void *args; DWORD dataCount; void *original[4]; float temporary[4][4]; DWORD stack[16]; } Context;
typedef void (__cdecl *Native)(Context *);
typedef Native (__stdcall *GetNative)(DWORD hash);

enum {
    GET_PLAYER_ID, CONVERT_INT_TO_PLAYERINDEX, GET_PLAYER_CHAR, IS_PLAYER_PLAYING, IS_PLAYER_CONTROL_ON,
    IS_PAUSE_MENU_ACTIVE, IS_SCREEN_FADED_OUT, DOES_CHAR_EXIST, IS_CHAR_DEAD, IS_CHAR_IN_ANY_CAR,
    GET_CURRENT_CHAR_WEAPON, GET_AMMO_IN_CLIP,
    NATIVES
};
static const DWORD hashes[NATIVES] = {
    0x62E319C6, 0x5996315E, 0x511454A9, 0x08274BA4, 0x30CD2F1F,
    0x6C4568A7, 0x59EE3A11, 0x46531797, 0x6A6B4F18, 0x71184DA3,
    0x5AB8289F, 0x612C748F,
};

static DWORD base;
static HANDLE logFile = (HANDLE)-1;
static int lines;
static void (*gameProcess)(void);
static Native natives[NATIVES];
static DWORD sock = (DWORD)-1;
static BYTE wsa[512];
static struct { WORD family, port; DWORD addr; BYTE zero[8]; } service = { 2, 0xFCB9, 0x0100007F };

static DWORD game(DWORD addr) { return addr - 0x400000 + base; }

static char *put(char *p, const char *s) { while (*s) *p++ = *s++; return p; }
static char *dec(char *p, DWORD v, int width) {
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < width);
    while (n) *p++ = t[--n];
    return p;
}
static void logText(const char *s) {
    char buf[160], *p = buf;
    SYSTEMTIME t;
    DWORD w;
    if (logFile == (HANDLE)-1 || lines++ > 3000) return;
    GetLocalTime(&t);
    p = dec(p, t.hour, 2); *p++ = ':'; p = dec(p, t.minute, 2); *p++ = ':'; p = dec(p, t.second, 2);
    *p++ = '.'; p = dec(p, t.ms, 3); *p++ = ' ';
    p = put(p, s); p = put(p, "\r\n");
    WriteFile(logFile, buf, p - buf, &w, 0);
}

static DWORD call(int id, int argc, DWORD a, DWORD b, DWORD c) {
    Context x;
    memset(&x, 0, sizeof x);
    x.ret = x.args = x.stack;
    x.argc = argc;
    x.stack[0] = a; x.stack[1] = b; x.stack[2] = c;
    natives[id](&x);
    return x.stack[0];
}
#define YES(id, a) ((BYTE)call(id, 1, a, 0, 0))

typedef struct { BYTE right[11], left[11]; BYTE shots; const char *name; } Effects;

static void set(BYTE *t, BYTE mode, BYTE a, BYTE b, BYTE c) { memset(t, 0, 11); t[0] = mode; t[1] = a; t[2] = b; t[3] = c; }
#define OFF(t) set(t, 0x05, 0, 0, 0)
#define RESIST(t, start, force) set(t, 0x01, start, force, 0)
#define SECTION(t, start, end, force) set(t, 0x02, start, end, force)
#define VIBRATE(t, hz, strength, start) set(t, 0x06, hz, strength, start)

// The lightest each mode goes: resistance and section force 0, vibration strength 1.
#define LIGHT 0
#define FAINT 1

// An automatic gun resists lightly until its first bullet, then leaves R2 free and pulses it once
// per bullet, for half the time between its shots (timebetweenshots in common/data/WeaponInfo.xml),
// until no bullet has come for 400 ms.
static DWORD shotGap(DWORD w) {
    if (w == 12 || w == 13) return 66;
    if (w == 14 || w == 15) return 133;
    if (w == 19 || w == 20) return 36;
    return 0;
}

// L2, which aims, has no effect, and neither has R2 for a thrown weapon. The game fires once R2
// reads about 232 of 255, and a click section ends before that: section end 0x90 gives way at
// about R2 171, 0xA0 at 205 and 0xB0 at 225, and the trigger snaps on past 232, so the click
// fires the gun.
static void weapon(Effects *e, DWORD w, DWORD clip, int firing, int pulse) {
    DWORD gap = shotGap(w);
    if (w == 4 || w == 5) { e->name = "thrown weapon"; return; }
    if (w == 7 || w == 9) { SECTION(e->right, 0x60, 0x90, LIGHT); e->name = "pistol"; }
    else if (w == 10 || w == 11) { SECTION(e->right, 0x50, 0xA0, LIGHT); e->name = "shotgun"; }
    else if (gap) {
        if (pulse) VIBRATE(e->right, (BYTE)(2000 / gap), FAINT, 0);
        else if (!firing) RESIST(e->right, 0x28, LIGHT);
        e->name = w < 14 ? "submachine gun" : w < 16 ? "assault rifle" : "flamethrower or minigun";
    }
    else if (w == 16 || w == 17) { SECTION(e->right, 0x70, 0xB0, LIGHT); e->name = "sniper rifle"; }
    else if (w == 18) { SECTION(e->right, 0xA0, 0xB0, LIGHT); e->name = "rocket launcher"; }
    else if (w > 20) { SECTION(e->right, 0x60, 0x90, LIGHT); e->name = "weapon id over 20"; }
    else { e->name = "unarmed or melee"; return; }
    if (!clip) { OFF(e->right); e->name = "empty clip"; }
}

// A change of effect moves the trigger motor, which the hand feels as a buzz. So R2 keeps its effect
// while the weapons are cycled or drawn: a new weapon id takes over once it has been held for 300 ms
// and its clip reads loaded, or for 2.5 s. The phone, weapon id 46, never takes over.
#define PHONE 46
#define SETTLE 300
#define DRAW 2500

static int needsClip(DWORD w) { return w >= 7 && w != PHONE; }

// The guns with a click, whose shots the datagram counts for an Xbox pad's RT motor.
static int singleShot(DWORD w) {
    return w == 7 || w == 9 || w == 10 || w == 11 || w == 16 || w == 17 || w == 18 || (w > 20 && w != PHONE);
}

static DWORD shownWeapon = (DWORD)-1;

static void logBurst(DWORD bullets, DWORD ms) {
    char text[48], *p = put(text, "burst of ");
    p = dec(p, bullets, 1); p = put(p, " bullets in "); p = dec(p, ms, 1); p = put(p, " ms"); *p = 0;
    logText(text);
}

static void readState(Effects *e, const Effects *keep) {
    static DWORD clipWeapon = (DWORD)-1, lastClip, bulletAt, burstAt, bullets, changedAt;
    static BYTE shots;
    DWORD player, ped = 0, w = 0, clip = 0, now = GetTickCount();
    OFF(e->right); OFF(e->left);
    e->shots = shots;
    if (bullets && now - bulletAt > 400) { logBurst(bullets, bulletAt - burstAt); bullets = 0; }
    player = call(CONVERT_INT_TO_PLAYERINDEX, 1, call(GET_PLAYER_ID, 0, 0, 0, 0), 0, 0);
    if (!YES(IS_PLAYER_PLAYING, player)) { e->name = "off: not playing"; return; }
    if (!YES(IS_PLAYER_CONTROL_ON, player)) { e->name = "off: the game took player control"; return; }
    if (YES(IS_PAUSE_MENU_ACTIVE, 0)) { e->name = "off: pause menu"; return; }
    if (YES(IS_SCREEN_FADED_OUT, 0)) { e->name = "off: screen faded out"; return; }
    call(GET_PLAYER_CHAR, 2, player, (DWORD)&ped, 0);
    if (!ped || !YES(DOES_CHAR_EXIST, ped) || YES(IS_CHAR_DEAD, ped)) { e->name = "off: no living player character"; return; }
    if (YES(IS_CHAR_IN_ANY_CAR, ped)) { e->name = "in a vehicle"; return; }
    call(GET_CURRENT_CHAR_WEAPON, 2, ped, (DWORD)&w, 0);
    if (w != shownWeapon) {
        char text[24], *p = put(text, "weapon id ");
        p = dec(p, w, 1); *p = 0;
        logText(text);
        shownWeapon = w;
    }
    call(GET_AMMO_IN_CLIP, 3, ped, w, (DWORD)&clip);
    if (w != clipWeapon) changedAt = now;
    else if (clip < lastClip) {
        if (!bullets) burstAt = now;
        bullets += lastClip - clip;
        bulletAt = now;
        if (singleShot(w)) e->shots = shots += (BYTE)(lastClip - clip);
    }
    clipWeapon = w; lastClip = clip;
    if (w == PHONE || now - changedAt < SETTLE || (needsClip(w) && !clip && now - changedAt < DRAW)) {
        if (keep->right[0]) memcpy(e->right, keep->right, 11);
        e->name = w == PHONE ? "phone" : "switching weapons";
        return;
    }
    weapon(e, w, clip, bullets != 0, bulletAt && now - bulletAt < shotGap(w) / 2);
}

static void frame(void) {
    static Effects last;
    static DWORD sent;
    static int ready;
    Effects now;
    char packet[27];
    int i;
    gameProcess();
    if (!ready) {
        GetNative get = (GetNative)game(GET_NATIVE);
        for (i = 0; i < NATIVES; i++)
            if (!(natives[i] = get(hashes[i]))) return;
        if (WSAStartup(0x0202, wsa) == 0) sock = socket(2, 2, 17);
        logText(sock != (DWORD)-1 ? "natives found, UDP socket open" : "natives found, but no UDP socket");
        ready = 1;
    }
    if (sock == (DWORD)-1) return;
    readState(&now, &last);
    for (i = 0; i < 11 && now.right[i] == last.right[i] && now.left[i] == last.left[i]; i++) ;
    if (i == 11 && now.shots == last.shots && GetTickCount() - sent < 500) return;
    if (now.name != last.name) logText(now.name);
    memcpy(packet, "GT4T", 4);
    memcpy(packet + 4, now.right, 11);
    memcpy(packet + 15, now.left, 11);
    packet[26] = (char)now.shots;
    sendto(sock, packet, 27, 0, &service, sizeof service);
    sent = GetTickCount();
    last = now;
}

static const char *install(void) {
    BYTE *site = (BYTE *)game(GAME_PROCESS_CALL), *get = (BYTE *)game(GET_NATIVE);
    DWORD old;
    if (site[0] != 0xE8) return "the CGame::Process call has other bytes: left alone";
    if (get[0] != 0x56 || get[1] != 0x8B || get[2] != 0x35 || get[7] != 0x85 || get[8] != 0xF6)
        return "the native lookup has other bytes: left alone";
    gameProcess = (void (*)(void))(site + 5 + *(int *)(site + 1));
    VirtualProtect(site, 5, 0x40, &old);
    *(DWORD *)(site + 1) = (DWORD)frame - (DWORD)(site + 5);
    VirtualProtect(site, 5, old, &old);
    return "hooked CGame::Process";
}

BOOL __stdcall DllMain(HANDLE self, DWORD reason, void *reserved) {
    if (reason == 1) {
        char path[520];
        DWORD n = GetModuleFileNameA(self, path, 512);
        base = (DWORD)GetModuleHandleA(0);
        if (n > 4 && n < 512) {
            path[n - 3] = 'l'; path[n - 2] = 'o'; path[n - 1] = 'g';
            logFile = CreateFileA(path, 0x40000000, 1, 0, 2, 0x80, 0);
        }
        logText(install());
    }
    return 1;
}
