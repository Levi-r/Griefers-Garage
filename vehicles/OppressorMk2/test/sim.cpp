// A stand-in ViceHook.dll: simple physics and a scripted ride, to test the plugin without the game.
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#define EX extern "C" __declspec(dllexport)
struct Ent { uint64_t a, b; };
struct Vec { float x, y, z, w; };
struct Pad { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
struct Mouse { uint32_t size; float x, y; BOOL inside; uint32_t buttons; int32_t wheel; };
typedef void (*KeyHandler)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
struct Menu { uint32_t size, a[7]; const char* v; void* ctx; void* f[31]; };
struct E { int kind; Vec p, v, r; bool grav, dead, attached; };  // kind 0 ped 1 vehicle 2 object
static std::map<uint64_t, E> W;
static uint64_t nextId = 100, bike, target, lastKey;
static int shots, sounds, live[4096], lastSound; static bool realMode, ghostMode, jetMode; static uint32_t jetGun, lastShot; static uint64_t shell;
static bool degrees, wall, spawnFails, inView = true;
static void *hostF; struct Script { void (*fn)(); void* fiber; DWORD wake; }; static std::vector<Script> scripts; static size_t current;
static void (*unloadFn)();
static KeyHandler keyFn;
static uint64_t args[64], ret[16]; static int argc; static uint64_t nid;
static uint64_t seat;  // vehicle the player drives
static Pad pad; static bool padOn; static uint32_t mouse;
static int explosions, unknown, knock = -1, notes, fxLive; static Vec lastBoom; static uint32_t blocked; static bool keyBlocked[256];
static const float G = 10.f;
static Vec vec(int i) { Vec v; memcpy(&v, &args[i], 16); return v; }
static float f(int i) { float v; memcpy(&v, &args[i], 4); return v; }
static void rv(Vec v) { memcpy(ret, &v, 16); }
static float U() { return degrees ? 57.29578f : 1; }
static Vec fwd(const E& e) { float p = e.r.x, y = e.r.z; return {-sinf(y) * cosf(p), cosf(y) * cosf(p), sinf(p), 0}; }
EX void scriptRegister(HMODULE, void (*m)()) { scripts.push_back({m, nullptr, 0}); }
EX void scriptUnregister(HMODULE) {}
EX void scriptWait(DWORD ms) { scripts[current].wake = GetTickCount() + ms; SwitchToFiber(hostF); }
EX void nativeInit(uint64_t id) { nid = id; argc = 0; }
EX void nativePush64(uint64_t c) { args[argc++] = c; }
static bool seg(Vec a, Vec b, Vec c, float r) {
    float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, l = dx * dx + dy * dy + dz * dz;
    float t = l > 0 ? ((c.x - a.x) * dx + (c.y - a.y) * dy + (c.z - a.z) * dz) / l : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
    float x = a.x + dx * t - c.x, y = a.y + dy * t - c.y, z = a.z + dz * t - c.z; return x * x + y * y + z * z < r * r;
}
static int shellRoom, shellSpawns; static uint64_t shellFirst; static bool hidden, faded; static int shownAgain; static std::vector<Vec> shellOffs;  // how many of the model's pieces the game knows
static Vec spin; static int snaps, lists, redLines, whiteLines; static bool sweepWorks = true, cover, badClock; static uint64_t sEnt[2]; static bool sHits[2]; static uint64_t manned, copCar, thug; static float gameStep; static int flown, boomType; static bool stuck; static size_t N() { size_t n = 0; for (auto& x : W) n += x.second.kind != 4; return n; }
static int mine, theft, ik[2]; static Vec ikAt[2]; static int beeps, tones; static float slowest;
static uint32_t jetKey; static bool pHit; static Vec pAt;
EX uint64_t* nativeCall() {
    memset(ret, 0, sizeof ret);
    auto it = W.find(args[0]); E* e = it == W.end() ? nullptr : &it->second;
    auto need = [&](int n) { if (argc != n) { printf("BAD ARGC native %016llX: %d, want %d\n", nid, argc, n); unknown++; } };
    switch (nid) {
    case 0x6471F11FF69D8A77: ret[0] = 1, ret[1] = 7; break;
    case 0xD1F0E9882BD42914: need(2); ret[0] = e != nullptr; break;
    case 0x18AFB44582A4E077: need(2); ret[0] = e && e->dead; break;
    case 0x6C660BB25792A0F9: need(3); if (e) rv(e->p); break;
    case 0xA44F6468DBED263F: need(2); if (e) rv(fwd(*e)); break;
    case 0x3CD34B701F635079: need(3); if (e) rv({e->r.x * U(), e->r.y * U(), e->r.z * U(), 0}); break;
    case 0x0121BBE16337CEB2: need(6); if (args[0] == bike) snaps++; if (e) { Vec r = vec(2); e->r = {r.x / U(), r.y / U(), r.z / U(), 0}; } break;
    case 0x91692E90E3664484: need(4); if (e) e->v = vec(2); break;
    case 0x6C024422F1CAC1EA: need(4); if (args[0] == bike) spin = vec(2); break;
    case 0x588ADBCC60B33179: need(3); if (e) e->grav = args[2] != 0; break;
    case 0xF6740262543ACD06: need(2); break;
    case 0x1D4867B52FB3052E: need(0); ret[0] = 5; break;
    case 0x9D26A0FB82422FB7: need(2); ret[0] = args[0] == 78 ? 0xA49E591C : 0x1234; break;
    case 0x9959D871B7A60E03: need(4); if (args[2] != 1) puts("BAD combat with whom"), unknown++; ret[0] = thug && args[0] == thug; break;
    case 0xE2618458F20896D4: need(4); if (args[0] != bike || args[2]) puts("BAD fades something else"), unknown++; faded = true; break;
    case 0xB88626548BB4610B: need(2); if (args[0] == bike) faded = false; break;
    case 0x5650E9B5DFB780F2: case 0x805BFB3500369134: need(2); ret[0] = 1; break;
    case 0xEB31C3C7A18DFDD6: need(0); { float t = badClock ? 0.f : gameStep; memcpy(ret, &t, 4); } break;
    case 0x7075537FD7A862E4: { need(9); Vec a = vec(0), b = vec(2); int w = (args[5] & 2) ? 0 : 1; sHits[w] = false; ret[0] = 6 + w; if (sweepWorks) { float bd = 1e9f; for (auto& x : W) if (x.first != args[6] && x.second.kind == ((args[5] & 2) ? 1 : 5) && seg(a, b, x.second.p, f(4) + 1.8f)) { float d = hypotf(x.second.p.x - a.x, x.second.p.y - a.y); if (d < bd) bd = d, sHits[w] = true, sEnt[w] = x.first; } } break; }
    case 0x8F49AC9944BF22DD: need(3); if (manned && args[0] == manned) ret[0] = 77, ret[1] = 7; if (copCar && args[0] == copCar) ret[0] = 78, ret[1] = 7; if (seat && args[0] == seat) ret[0] = 1, ret[1] = 7; break;
    case 0x61E3F9C208A4F29D: need(5); seat = args[2]; if (mine != 7) theft++; break;
    case 0x12C6863A44A5C057: need(3); if (args[0] == bike && args[2]) mine |= 1; break;
    case 0x200DA36593CD037E: need(3); if (args[0] == bike && !args[2]) mine |= 2; break;
    case 0x02AFE25D3E7BD0BF: need(3); if (args[0] == bike && !args[2]) mine |= 4; break;
    case 0x903113263CD8863E: { need(11); int w = int(args[2]) - 3; if (args[0] != 1 || w < 0 || w > 1 || args[3] != bike || int(args[5]) != -1) puts("BAD hands"), unknown++; else ik[w]++, ikAt[w] = vec(6); break; }
    case 0xBF1794B1E83F8039: need(5); if (e) rv(e->p); break;
    case 0xD3651963B68394E5: need(4); if (e) { Vec p = vec(2); rv({p.x - e->p.x, p.y - e->p.y, p.z - e->p.z, 0}); } break;
    case 0xE2DA35F466854298: need(5); ret[0] = args[0] == 1 && seat != 0; break;
    case 0x3465D18749B305EB: need(5); break;
    case 0xE4B883B7859ACA96: need(3); knock = int(args[2]); break;
    case 0x42E65B68B32C7387: need(1); W.erase(reinterpret_cast<Ent*>(args[0])->a); break;
    case 0xBE729DC69D64058B: need(1); break;
    case 0x9B2B2FE927B56E85: need(9); if (args[0] != 1 || args[1] != 7) puts("BAD explosion owner"), unknown++; explosions++; lastBoom = vec(2); boomType = int(args[4]);
        for (auto& x : W) if ((x.second.kind == 1 || x.second.kind == 5) && seg(lastBoom, lastBoom, x.second.p, 5)) x.second.dead = true; break;
    case 0xF206D80B2D261FB3: need(7); break;
    case 0x5CE1AA79C886F927: { need(8); Vec a = vec(0), b = vec(2); pHit = false; ret[0] = 5;
        if (a.z > G && b.z <= G) { float t = (a.z - G) / (a.z - b.z); pHit = true; pAt = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, G, 0}; }
        if (cover && args[4] == 1 && fabsf(b.z - a.z) < 40) pHit = true, pAt = {(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2, 0};
        if (args[4] & 2) for (auto& x : W) if (x.first != args[5] && x.second.kind == 1 && seg(a, b, x.second.p, 1.8f)) pHit = true, pAt = x.second.p;
        break; }
    case 0xAEF704E212175383: need(6); ret[0] = 2; if (args[0] == 6 || args[0] == 7) { int w = int(args[0]) - 6; *(uint64_t*)args[1] = sHits[w]; if (sHits[w]) ((uint64_t*)args[4])[0] = sEnt[w], ((uint64_t*)args[4])[1] = 9; break; } *(uint64_t*)args[1] = pHit; memcpy((void*)args[2], &pAt, 16); break;
    case 0x3374F13934AF2850: need(4); ret[0] = 1; *(float*)args[2] = .5f; *(float*)args[3] = .5f; break;
    case 0x6EC70A299A448D0D: need(1); ret[0] = args[0] == 0xC27BFEA1u; if (!ret[0]) unknown++, puts("BAD core hash"); break;
    case 0x43F2B1700D4DCAC4: case 0x3DCB22ED5EF24F80: need(1); break;
    case 0x98DF1D7AC33CD18C: need(11); ret[0] = 1000 + ++fxLive; break;
    case 0x5841BD5608DDAE5F: need(13); ret[0] = 1000 + ++fxLive; break;
    case 0x36B017C42C5B56A0: need(5); break;
    case 0xF774ECC4DD68F0C5: need(2); fxLive--; break;
    case 0xF6BAC47309907DF6: need(5); break;
    case 0x37B27ED0E86B4B03: need(3); if (args[0] == bike) hidden = !args[2]; else if (args[2] && (args[0] == 1 || (e && e->attached))) shownAgain++; else if (e && (e->kind == 2 || e->kind == 4) && !e->attached) { e->kind = 4; e->dead = !args[2]; if (args[2]) flown++; } else puts("BAD hides something else"), unknown++; break;
    case 0x53E25C7ADC65CCAE: need(8); if (e && e->kind == 4) e->p = vec(2); else puts("BAD moves something else"), unknown++; break;
    case 0x54F86920946442C7: need(14); if (e) e->attached = args[2] == bike; if (shellRoom) shellOffs.push_back(vec(5)); break;
    case 0x6DEF2C9A2589560C: need(2); ret[0] = args[0] == 50 ? 0 : 0; if (args[0] == 50) ret[0] = jetKey; break;
    case 0xA30CCB4C6C838EE9: need(1); ret[0] = realMode || ghostMode || (jetMode && args[0] == 0xABCD1234u); break;
    case 0x32C7CD23EFE8A7D4: need(3); if (seat == 50) ret[0] = 1, *(uint32_t*)args[2] = jetGun; break;
    case 0xF485D0741C588BD1: { need(16); shots++; lastShot = uint32_t(args[6]); if (args[12] != bike || args[14] != 1 || args[7] != 1) puts("BAD shot owner"), unknown++;
        if (ghostMode) break; Vec a = vec(0), b = vec(2); float x = b.x - a.x, y = b.y - a.y, z = b.z - a.z, l = sqrtf(x * x + y * y + z * z);
        shell = nextId++; W[shell] = {3, a, {x / l * 60, y / l * 60, z / l * 60, 0}, {}, false, false, false}; break; }
    case 0x26129B3B0AE36455: need(5); ret[0] = jetMode && seat == 50 ? args[2] == 0xABCD1234u : 0; break;
    case 0x9EFA59526A876795: need(8); if (W.count(shell)) ret[0] = 1, ((uint64_t*)args[5])[0] = shell, ((uint64_t*)args[5])[1] = 9; break;
    default: printf("UNKNOWN native %016llX\n", nid); unknown++;
    }
    return ret;
}
EX void keyboardHandlerRegister(KeyHandler h) { keyFn = h; }
EX void keyboardHandlerUnregister(KeyHandler) { keyFn = nullptr; }
EX void blockGameInput(uint32_t w) { blocked |= w; }
EX void blockGameKey(int k) { keyBlocked[k] = true; }
EX BOOL getPadState(Pad* p) { *p = pad; return padOn; }
EX BOOL getMouseState(Mouse* m) { m->buttons = mouse; return TRUE; }
EX BOOL gameInView() { return inView; }
EX void drawRect(float, float, float, float, uint32_t) {}
EX void drawText(const char*, float, float, float, uint32_t, int) {}
static int polys; EX void drawPoly(const float* q, int n, uint32_t) { polys++; for (int i = 0; i < n * 2; i++) if (!(q[i] > 0 && q[i] < 1)) unknown++, puts("BAD poly"); }
EX void drawLine(float, float, float, float, float, uint32_t c) { if (c == 0xFF2020FFu) redLines++; else whiteLines++; }
EX void showNotification(const char*) { notes++; }
EX BOOL spawnVehicle(uint64_t key, Vec p, float h, Ent* o) {
    for (int i = 0; i < 3; i++) scriptWait(0);
    lastKey = key; if (spawnFails) return FALSE;
    mine = 0; bike = nextId++; W[bike] = {1, p, {}, {0, 0, h, 0}, true, false, false}; *o = {bike, 9}; return TRUE;
}
EX BOOL spawnObject(uint64_t k, Vec p, Ent* o) { scriptWait(0); if (k != 0x5EEC83710C1DA22Bull) { if (!shellSpawns) shellFirst = k; if (stuck) { for (int i = 0; i < 300; i++) scriptWait(0); return FALSE; } if (shellSpawns >= shellRoom) return FALSE; shellSpawns++; } W[nextId] = {2, p, {}, {}, true, false, false}; *o = {nextId++, 9}; return TRUE; }
EX int worldGetAll(int, Ent* o, int cap) { lists++; int n = 0; for (auto& x : W) if (x.second.kind == 1) { if (n < cap) o[n] = {x.first, 9}; n++; } return n; }
EX int audioPlay(const wchar_t* p, float, BOOL) { if (wcsstr(p, L"locked.wav")) tones++; else beeps++; if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) printf("NO FILE %ls\n", p), unknown++; return ++lastSound; }
EX int audioPlayAt(const wchar_t* p, Vec, float, float, BOOL) { if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES) printf("NO FILE %ls\n", p), unknown++; sounds++; live[++lastSound] = 1; return lastSound; }
EX BOOL audioMove(int, Vec) { return TRUE; }
EX BOOL audioStop(int id) { live[id] = 0; return TRUE; }
static void (*menuCall)(void*); static int menuRows;
static uint32_t mCreate(void*, const char*) { return 1; }
static uint32_t mAction(void*, uint32_t, const char*, const char*, void (*f)(void*), void*) { if (!menuRows++) menuCall = f; return 1; }
static uint32_t mToggle(void*, uint32_t, const char*, const char*, int32_t, void (*)(void*, int32_t), void*) { menuRows++; return 1; }
static uint32_t mInfo(void*, uint32_t, const char*, const char*, void (*f)(void*, char*, uint32_t), void*) { char b[96]; f(nullptr, b, 96); menuRows++; return 1; }
static uint32_t menuState; static uint32_t mState(void*) { return menuState; }
EX void unloadHandlerRegister(HMODULE, void (*h)()) { unloadFn = h; }
static void WINAPI fiber(void* f) { reinterpret_cast<void (*)()>(f)(); }
static LARGE_INTEGER F, L;
static void frame() {
    static const int wait = getenv("SIM_FRAME_MS") ? atoi(getenv("SIM_FRAME_MS")) : 15; Sleep(wait);  // for trying other frame rates
    LARGE_INTEGER n; QueryPerformanceCounter(&n); float dt = float(double(n.QuadPart - L.QuadPart) / F.QuadPart); L = n;
    if (dt > .1f) dt = .1f;
    gameStep = dt; slowest = fmaxf(slowest, dt);
    std::vector<uint64_t> gone;
    for (auto& x : W) if (x.second.kind == 3) { E& e = x.second; e.p.x += e.v.x * dt, e.p.y += e.v.y * dt, e.p.z += e.v.z * dt;
        bool hit = e.p.z < G; for (auto& c : W) if ((c.second.kind == 1 || c.second.kind == 5) && c.first != bike && seg(e.p, e.p, c.second.p, 3)) c.second.dead = hit = true;
        if (hit) gone.push_back(x.first); }
    for (uint64_t g : gone) W.erase(g);
    for (auto& x : W) { E& e = x.second; if (e.kind != 1) continue;
        if (e.grav) e.v.z -= 9.8f * dt;
        e.p.x += e.v.x * dt, e.p.y += e.v.y * dt, e.p.z += e.v.z * dt;
        if (wall && x.first == bike && e.p.y > 60) e.p.y = 60;
        if (e.p.z < G + .4f) e.p.z = G + .4f, e.v.z = 0; }
    if (seat) W[1].p = W[seat].p;
    for (current = 0; current < scripts.size(); current++) if (GetTickCount() >= scripts[current].wake) SwitchToFiber(scripts[current].fiber);
}
static void run(float s) { for (float t = 0; t < s; t += gameStep) frame(); }  // simulated seconds, so a busy machine changes nothing
static void delivered() { ULONGLONG t = GetTickCount64(); while (!notes && GetTickCount64() - t < 8000) frame(); run(.6f); }  // a delivery ends with a notification
static void key(int k, bool d) { keyFn(k, 1, 0, 0, 0, !d, !d); }
static int bad;
static void check(const char* n, bool ok) { printf("%s  %s", ok ? "PASS" : "FAIL", n); if (!ok) bad++;
    if (W.count(bike)) { E& e = W[bike]; printf("   [pos %.1f %.1f %.1f vel %.1f %.1f %.1f pitch %.2f roll %.2f yaw %.2f]", e.p.x, e.p.y, e.p.z, e.v.x, e.v.y, e.v.z, e.r.x, e.r.y, e.r.z); } puts(""); }
static uint64_t podsOn() { size_t n = 0; for (auto& x : W) n += x.second.kind == 2 && x.second.attached; return n > 2 ? 0 : n; }
static float spd() { Vec v = W[bike].v; return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
EX int simRun(const char* asi, const char* mode, uint64_t want) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string m = mode; degrees = m == "degrees";
    QueryPerformanceFrequency(&F); QueryPerformanceCounter(&L);
    float h0 = m == "degrees" ? 2.0f : 0;
    W[1] = {0, {0, 0, G + 1, 0}, {}, {0, 0, h0, 0}, false, false, false};
    if (!LoadLibraryA(asi)) { printf("FAIL load %lu\n", GetLastError()); return 99; }
    hostF = ConvertThreadToFiber(nullptr); for (auto& x : scripts) x.fiber = CreateFiber(1 << 20, fiber, (void*)x.fn);
    realMode = m == "real", ghostMode = m == "ghost", badClock = m == "degrees", sweepWorks = m != "nosweep", jetMode = m == "jet"; jetKey = uint32_t(want);
    run(.2f); notes = 0;
    if (m == "jet") {
        W[50] = {1, {50, 0, G + 5, 0}, {}, {}, false, false, false}; seat = 50; jetGun = 0x11111111; run(.6f);
        char v[32]; GetPrivateProfileStringA("oppressor", "jet_missile", "0", v, 32, ".\\OppressorMk2\\OppressorMk2.ini"); check("the jet's cannon isn't taken for a missile", !strcmp(v, "0"));
        jetGun = 0xABCD1234; run(.6f); GetPrivateProfileStringA("oppressor", "jet_missile", "0", v, 32, ".\\OppressorMk2\\OppressorMk2.ini"); check("a missile fired from the jet is copied and saved", !strcmp(v, "ABCD1234"));
        seat = 0; run(.3f); W.erase(50); key('B', true); key('B', false); run(1.2f); key('T', true); run(.1f); key('T', false); run(.2f);
        check("the bike fires the copied weapon", shots == 1 && lastShot == 0xABCD1234); return bad + unknown; }
    if (m == "shell") {
        auto call = [] { shellSpawns = 0; shellOffs.clear(); notes = 0; key('B', true); key('B', false); delivered(); };
        CopyFileA("ViceHook.dll", "vicerpf_mods.dll", FALSE); LoadLibraryA(".\\vicerpf_mods.dll"); shellRoom = 5; call();
        check("the real model goes on in 5 pieces with only the bike faded out", seat == bike && shellFirst == 0xE4FD00BDC9A868CAull && shellSpawns == 5 && !podsOn() && N() == 7 && !hidden && faded && shellOffs.size() == 5);
        ik[0] = ik[1] = 0; run(.3f); check("both hands go to the grips", ik[0] > 5 && ik[1] > 5 && ikAt[0].x < -.2f && ikAt[1].x > .2f && fabsf(ikAt[0].x + ikAt[1].x) < .02f && ikAt[1].y > .4f && ikAt[1].z > .4f);
        run(1.2f); key('N', true); run(.1f); key('N', false); run(.1f); check("N: the plain bike shows again", !faded && !hidden);
        shownAgain = 0; key('N', true); run(.1f); key('N', false); run(.1f); check("N again: only the bike fades, nothing is hidden", faded && !hidden);
        run(1.5f); check("it hovers", fabsf(W[bike].p.z - G - .9f) < .35f && knock == 1);
        key('W', true); key('E', true); run(1); check("the boost still flames", fxLive >= 2); key('W', false); key('E', false); run(1);
        seat = 0; run(.2f); W[1].p = W[bike].p; call(); check("on again on the next bike", faded && !hidden && !podsOn() && N() == 7);
        seat = 0; run(.2f); W[1].p = W[bike].p; shellRoom = 3; call();
        check("a missing piece: none stay, the bike shows with its pods", seat == bike && podsOn() == 2 && N() == 4 && !hidden);
        seat = 0; run(.2f); unloadFn(); check("a reload leaves the plain bike, nothing else", !hidden && W[bike].grav && fxLive == 0 && W.size() == 2);
        return bad + unknown; }
    if (m == "stuck") {
        CopyFileA("ViceHook.dll", "vicerpf_mods.dll", FALSE); LoadLibraryA(".\\vicerpf_mods.dll"); stuck = true;
        ULONGLONG t0 = GetTickCount64(); key('B', true); key('B', false); while (!seat && GetTickCount64() - t0 < 9000) frame(); const ULONGLONG t = GetTickCount64() - t0; printf("seated after %llu ms\n", t);
        check("a model that never loads doesn't hold up the delivery", seat == bike && t < 1500);
        run(1); check("it already hovers", fabsf(W[bike].p.z - G - .9f) < .35f && !W[bike].grav);
        key('W', true); run(1.5f); key('W', false); check("and flies", spd() > 20); key('T', true); run(.1f); key('T', false); run(.2f); check("and fires", flown == 1);
        for (int i = 0; i < 60 && podsOn() != 2; i++) run(.25f); check("the pods come when the game gives up", podsOn() == 2 && shellSpawns == 0);
        return bad + unknown; }
    if (m == "spawnfail") { spawnFails = true; key('B', true); key('B', false); run(.5f); check("a failed spawn tells the player and leaves them on foot", notes == 1 && !seat); return bad + unknown; }
    if (m == "pad") {
        padOn = true; pad.buttons = 0x0001; run(.2f); check("d-pad up alone calls nothing", !seat);
        pad.buttons = 0x0201; run(.3f); check("R1 + d-pad up opens the wheel", !seat && polys > 0);
        pad.buttons = 0x0200; run(.2f); check("it stays open while R1 is held", !seat); pad.buttons = 0x2200; run(.1f); pad.buttons = 0; run(.5f); check("circle cancels", !seat && N() == 1);
        pad.buttons = 0x0201; run(.2f); pad.buttons = 0x0200; pad.rx = 32767; run(.1f); pad.rx = 0; pad.buttons = 0; run(.6f); check("stick right picks slot 3, an added vehicle", seat && lastKey == 0xC5DFEB180225A12Aull && N() == 2);
        seat = 0; W.erase(bike); bike = 0; run(.2f); notes = 0; pad.buttons = 0x0201; run(.1f); pad.buttons = 0; run(.7f); check("a tap delivers the Oppressor", seat && notes == 1); padOn = false;
    } else if (m == "degrees") {
        HMODULE a = GetModuleHandleA("OppressorMk2.asi"); Menu t = {sizeof(Menu)}; t.f[3] = (void*)mCreate; t.f[5] = (void*)mAction; t.f[6] = (void*)mToggle; t.f[11] = (void*)mInfo; t.f[27] = (void*)mState;
        char info[256] = {}; *(uint32_t*)info = 212; int i1 = ((int (*)(void*))GetProcAddress(a, "kerosene_addon_info"))(info);
        static Menu keep; keep = t; int i2 = ((int (*)(const void*))GetProcAddress(a, "kerosene_addon_init"))(&keep);
        check("the menu page registers", i1 == 0 && i2 == 0 && menuRows == 5 && !strcmp(info + 16, "local.oppressor-mk2")); menuCall(nullptr); { ULONGLONG t0 = GetTickCount64(); while (N() < 4 && GetTickCount64() - t0 < 3000) run(.05f); run(.1f); printf("menu delivery took %llu ms\n", GetTickCount64() - t0); }
    } else { key('B', true); key('B', false); delivered(); }
    check("model key matches the game's", lastKey == want);
    check("the bike is the player's before they get on: no theft", mine == 7 && !theft);
    check("without the model the hands are left alone", !ik[0] && !ik[1]);
    check("delivered, player seated, 2 parts attached", seat == bike && N() == 4 && podsOn() == 2);
    run(1.5f); E& b = W[bike];
    check("hovers with no input", fabsf(b.p.z - G - .9f) < .35f && !b.grav && knock == 1 && spd() < .5f);
    if (m == "radians" || m == "degrees") { run(1); int s0 = snaps; float lo = 1e9f, hi = -1e9f, most = 0; for (int i = 0; i < 90; i++) { float z = b.p.z; frame(); lo = fminf(lo, b.p.z), hi = fmaxf(hi, b.p.z), most = fmaxf(most, fabsf(b.v.z)); (void)z; }
        printf("idle: %.3f m of travel, fastest %.2f m/s, angle set %d times\n", hi - lo, most, snaps - s0); check("standing still: it stays put", hi - lo < .02f && most < .05f); }
    if (m == "smooth") {
        auto fly = [&](float secs) { float worst = 0; ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < secs * 1000) { float v = b.v.z; frame(); worst = fmaxf(worst, fabsf(b.v.z - v) / fmaxf(gameStep, .016f)); } return worst; };
        key('W', true); run(5); int s1 = snaps; float a = fly(2); printf("straight: height speed changes by up to %.1f m/s2, angle set %d times\n", a, snaps - s1); check("straight ahead nothing shakes it", a < 3);
        key(VK_CONTROL, true); a = fly(3); printf("into a climb: up to %.1f m/s2\n", a); check("a climb starts without a kick", a < 90);
        run(2); s1 = snaps; a = fly(2); printf("steady climb: up to %.1f m/s2, angle set %d times\n", a, snaps - s1); check("a steady climb is steady", a < 3);
        key(VK_CONTROL, false); key('W', false); run(9); key(VK_CONTROL, true); key('W', true); a = fly(2.5f); printf("again from standing: up to %.1f m/s2\n", a);
        return bad + unknown; }
    if (m == "lock" || m == "nosweep") {
        auto car = [&](float ahead, float degs) { float a = b.r.z - degs / 57.29578f; uint64_t id = nextId++; W[id] = {1, {b.p.x - sinf(a) * ahead, b.p.y + cosf(a) * ahead, b.p.z, 0}, {}, {}, false, false, false}; return id; };
        auto fire = [] { key('T', true); run(.1f); key('T', false); };
        // Around 30 fps and below it may lock the parked car just before it moves on to the driven one: a tone for each is right.
        redLines = whiteLines = 0; slowest = 0; run(.3f); check("nothing ahead: a white cross, no red", whiteLines > 0 && !redLines);
        uint64_t parked = car(110, 2), traffic = car(130, -7); manned = traffic;
        ULONGLONG t0 = GetTickCount64(); redLines = 0; while (!redLines && GetTickCount64() - t0 < 5000) frame(); printf("locked after %llu ms\n", GetTickCount64() - t0);
        check("the box turns red after a moment", redLines && GetTickCount64() - t0 > 450);
        beeps = 0; run(1); printf("lock sounds: %d tones, %d beeps, slowest frame %.0f ms\n", tones, beeps, slowest * 1000); check("one longer tone at the lock, quick beeps while it holds", (tones == 1 || (tones == 2 && slowest > .03f)) && beeps >= 2 && beeps <= 6);
        uint64_t rival = car(150, 3); run(1); fire(); run(3);
        check("it locks the driven car, not the parked one, and holds it", W[traffic].dead && !W[parked].dead && !W[rival].dead);
        W.erase(traffic); W.erase(rival); W.erase(parked); run(1);
        traffic = car(120, 1); manned = traffic; run(3.6f); check("a civilian is locked when nobody else is there", redLines > 0);
        copCar = car(150, -9); run(4); fire(); run(3); check("a cop car takes over from a civilian right ahead", W[copCar].dead && !W[traffic].dead);
        W.erase(copCar); copCar = 0; W.erase(traffic); manned = 0; run(1); 
        if (sweepWorks) { uint64_t walker = car(100, 1); W[walker].kind = 5; redLines = 0; run(2.5f); check("a passer-by is never locked", !redLines);
            thug = car(120, 7); W[thug].kind = 5; run(2.5f); fire(); run(3); check("someone on foot who fights you is", W[thug].dead && !W[walker].dead); W.erase(thug); thug = 0; W.erase(walker); }
 run(.8f); redLines = 0; run(.3f); check("nothing left: the red goes", !redLines);
        cover = true; uint64_t hidden2 = car(120, 6); run(3.5f); check("no lock through a building", !redLines); fire(); run(3); check("without a lock it flies straight", !W[hidden2].dead);
        cover = false; run(3.6f); check("in sight again: locked", redLines > 0);
        key('M', true); run(.1f); key('M', false); run(.3f); redLines = 0; run(.3f); check("homing off: no lock", !redLines);
        W.erase(hidden2); if (sweepWorks) { uint64_t low = car(110, 3); W[low].p.z -= 22; redLines = 0; run(3); check("homing off: a car below is ignored", !redLines); key('M', true); run(.1f); key('M', false); run(3); check("homing on: a car well below the nose is locked", redLines > 0); key('M', true); run(.1f); key('M', false); run(.2f); W.erase(low); }
        car(120, 6); lists = 0; key('M', true); run(.1f); key('M', false); run(5); printf("full lists in 5 s: %d\n", lists);
        check(sweepWorks ? "the costly list isn't used at all" : "without the sweep the list still comes", sweepWorks ? lists == 0 : lists >= 1 && lists <= 2 && redLines);
        return bad + unknown; }
    if (m == "wall") { wall = true; key('W', true); run(5); check("a wall takes the speed away", spd() < 40 && b.p.y <= 60); key('W', false); wall = false; run(3); check("still hovers after the crash", b.p.z > G + .5f); return bad + unknown; }
    if (m == "real" || m == "ghost") {
        Vec d = fwd(b); target = nextId++; W[target] = {1, {b.p.x + d.x * 120 - d.y * 15, b.p.y + d.y * 120 + d.x * 15, b.p.z + 3, 0}, {}, {}, false, false, false};
        run(1.4f); key('T', true); run(.1f); key('T', false); run(3);
        if (m == "real") { check("the game's own jet missile is fired, steered and hits", shots == 1 && lastShot == 0xCF0896E0u && W[target].dead && explosions == 0); return bad + unknown; }
        check("a weapon that never appears becomes the mod's missile and still hits", shots == 1 && W[target].dead && explosions == 1 && boomType == 38 && flown == 1);
        for (int i = 0; i < 4; i++) { key('T', true); run(.1f); key('T', false); run(.6f); }
        check("a weapon that failed isn't tried again", shots == 1 && flown >= 5); return bad + unknown; }
    if (m == "pad") {
        padOn = true; pad.rt = 255; run(3); check("pad: RT accelerates", spd() > 45);
        pad.ly = -32768; run(1.5f); check("pad: stick back climbs", b.r.x > .5f && b.v.z > 10); pad.ly = 0;
        pad.buttons = 0x0040; run(1); check("pad: L3 boosts", spd() > 60);
        pad.buttons = 0x1000; run(.2f); check("pad: cross fires with sound, kept from the game", fxLive > 0 && sounds >= 2 && (blocked & 2)); pad.buttons = 0; pad.rt = 0; run(4);
        pad.ly = -32768; pad.rt = 255; run(3); pad.ly = 0; pad.rt = 0; float hi = b.p.z; pad.buttons = 0x0200; for (int i = 0; i < 40 && b.p.z > G + 1.5f; i++) run(.5f); run(1); check("pad: R1 brakes and descends to a hover", hi > G + 20 && b.p.z < G + 2 && b.p.z > G + .5f);
        int n0 = notes; pad.buttons = 0x4000; run(.1f); pad.buttons = 0; run(.1f); check("pad: square switches homing", notes == n0 + 1); padOn = false;
        run(.5f); b.dead = true; run(.3f); check("destroyed: parts and effects cleaned up", b.grav && N() == 2 && knock == 0); run(6.5f); check("no effect leaks", fxLive == 0);
        return bad + unknown;
    }
    Vec p0 = b.p, d0 = fwd(b); key('W', true); run(3);
    check("W accelerates along the nose", spd() > 45 && (b.p.x - p0.x) * d0.x + (b.p.y - p0.y) * d0.y > 60);
    check("level flight holds its height", fabsf(b.p.z - G - .9f) < 1);
    float z = b.p.z; key(VK_CONTROL, true); run(1.5f); check("Ctrl leans back and climbs", b.r.x > .5f && b.p.z > z + 10); key(VK_CONTROL, false);
    run(2.5f); check("let go: the nose levels", fabsf(b.r.x) < .08f);
    float y = b.r.z; key('D', true); run(.8f); check("D turns right and banks right", remainderf(b.r.z - y, 6.2831853f) < -.4f && b.r.y > .3f); key('D', false); run(1); check("banking levels out", fabsf(b.r.y) < .05f);
    key('E', true); run(1.2f); check("E boosts past top speed", spd() > 65 && fxLive >= 2); check("E, Shift, Ctrl, Space and clicks are kept from the game", keyBlocked['E'] && keyBlocked[VK_SHIFT] && keyBlocked[VK_CONTROL] && keyBlocked[VK_SPACE] && (blocked & 4)); run(1.2f); key('E', false);
    run(.3f); check("boost runs dry, flames stop", fxLive == 0);
    key('W', false); key(VK_SPACE, true); run(2.5f); check("Space stops it and brings it straight down", hypotf(b.v.x, b.v.y) < 2 && (b.v.z < -10 || b.p.z < G + 2)); key(VK_SPACE, false); run(1); check("let go of Space: it holds its height", spd() < 2);
    Vec d = fwd(b); target = nextId++; W[target] = {1, {b.p.x + d.x * 120 - d.y * 15, b.p.y + d.y * 120 + d.x * 15, b.p.z, 0}, {}, {}, false, false, false};
    run(1.4f); mouse = 1; run(.1f); mouse = 0; run(3);
    check("a missile homes on an off-axis car and destroys it", explosions >= 1 && boomType == 38 && flown == 1 && shots == 0 && W[target].dead && !b.dead);
    int ex = explosions; key(VK_SHIFT, true); key('W', true); run(6); check("a full dive never goes into the ground", b.p.z > G + .5f && explosions == ex); key(VK_SHIFT, false);
    inView = false; run(4); inView = true; check("alt-tab lets go of held keys", spd() < 25); 
    run(3); seat = 0; run(.3f); check("getting off gives gravity and the rider back", b.grav && knock == 0);
    seat = bike; run(.5f); check("getting back on flies again", !b.grav && knock == 1);
    seat = 0; run(.1f); W[1].p = b.p; uint64_t old = bike; notes = 0; key('B', true); key('B', false); delivered(); check("a second delivery replaces the first", bike != old && !W.count(old) && N() == 5);
    unloadFn(); { int on = 0; for (int i : live) on += i; check("no moving sound is left on", on <= 0 || on == sounds - 0 ? on == 0 : on < sounds); } check("reload cleans up", N() == 3 && W[bike].grav && knock == 0 && fxLive == 0);
    return bad + unknown;
}
