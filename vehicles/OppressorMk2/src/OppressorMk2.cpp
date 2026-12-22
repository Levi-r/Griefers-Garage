// Oppressor Mk II: a ViceHook plugin for story mode.
// The game has no Mk II model, so a bike from the game is flown with the arcade handling the Mk II is known for.
// Native ids and the particle/probe call shapes follow ViceHook's SDK (MIT) and Kerosene's published research notes.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

// ---- ViceHook -----------------------------------------------------------------------------------------
struct Entity {
    uint64_t a = 0, b = 0;
    bool valid() const { return a || b; }
    bool operator==(const Entity& o) const { return a == o.a && b == o.b; }
};
struct Vec { float x = 0, y = 0, z = 0, w = 0; };
struct Pad { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; };
struct Mouse { uint32_t size; float x, y; BOOL inside; uint32_t buttons; int32_t wheel; };
static_assert(sizeof(Entity) == 16 && sizeof(Vec) == 16 && sizeof(Pad) == 12 && sizeof(Mouse) == 24, "ViceHook ABI");
typedef void (*KeyHandler)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);

#define API(X) \
    X(void, scriptRegister, (HMODULE, void (*)())) \
    X(void, scriptUnregister, (HMODULE)) \
    X(void, scriptWait, (DWORD)) \
    X(void, nativeInit, (uint64_t)) \
    X(void, nativePush64, (uint64_t)) \
    X(uint64_t*, nativeCall, ()) \
    X(void, keyboardHandlerRegister, (KeyHandler)) \
    X(void, keyboardHandlerUnregister, (KeyHandler)) \
    X(void, blockGameInput, (uint32_t)) \
    X(void, blockGameKey, (int)) \
    X(BOOL, getPadState, (Pad*)) \
    X(BOOL, getMouseState, (Mouse*)) \
    X(BOOL, gameInView, ()) \
    X(void, drawRect, (float, float, float, float, uint32_t)) \
    X(void, drawText, (const char*, float, float, float, uint32_t, int)) \
    X(void, drawLine, (float, float, float, float, float, uint32_t)) \
    X(void, drawPoly, (const float*, int, uint32_t)) \
    X(void, showNotification, (const char*)) \
    X(BOOL, spawnVehicle, (uint64_t, Vec, float, Entity*)) \
    X(BOOL, spawnObject, (uint64_t, Vec, Entity*)) \
    X(int, worldGetAll, (int, Entity*, int)) \
    X(int, audioPlay, (const wchar_t*, float, BOOL)) \
    X(int, audioPlayAt, (const wchar_t*, Vec, float, float, BOOL)) \
    X(BOOL, audioMove, (int, Vec)) \
    X(BOOL, audioStop, (int)) \
    X(void, unloadHandlerRegister, (HMODULE, void (*)()))
#define DECL(r, n, a) static r(*n) a;
API(DECL)
static bool bindApi() {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return false;
    bool ok = true;
#define BIND(r, n, a) ok &= (n = reinterpret_cast<r(*) a>(GetProcAddress(vh, #n))) != nullptr;
    API(BIND)
    return ok;
}

template <typename T> static void push(const T& v) {
    static_assert(sizeof(T) <= 16, "one or two cells");
    uint64_t c[2] = {};
    memcpy(c, &v, sizeof(T));
    nativePush64(c[0]);
    if constexpr (sizeof(T) > 8) nativePush64(c[1]);
}
template <typename R, typename... A> static R call(uint64_t id, A... args) {
    nativeInit(id);
    (push(args), ...);
    [[maybe_unused]] uint64_t* ret = nativeCall();
    if constexpr (!std::is_void_v<R>) {
        R out{};
        if (ret) memcpy(&out, ret, sizeof(R));
        return out;
    }
}
static bool yes(uint64_t v) { return (v & 0xFF) != 0; }

// ---- Natives ------------------------------------------------------------------------------------------
static Entity me() { return call<Entity>(0x6471F11FF69D8A77); }
static bool exists(Entity e) { return e.valid() && yes(call<uint64_t>(0xD1F0E9882BD42914, e)); }
static bool dead(Entity e) { return yes(call<uint64_t>(0x18AFB44582A4E077, e)); }
static Vec coords(Entity e) { return call<Vec>(0x6C660BB25792A0F9, e, BOOL(FALSE)); }
static Vec forwardOf(Entity e) { return call<Vec>(0xA44F6468DBED263F, e); }
static Vec rotation(Entity e) { return call<Vec>(0x3CD34B701F635079, e, 2); }
static void setRotation(Entity e, Vec r) { call<void>(0x0121BBE16337CEB2, e, r, 2, BOOL(TRUE)); }
static void setVelocity(Entity e, Vec v) { call<void>(0x91692E90E3664484, e, v); }
static void setSpin(Entity e, Vec v) { call<void>(0x6C024422F1CAC1EA, e, v); }
static void place(Entity e, Vec p) { call<void>(0x53E25C7ADC65CCAE, e, p, BOOL(FALSE), BOOL(FALSE), BOOL(FALSE), -1.0f); }
static void show(Entity e, bool on) { call<void>(0x37B27ED0E86B4B03, e, BOOL(on)); }
static void noCollision(Entity e) { call<void>(0xF6BAC47309907DF6, e, BOOL(FALSE), BOOL(FALSE), BOOL(FALSE)); }
static void setGravity(Entity e, bool on) { call<void>(0x588ADBCC60B33179, e, BOOL(on)); }
static Entity driverOf(Entity e) { return call<Entity>(0x8F49AC9944BF22DD, e, -1); }
static void setInto(Entity ped, Entity e) { call<void>(0x61E3F9C208A4F29D, ped, e, -1); }
static bool inVehicle(Entity ped) { return yes(call<uint64_t>(0xE2DA35F466854298, ped, BOOL(FALSE), BOOL(FALSE), BOOL(FALSE))); }
static void engineOn(Entity e) { call<void>(0x3465D18749B305EB, e, BOOL(TRUE), BOOL(TRUE), BOOL(FALSE)); }
static void knockOff(Entity ped, int mode) { call<void>(0xE4B883B7859ACA96, ped, mode); }
// A new vehicle counts as somebody else's: getting on it is reported as a car theft. This makes it the player's.
static void makeMine(Entity e) {
    call<void>(0x12C6863A44A5C057, e, BOOL(TRUE));   // owned by the player
    call<void>(0x200DA36593CD037E, e, BOOL(FALSE));  // not stolen
    call<void>(0x02AFE25D3E7BD0BF, e, BOOL(FALSE));  // taking it is no crime (what you do with it still is)
}
static void remove(Entity& e) {
    if (exists(e)) { Entity d = e; call<void>(0x42E65B68B32C7387, reinterpret_cast<uint64_t>(&d)); }
    e = Entity{};
}
static void release(Entity e) {
    if (exists(e)) { Entity d = e; call<void>(0xBE729DC69D64058B, reinterpret_cast<uint64_t>(&d)); }
}
// 38: EXP_TAG_ROCKET (this game renumbered them: 2 is a molotov here)
// Owned by you, so the game knows whose crime it is.
static void explode(Vec p, float size) { call<void>(0x9B2B2FE927B56E85, me(), p, 38, size, BOOL(TRUE), BOOL(FALSE), 1.0f); }
static void light(Vec p, int r, int g, int b, float range, float power) { call<void>(0xF206D80B2D261FB3, p, r, g, b, range, power); }
// flags: 1 the map, 2 vehicles, 4 peds, 16 props; -1 everything
static bool probe(Vec from, Vec to, int flags, Entity ignore, Vec* at) {
    const int h = call<int>(0x5CE1AA79C886F927, from, to, flags, ignore, 7);
    alignas(16) uint64_t hit[2] = {}, end[2] = {}, normal[2] = {}, ent[2] = {};
    const uint32_t st = call<uint32_t>(0xAEF704E212175383, h, reinterpret_cast<uint64_t>(hit), reinterpret_cast<uint64_t>(end),
                                       reinterpret_cast<uint64_t>(normal), reinterpret_cast<uint64_t>(ent), BOOL(FALSE));
    if (st != 2 || !(hit[0] & 0xFF)) return false;
    memcpy(at, end, sizeof(Vec));
    return true;
}
static bool toScreen(Vec p, float* sx, float* sy) {
    alignas(16) float x[4] = {}, y[4] = {};
    if (!yes(call<uint64_t>(0x3374F13934AF2850, p, reinterpret_cast<uint64_t>(x), reinterpret_cast<uint64_t>(y)))) return false;
    *sx = x[0], *sy = y[0];
    return *sx > 0 && *sx < 1 && *sy > 0 && *sy < 1;
}

// ---- The game's own projectiles --------------------------------------------------------------------------
static uint32_t modelOf(Entity e) { return call<uint32_t>(0x6DEF2C9A2589560C, e); }
static bool weaponValid(uint32_t w) { return w && yes(call<uint64_t>(0xA30CCB4C6C838EE9, w)); }
static bool vehicleWeapon(Entity ped, uint32_t* w) {
    alignas(16) uint64_t out[2] = {};
    if (!yes(call<uint64_t>(0x32C7CD23EFE8A7D4, ped, reinterpret_cast<uint64_t>(out)))) return false;
    *w = uint32_t(out[0]);
    return *w != 0;
}
static void shoot(Vec from, Vec to, uint32_t w, Entity owner, Entity vehicle) {
    call<void>(0xF485D0741C588BD1, from, to, 200, BOOL(TRUE), w, owner, BOOL(TRUE), -1.0f, BOOL(FALSE), vehicle, owner);
}
static bool projectileNear(Vec p, uint32_t w, float range) { return yes(call<uint64_t>(0x26129B3B0AE36455, p, w, range, BOOL(FALSE))); }
static bool projectileOf(Entity ped, uint32_t w, float range, Entity* out) {
    alignas(16) uint64_t at[2] = {}, e[2] = {};
    if (!yes(call<uint64_t>(0x9EFA59526A876795, ped, w, range, reinterpret_cast<uint64_t>(at), reinterpret_cast<uint64_t>(e), BOOL(TRUE), BOOL(FALSE)))) return false;
    out->a = e[0], out->b = e[1];
    return out->valid();
}

// ---- Particle effects (all in the game's own "core" asset) ----------------------------------------------
static uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) h += uint8_t(tolower(*s)), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
static bool fxReady() {
    static const uint32_t core = joaat("core");
    if (yes(call<uint64_t>(0x6EC70A299A448D0D, core))) { call<void>(0x3DCB22ED5EF24F80, int(core)); return true; }
    call<void>(0x43F2B1700D4DCAC4, core);
    return false;
}
static int fxAt(const char* name, Vec p, float scale) {
    return fxReady() ? call<int>(0x98DF1D7AC33CD18C, joaat(name), p, Vec{}, scale, 0, 0, 0, 0, 0) : 0;
}
static int fxOn(const char* name, Entity e, Vec off, float scale) {
    return fxReady() ? call<int>(0x5841BD5608DDAE5F, joaat(name), e, off, Vec{}, scale, 0, 0, 0, 0, 0) : 0;
}
static void fxMove(int h, Vec p) { if (h > 0) call<void>(0x36B017C42C5B56A0, h, p, Vec{}); }
static void fxStop(int& h) { if (h > 0) call<void>(0xF774ECC4DD68F0C5, h, BOOL(FALSE)); h = 0; }

// ---- Maths --------------------------------------------------------------------------------------------
static const float kDeg = 0.0174532925f;
static Vec V(float x, float y, float z) { Vec v; v.x = x, v.y = y, v.z = z; return v; }
static Vec operator+(Vec a, Vec b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static Vec operator-(Vec a, Vec b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static Vec operator*(Vec a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(Vec a) { return std::sqrt(dot(a, a)); }
static Vec unit(Vec a) { const float l = len(a); return l > 1e-4f ? a * (1 / l) : V(0, 1, 0); }
static float clampf(float v, float lo, float hi) { return (std::max)(lo, (std::min)(hi, v)); }
static float toward(float v, float to, float step) { return v < to ? (std::min)(v + step, to) : (std::max)(v - step, to); }
static float ease(float rate, float dt) { return 1 - std::exp(-rate * dt); }
static Vec noseDir(float pitch, float yaw) {
    return V(-std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch));
}
// The game's model key: low 64 bits of MurmurHash3 x64_128, seed 0, of the lower-case name.
static uint64_t modelKey(std::string s) {
    for (char& c : s) c = char(tolower(c));
    auto rot = [](uint64_t x, int r) { return (x << r) | (x >> (64 - r)); };
    auto mix = [](uint64_t k) { k ^= k >> 33, k *= 0xff51afd7ed558ccdull, k ^= k >> 33, k *= 0xc4ceb9fe1a85ec53ull; return k ^ (k >> 33); };
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    uint64_t h1 = 0, h2 = 0;
    size_t i = 0;
    for (; i + 16 <= s.size(); i += 16) {
        uint64_t k1, k2;
        memcpy(&k1, &s[i], 8), memcpy(&k2, &s[i + 8], 8);
        k1 *= c1, k1 = rot(k1, 31), k1 *= c2, h1 ^= k1, h1 = rot(h1, 27) + h2, h1 = h1 * 5 + 0x52dce729;
        k2 *= c2, k2 = rot(k2, 33), k2 *= c1, h2 ^= k2, h2 = rot(h2, 31) + h1, h2 = h2 * 5 + 0x38495ab5;
    }
    uint8_t tail[16] = {};
    memcpy(tail, s.data() + i, s.size() - i);
    uint64_t k1, k2;
    memcpy(&k1, tail, 8), memcpy(&k2, tail + 8, 8);
    k2 *= c2, k2 = rot(k2, 33), k2 *= c1, h2 ^= k2;
    k1 *= c1, k1 = rot(k1, 31), k1 *= c2, h1 ^= k1;
    h1 ^= s.size(), h2 ^= s.size(), h1 += h2, h2 += h1;
    return mix(h1) + mix(h2);
}

// ---- Settings (OppressorMk2\OppressorMk2.ini, in the folder beside the plugin) ----
static struct {
    std::string model = "lectro";
    int spawnKey = 'B', invertPitch = 0, parts = 1, effects = 1, hud = 1, shell = 1, look = 1, hands = 1;
    Vec shellAt{};
    float topSpeed = 57, boostSpeed = 74, turnRate = 95, hoverHeight = 0.9f, lockRange = 300, missileSize = 1.5f, cooldown = 0.45f, volume = 0.7f;
    uint32_t jetWeapon = 0;
} C;
struct Slot { std::string name, what; };  // what: "oppressor", "putaway", or a model from Kerosene\vehicles.txt
static Slot g_slots[8];
static HMODULE g_module;
static std::wstring sideFile(const wchar_t* name) {
    wchar_t p[MAX_PATH * 2] = {};
    GetModuleFileNameW(g_module, p, MAX_PATH * 2);
    std::wstring s = p;
    return s.substr(0, s.find_last_of(L"\\/") + 1) + L"OppressorMk2\\" + name;
}
static void logLine(const char* fmt, ...) {
    static bool first = true;
    FILE* f = nullptr;
    if (_wfopen_s(&f, sideFile(L"OppressorMk2.log").c_str(), first ? L"w" : L"a") || !f) return;
    first = false;
    va_list a;
    va_start(a, fmt);
    vfprintf(f, fmt, a);
    va_end(a);
    fputc('\n', f);
    fclose(f);
}
static void loadSettings() {
    const std::wstring ini = sideFile(L"OppressorMk2.ini");
    auto num = [&](const wchar_t* k, float d, float lo, float hi) {
        wchar_t b[64], def[64];
        swprintf_s(def, L"%g", d);
        GetPrivateProfileStringW(L"oppressor", k, def, b, 64, ini.c_str());
        wchar_t* end;
        const float v = wcstof(b, &end);
        return end != b && std::isfinite(v) ? clampf(v, lo, hi) : d;
    };
    wchar_t b[64];
    GetPrivateProfileStringW(L"oppressor", L"model", L"lectro", b, 64, ini.c_str());
    C.model.clear();
    for (const wchar_t* p = b; *p; ++p) if (*p < 128 && !iswspace(*p)) C.model += char(*p);
    GetPrivateProfileStringW(L"oppressor", L"spawn_key", L"B", b, 64, ini.c_str());
    if (iswalnum(b[0]) && b[0] < 128) C.spawnKey = towupper(b[0]);
    C.invertPitch = int(num(L"invert_pitch", 0, 0, 1));
    C.parts = int(num(L"attach_parts", 1, 0, 1));
    C.shell = int(num(L"real_model", 1, 0, 1));
    C.look = int(num(L"model_look", 1, 0, 1));
    C.hands = int(num(L"hold_bars", 1, 0, 1));
    C.shellAt = V(num(L"model_right", 0, -2, 2), num(L"model_forward", 0.04f, -2, 2), num(L"model_up", 0.10f, -2, 2));
    C.effects = int(num(L"effects", 1, 0, 1));
    C.hud = int(num(L"hud", 1, 0, 1));
    C.topSpeed = num(L"top_speed", 57, 10, 120);
    C.boostSpeed = (std::max)(C.topSpeed, num(L"boost_speed", 74, 10, 150));
    C.turnRate = num(L"turn_rate", 95, 20, 240);
    C.hoverHeight = num(L"hover_height", 0.9f, 0.5f, 5);
    C.lockRange = num(L"lock_range", 300, 20, 600);
    C.missileSize = num(L"missile_size", 1.5f, 0.2f, 10);
    C.cooldown = num(L"missile_cooldown", 0.45f, 0.1f, 10);
    C.volume = num(L"sound_volume", 0.7f, 0, 1);
    GetPrivateProfileStringW(L"oppressor", L"jet_missile", L"0", b, 64, ini.c_str());
    C.jetWeapon = wcstoul(b, nullptr, 16);
    for (int i = 0; i < 8; ++i) {
        wchar_t key[16], v[96];
        swprintf_s(key, L"slot%d", i + 1);
        GetPrivateProfileStringW(L"wheel", key, i == 0 ? L"Oppressor Mk II|oppressor" : i == 7 ? L"Put Away|putaway" : L"", v, 96, ini.c_str());
        std::string t;
        for (const wchar_t* q = v; *q; ++q) if (*q >= 32 && *q < 127) t += char(*q);
        const size_t bar = t.find('|');
        g_slots[i] = bar == std::string::npos ? Slot{} : Slot{t.substr(0, bar), t.substr(bar + 1)};
    }
}

// ---- Sounds (OppressorMk2\\sounds, played by ViceHook at a place in the world) ----
static int soundAt(const wchar_t* name, Vec p, float range, float volume) {
    if (C.volume <= 0) return 0;
    const int id = audioPlayAt(sideFile((std::wstring(L"sounds\\") + name).c_str()).c_str(), p, range, volume * C.volume, FALSE);
    static bool told = false;
    if (!id && !told) told = true, logLine("sound not played: %ls", name);
    return id;
}
static void soundMove(int id, Vec p) { if (id > 0) audioMove(id, p); }
static void soundStop(int& id) { if (id > 0) audioStop(id); id = 0; }

// ---- Kerosene's menu: a page under Addons ----------------------------------------------------------------
// The start of Kerosene's addon API table (kerosene_addon.h, MIT); it only ever grows at the end.
struct MenuApi {
    uint32_t size, major, minor, reason, kMajor, kMinor, kPatch, build;
    const char* version;
    void* ctx;
    void *registerTick, *unregisterAddon, *postJob;
    uint32_t (*menuCreate)(void*, const char*);
    void* menuSetVisible;
    uint32_t (*addAction)(void*, uint32_t, const char*, const char*, void (*)(void*), void*);
    uint32_t (*addToggle)(void*, uint32_t, const char*, const char*, int32_t, void (*)(void*, int32_t), void*);
    void *addInt, *addFloat, *addList, *addLink;
    uint32_t (*addInfo)(void*, uint32_t, const char*, const char*, void (*)(void*, char*, uint32_t), void*);
    void *setLabel, *setBadge, *setToggle, *setInt, *setFloat, *setList, *itemRemove, *notify, *log;
    void *subscribe, *unsubscribe, *menuClear, *itemVisible, *itemDescription, *dataDir;
    uint32_t (*getState)(void*);
};
static const MenuApi* g_menu;
static bool menuOpen() { return g_menu && (g_menu->getState(g_menu->ctx) & 1); }

// ---- Input --------------------------------------------------------------------------------------------
static bool g_keys[256];
static bool g_spawnAsked, g_putAwayAsked, g_wheelAsked, g_homing = true;
static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDown, BOOL isUp) {
    // left/right variants count as the plain key
    if (key == VK_LSHIFT || key == VK_RSHIFT) key = VK_SHIFT;
    if (key == VK_LCONTROL || key == VK_RCONTROL) key = VK_CONTROL;
    if (key > 255) return;
    if (!isUp && !wasDown && int(key) == C.spawnKey) g_wheelAsked = true;
    g_keys[key] = !isUp;
}
struct Controls { float throttle = 0, steer = 0, pitch = 0; bool boost = false, brake = false, fire = false, homing = false; };
static float axis(SHORT v) {
    const float f = clampf(v / 32767.f, -1, 1), a = std::fabs(f);
    return a < 0.2f ? 0 : (f < 0 ? -1.f : 1.f) * (a - 0.2f) / 0.8f;
}
// W/S throttle, A/D steer, Shift/Ctrl or numpad 8/5 lean, E boost, Space brake and descend, a click fires, M homing.
// Pad, the classic layout: R2/L2, left stick, L3 boost, R1 (handbrake) brakes and descends, cross fires, square
// switches the missiles between homing and straight.
static Controls readControls() {
    Controls c;
    auto k = [](int v) { return g_keys[v] ? 1.f : 0.f; };
    c.throttle = k('W') - k('S');
    c.steer = clampf(k('D') + k(VK_NUMPAD6) - k('A') - k(VK_NUMPAD4), -1, 1);
    c.pitch = clampf(k(VK_CONTROL) + k(VK_NUMPAD5) - k(VK_SHIFT) - k(VK_NUMPAD8), -1, 1);  // + is nose up
    c.boost = g_keys['E'];
    c.brake = g_keys[VK_SPACE];
    Mouse m{};
    m.size = sizeof m;
    c.fire = g_keys['T'] || (getMouseState(&m) && (m.buttons & 3));
    c.homing = g_keys['M'];
    Pad p{};
    if (getPadState(&p)) {
        c.throttle = clampf(c.throttle + (p.rt - p.lt) / 255.f, -1, 1);
        c.steer = clampf(c.steer + axis(p.lx), -1, 1);
        c.pitch = clampf(c.pitch - axis(p.ly), -1, 1);
        c.boost |= (p.buttons & 0x0040) != 0;
        c.brake |= (p.buttons & 0x0200) != 0;
        c.fire |= (p.buttons & 0x1000) != 0;
        c.homing |= (p.buttons & 0x4000) != 0;
    }
    if (menuOpen()) c.fire = c.homing = false;  // cross picks a row there
    if (C.invertPitch) c.pitch = -c.pitch;
    return c;
}
static void keepInputFromGame() {
    blockGameInput(2 | 4);  // the pad's d-pad, A and B; mouse clicks
    for (int k : {VK_SHIFT, VK_CONTROL, VK_SPACE, int('E')}) blockGameKey(k);
}

// ---- The bike -----------------------------------------------------------------------------------------
struct Missile { Vec pos, dir; Entity target, shell; float life = 0, start = 0; int trail = 0, fire = 0, sound = 0, body = -1; uint32_t real = 0; bool seen = false, open = false; };
static Entity g_bike, g_rider;
static std::vector<Entity> g_parts;
static std::vector<Missile> g_missiles;
static bool g_flying, g_degrees;
static float g_yaw, g_pitch, g_roll, g_speed, g_boost = 1, g_reload, g_blockedFor;
static bool g_boosting;
static float g_clockSum, g_gameStep, g_toldSum, g_toldMost, g_dtLast;
static Vec g_told;
static int g_missed;
static const char* const kVersion = "2.7.2";
static Vec g_vel, g_lastPos;
static int g_flame[2];
// The lock: a vehicle near the nose gets a box, which closes in and turns red after half a second. Then it holds.
static Entity g_lock;
static bool g_locked;
static float g_lockFor, g_lostFor, g_scanMost;
static int g_scans, g_swept;
static const float kLockTime = 0.5f;
static void dropLock() { g_lock = Entity{}, g_locked = false, g_lockFor = g_lostFor = 0; }
static int g_boostSound;
static uint32_t g_weapon;      // the game weapon the missiles come from; 0: none works, the mod flies its own
static uint32_t g_weaponBad;   // one that was fired and never showed up: not tried again
static int g_delivery;         // changes when the bike or its parts do, so the dressing script notices
static bool g_dress;           // asks the dressing script for the model or the pods
// The missiles' bodies, made ahead and kept hidden under the bike: firing never waits for the game to load one.
struct Body { Entity e; bool busy = false; };
static Body g_bodies[6];
static const char* g_weaponName = "not fired yet";
static const Vec kPod[2] = {{-0.34f, -0.55f, 0.12f}, {0.34f, -0.55f, 0.12f}};
// The Oppressor's own model, in pieces: loose\OppressorMk2\stream, read by vicerpf_mods.dll when the game starts.
// `mid` is the model's centre in that piece's own space.
struct Piece { const char* name; Vec mid; };
static const Piece kShell[] = {
    {"oppr_mk2_a", {0.0000f, -0.4509f, 1.4470f}},
    {"oppr_mk2_b", {0.0000f, -0.4509f, 1.4470f}},
    {"oppr_mk2_c", {-0.0010f, -0.5671f, 1.0549f}},
    {"oppr_mk2_d", {-0.0056f, -0.5659f, 1.0557f}},
    {"oppr_mk2_e", {-0.0005f, -0.5657f, 1.0557f}},
};
static bool g_shell;  // the model is on and the bike under it is hidden

// The rider's hands on the model's grips: the wrists are asked to be just behind and above them, every frame.
// The grips are measured on the model, from its centre: right, forward, up.
static const Vec kGrip[2] = {{-0.295f, 0.565f, 0.465f}, {0.295f, 0.560f, 0.470f}};
static Vec wristAt(int side) { return C.shellAt + kGrip[side] + V(0, -0.07f, 0.03f); }
static void holdBars() {
    if (!g_shell || !C.hands) return;
    for (int i = 0; i < 2; ++i)  // 3 the left arm, 4 the right; 1: measured from the hand's bone; in and out in ms
        call<void>(0x903113263CD8863E, g_rider, 3 + i, g_bike, -1, wristAt(i), 1, 120, 250);
}
// For the log: how the rider sits, measured from the bike. Up and down of the hips is the bounce on the seat.
static struct { int n; float lo, hi, last, step, stepMost, hand[2], piece; } g_seat;
static float g_hips;
static Vec fromBike(Vec p) { return call<Vec>(0xD3651963B68394E5, g_bike, p); }
static void measureRider() {
    auto bone = [](int tag) { return fromBike(call<Vec>(0xBF1794B1E83F8039, g_rider, tag, Vec{})); };
    g_hips = bone(11816).z;
    auto& s = g_seat;
    if (!s.n) s = {}, s.lo = s.hi = s.last = g_hips;
    const float d = std::fabs(g_hips - s.last);
    s.step += d, s.stepMost = (std::max)(s.stepMost, d), s.last = g_hips;
    s.lo = (std::min)(s.lo, g_hips), s.hi = (std::max)(s.hi, g_hips);
    const int tags[2] = {18905, 57005};
    for (int i = 0; i < 2; ++i) s.hand[i] += len(bone(tags[i]) - wristAt(i));
    if (g_shell && !g_parts.empty()) s.piece = (std::max)(s.piece, len(fromBike(coords(g_parts[0])) - (C.shellAt - kShell[0].mid)));
    ++s.n;
}

// The plain bike under the Oppressor's model. Making it invisible also gives its rider a "hidden" reason of the game's
// own, which showing the rider again doesn't lift (seen in game), so it's faded out instead: that touches only the bike.
static const char* const kLook[] = {"on top of the bike", "only the Oppressor"};
static float g_lookCheck;
static void applyLook(int look) {
    if (!exists(g_bike)) return;
    if (look == 1) call<void>(0xE2618458F20896D4, g_bike, 0, BOOL(FALSE));
    else call<void>(0xB88626548BB4610B, g_bike);
    std::vector<Entity> rest = g_parts;
    if (g_rider.valid()) rest.push_back(g_rider);
    for (const Entity& e : rest)
        if (exists(e)) show(e, true), call<void>(0xB88626548BB4610B, e);
    g_lookCheck = 1;
}

// Every frame of up to 40 seconds with the throttle on, written to flight.csv once you stand still or get off.
struct Row { float dt, step, throttle; Vec pos, told; float hips; };
static std::vector<Row> g_rows;
static void saveRows() {
    if (g_rows.size() < 60) return;
    FILE* f = nullptr;
    if (!_wfopen_s(&f, sideFile(L"flight.csv").c_str(), L"w") && f) {
        fputs("ms,game_ms,throttle,x,y,z,vx,vy,vz,hips\n", f);
        for (const Row& r : g_rows)
            fprintf(f, "%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f\n", r.dt * 1000, r.step * 1000, r.throttle, r.pos.x, r.pos.y, r.pos.z, r.told.x, r.told.y, r.told.z, r.hips);
        fclose(f);
    }
    g_rows.clear();
}
static void record(Vec pos, Vec told, float throttle, float dt) {
    if (std::fabs(throttle) > 0.05f && g_rows.size() < 1600) g_rows.push_back({dt, g_gameStep, throttle, pos, told, g_hips});
    else if (throttle == 0 && len(told) < 1 && g_rows.size() >= 60) saveRows();
}
static void stopFlying(bool gravity) {
    saveRows();
    if (gravity && exists(g_bike)) setGravity(g_bike, true);
    if (g_rider.valid() && exists(g_rider)) knockOff(g_rider, 0);
    for (int& f : g_flame) fxStop(f);
    soundStop(g_boostSound);
    g_rider = Entity{};
    dropLock();
    g_flying = g_boosting = false;
}
static void removeParts() {
    ++g_delivery;
    for (Entity& p : g_parts) remove(p);
    g_parts.clear();
    if (g_shell) applyLook(0);
    g_shell = false;
}
static void startFlying(Entity ped) {
    // Is this build's rotation in degrees or radians? The forward vector says where the bike really points.
    const Vec f = forwardOf(g_bike), r = rotation(g_bike);
    g_yaw = std::atan2(-f.x, f.y);
    auto off = [](float a, float b) { return std::fabs(std::remainder(a - b, 6.2831853f)); };
    if (std::fabs(g_yaw) > 0.15f) g_degrees = off(r.z * kDeg, g_yaw) < off(r.z, g_yaw);
    g_pitch = std::asin(clampf(f.z, -1, 1));
    g_roll = g_speed = g_blockedFor = 0;
    g_vel = Vec{};
    g_dtLast = 0;
    g_lastPos = coords(g_bike);
    g_rider = ped;
    g_flying = true;
    engineOn(g_bike);
    logLine("flying: yaw %.2f, rotation z %.2f, units %s", g_yaw, r.z, g_degrees ? "degrees" : "radians");
}

// The missiles are the mod's own: this build's LAZER data names no missile, and its rocket launcher fires nothing from
// a script. A weapon copied from a real jet is used instead until it fails once.
static void pickWeapon() {
    const bool ok = C.jetWeapon != g_weaponBad && weaponValid(C.jetWeapon);
    g_weapon = ok ? C.jetWeapon : 0;
    g_weaponName = ok ? "copied from the jet" : "the mod's own";
}
// Sitting in the real jet, firing a missile once teaches the mod which weapon it is.
static void learnFromJet(float dt) {
    static float wait = 0;
    static uint32_t looked = 0;
    static bool isJet = false;
    if ((wait -= dt) > 0) return;
    wait = 0.2f;
    const Entity ped = me();
    uint32_t w = 0;
    if (!inVehicle(ped) || !vehicleWeapon(ped, &w)) { looked = 0; return; }
    if (w == C.jetWeapon) return;
    if (w != looked) {
        looked = w, isJet = false;
        static std::vector<Entity> all(1024);
        const int n = (std::min)(worldGetAll(1, all.data(), int(all.size())), int(all.size()));
        const uint32_t jet = uint32_t(modelKey("lazer")), jet32 = joaat("lazer");
        for (int i = 0; i < n && !isJet; ++i)
            if (driverOf(all[i]) == ped) { const uint32_t m = modelOf(all[i]); isJet = m == jet || m == jet32; break; }
    }
    if (!isJet || !projectileNear(coords(ped), w, 150)) return;
    C.jetWeapon = w, g_weaponBad = 0;
    wchar_t t[16];
    swprintf_s(t, L"%08X", w);
    WritePrivateProfileStringW(L"oppressor", L"jet_missile", t, sideFile(L"OppressorMk2.ini").c_str());
    logLine("copied the jet's missile: %08X", w);
    showNotification("Oppressor Mk II: copied this jet's missiles");
    pickWeapon();
}

static Vec missileTurn(Vec d) {  // the body stands on its end: laid down, its valve to the back
    const float k = g_degrees ? 1 / kDeg : 1;
    return V((std::asin(clampf(d.z, -1, 1)) + 90 * kDeg) * k, 0, std::atan2(-d.x, d.y) * k);
}
// Gives a missile its body, flame and smoke. Without a free body the smoke is moved along by itself.
static void dressMissile(Missile& m) {
    for (int i = 0; i < 6 && m.body < 0; ++i) if (!g_bodies[i].busy && exists(g_bodies[i].e)) m.body = i;
    if (m.body >= 0) {
        Body& b = g_bodies[m.body];
        b.busy = true;
        place(b.e, m.pos);
        setRotation(b.e, missileTurn(m.dir));
        show(b.e, true);
    }
    if (C.effects) {
        const Entity e = m.body >= 0 ? g_bodies[m.body].e : Entity{};
        m.trail = e.valid() ? fxOn("veh_engine_smoke_plane", e, Vec{}, 0.6f) : fxAt("veh_engine_smoke_plane", m.pos, 0.6f);
        m.fire = e.valid() ? fxOn("ent_amb_fire_torch", e, V(0, 0, 0.5f), 0.8f) : fxAt("ent_amb_fire_torch", m.pos, 0.8f);
    }
    static int told = 0;
    if (told++ < 3) logLine("missile away: body %s, smoke %d, flame %d", m.body >= 0 ? "yes" : "no", m.trail, m.fire);
}

// Vehicles ahead: a thick sweep along the nose finds the first one, cheaply. The full list costs the game a hitch, so it
// is asked for only until the sweep has shown that it works.
// People count only when they're enemies: cops, or anyone fighting you.
struct Near { Entity e; bool ped = false, enemy = false; float look = 0, calm = 99; };
static std::vector<Near> g_near;
static void addNear(Entity e, bool ped) {
    if (!e.valid() || e == g_bike || e == g_rider) return;
    for (const Near& o : g_near) if (o.e == e) return;
    if (g_near.size() >= 40) g_near.erase(g_near.begin());
    Near n;
    n.e = e, n.ped = ped;
    g_near.push_back(n);
}
static bool isCop(Entity ped) { return call<uint32_t>(0x9D26A0FB82422FB7, ped) == joaat("cop"); }
// Looked up a few times a second. "Fighting you" flickers in a chase, so it counts for 4 more seconds.
static void judge(Near& n, float dt) {
    n.calm += dt;
    if ((n.look -= dt) > 0) return;
    n.look = 0.25f;
    const Entity who = n.ped ? n.e : driverOf(n.e);
    if (who.valid() && !(who == g_rider) && !dead(who) && (isCop(who) || yes(call<uint64_t>(0x9959D871B7A60E03, who, g_rider)))) n.calm = 0;
    n.enemy = who.valid() && n.calm < 4 && !(n.ped && yes(call<uint64_t>(0xE2DA35F466854298, n.e, BOOL(FALSE), BOOL(FALSE), BOOL(FALSE))));
}
static void findVehicles(Vec pos, Vec dir, float dt) {
    static int test[2] = {}, waited[2] = {}, step[2] = {};  // one sweep for vehicles, one for people
    for (int k = 0; k < 2; ++k) {
        if (test[k]) {
            alignas(16) uint64_t hit[2] = {}, end[2] = {}, normal[2] = {}, ent[2] = {};
            const uint32_t st = call<uint32_t>(0xAEF704E212175383, test[k], reinterpret_cast<uint64_t>(hit), reinterpret_cast<uint64_t>(end),
                                               reinterpret_cast<uint64_t>(normal), reinterpret_cast<uint64_t>(ent), BOOL(FALSE));
            if (st != 1 || ++waited[k] > 10) test[k] = 0;
            if (st == 2 && (hit[0] & 0xFF)) {
                Entity e;
                e.a = ent[0], e.b = ent[1];
                if (exists(e)) addNear(e, k == 1), g_swept += k == 0;
            }
        } else {  // straight on, then to each side and down at the street
            static const float side[] = {0, 6, 0, -6, 0, 11, 0, -11}, down[] = {0, 0, 6, 0, 0, 5, 12, 5};
            const int i = step[k]++ & 7;
            const float a = side[i] * kDeg, c = std::cos(a), s = std::sin(a);
            const Vec d = unit(V(dir.x * c - dir.y * s, dir.x * s + dir.y * c, dir.z - std::tan(down[i] * kDeg)));
            test[k] = call<int>(0x7075537FD7A862E4, pos + d * 16, pos + d * C.lockRange, k ? 4.f : 7.f, k ? 4 | 8 : 2, g_bike, 7), waited[k] = 0;
        }
    }
    static std::vector<Entity> all(1024);
    static int count = 0, next = 0;
    static float wait = 0;
    if (next < count) {
        for (const int end = (std::min)(count, next + 16); next < end; ++next) {
            if (all[next] == g_bike || !exists(all[next])) continue;
            const Vec d = coords(all[next]) - pos;
            const float l = len(d);
            if (l < C.lockRange * 1.3f && dot(d, dir) > l * 0.7f) addNear(all[next], false);
        }
    } else if (g_swept < 3 && (wait -= dt) <= 0) {  // once the sweep is known to work, never again: it stalls the game
        wait = 3;
        LARGE_INTEGER a, b, f;
        QueryPerformanceFrequency(&f), QueryPerformanceCounter(&a);
        count = (std::min)(worldGetAll(1, all.data(), int(all.size())), int(all.size()));
        QueryPerformanceCounter(&b);
        next = 0, ++g_scans, g_scanMost = (std::max)(g_scanMost, float(double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart)));
    }
}
static bool inSight(Vec from, Entity e) {
    const Vec to = coords(e) + V(0, 0, 0.8f);
    Vec at;
    return !probe(from, to, 1, g_bike, &at) || len(at - to) < 4;
}
static void lockSound(const wchar_t* name, float v) { if (C.volume > 0) audioPlay(sideFile(name).c_str(), v * C.volume, FALSE); }
static void aim(Vec pos, Vec dir, float dt) {
    if (!g_homing) { dropLock(); return; }
    findVehicles(pos, dir, dt);
    const Vec eye = pos + V(0, 0, 0.6f);
    // How far off the nose, in degrees. An empty car counts as further off, so traffic goes before parked cars.
    auto off = [&](Entity e) {
        const Vec d = coords(e) - pos;
        const float l = len(d);
        return l < 8 || l > C.lockRange * (e == g_lock ? 1.15f : 1) ? 999.f : std::acos(clampf(dot(d, dir) / l, -1, 1)) / kDeg;
    };
    // Enemies always go first, and are picked up from further off the nose.
    Entity best;
    float bestOff = 999, bestScore = 999, now = 999;
    int bestRank = 0, lockRank = 0;  // 2 an enemy, 1 driven, 0 parked
    float lockScore = 999;
    for (size_t i = 0; i < g_near.size();) {
        Near& n = g_near[i];
        if (!exists(n.e) || dead(n.e)) { g_near.erase(g_near.begin() + i); continue; }
        ++i;
        const float o = off(n.e);
        if (n.e == g_lock) now = o;
        if (o > 30) continue;
        judge(n, dt);
        const int rank = n.enemy ? 2 : !n.ped && driverOf(n.e).valid() ? 1 : 0;
        const float score = o + (rank == 2 ? 0 : rank == 1 ? 20 : 28);
        if (n.e == g_lock) lockRank = rank, lockScore = score;
        if (o > (n.enemy ? 16 : 12) || (n.ped && !n.enemy)) continue;
        if (score < bestScore) best = n.e, bestScore = score, bestOff = o, bestRank = rank;
    }
    static float look = 0, rival = 0, tick = 0;
    static bool seen = true;
    if ((look -= dt) <= 0) look = 0.15f, seen = !g_lock.valid() || (exists(g_lock) && inSight(eye, g_lock));
    if (g_lock.valid()) {
        if (!exists(g_lock) || dead(g_lock)) dropLock();
        else {
            g_lostFor = now > (g_locked ? 24.f : 14.f) || !seen ? g_lostFor + dt : 0;
            if (g_lostFor > (g_locked ? 0.7f : 0.2f)) dropLock();
        }
    }
    // Another one is taken only when you clearly point at it instead, or when it matters more: an enemy, or a
    // driven car near a parked one.
    const bool other = g_lock.valid() && best.valid() && !(best == g_lock) &&
                       ((bestRank > lockRank && bestScore + 1 < lockScore) || (bestOff < 4 && now > bestOff + (g_locked ? 7 : 4)));
    rival = other ? rival + dt : 0;
    if (rival > 0.35f) dropLock();
    if (!g_lock.valid() && best.valid() && inSight(eye, best)) g_lock = best, g_locked = false, g_lockFor = g_lostFor = rival = tick = 0, seen = true;
    if (!g_lock.valid()) return;
    // Spaced low beeps while it locks, then a longer tone, and quick quiet beeps for as long as it holds.
    if (g_locked) {
        if ((tick -= dt) <= 0) tick = 0.22f, lockSound(L"sounds\\lock.wav", 0.16f);
        return;
    }
    g_lockFor += dt;
    if (g_lockFor >= kLockTime) g_locked = true, tick = 0.5f, lockSound(L"sounds\\locked.wav", 0.4f);
    else if ((tick -= dt) <= 0) tick = 0.24f, lockSound(L"sounds\\lock.wav", 0.3f);
}

// D-pad right or N while flying: the next look.
static bool g_lookAsked;
static void tickLook(float dt) {
    static bool was = false;
    Pad p{};
    const bool now = !menuOpen() && (g_keys['N'] || (getPadState(&p) && (p.buttons & 0x0008)));
    if (now && !was) g_lookAsked = true;
    was = now;
    if (g_lookAsked && g_shell) {
        C.look = (C.look + 1) % 2;
        applyLook(C.look);
        wchar_t t[4];
        swprintf_s(t, L"%d", C.look);
        WritePrivateProfileStringW(L"oppressor", L"model_look", t, sideFile(L"OppressorMk2.ini").c_str());
        char s[96];
        snprintf(s, sizeof s, "Oppressor look %d of 2: %s", C.look + 1, kLook[C.look]);
        showNotification(s);
    }
    g_lookAsked = false;
    if (g_lookCheck > 0 && (g_lookCheck -= dt) <= 0 && g_shell) {
        int drawn = 0, visible = 0;
        for (const Entity& e : g_parts) drawn += yes(call<uint64_t>(0x5650E9B5DFB780F2, e)), visible += yes(call<uint64_t>(0x805BFB3500369134, e));
        logLine("look %d (%s): %d of %d pieces have a model, %d count as visible; bike %d, rider %d", C.look + 1, kLook[C.look], drawn, int(g_parts.size()),
                visible, yes(call<uint64_t>(0x805BFB3500369134, g_bike)), g_rider.valid() && yes(call<uint64_t>(0x805BFB3500369134, g_rider)));
    }
}
static void fly(float dt) {
    tickLook(dt);
    const Controls c = readControls();
    keepInputFromGame();
    const Vec pos = coords(g_bike);

    // Hit something: the bike moved far less than it was told to. Lose the speed instead of grinding into the wall.
    const float asked = len(g_vel), moved = len(pos - g_lastPos) / dt;
    g_blockedFor = asked > 8 && moved < asked * 0.35f ? g_blockedFor + dt : 0;
    if (g_blockedFor > 0.12f) g_speed *= 0.3f, g_vel = g_vel * 0.3f, g_blockedFor = 0;
    // For the log: how far the bike really went, against what it was told.
    if (g_dtLast > 0) {
        const float miss = len(pos - g_lastPos - g_told * dt);
        if (miss < 5) g_toldSum += miss * 100, g_toldMost = (std::max)(g_toldMost, miss * 100);
    }
    g_dtLast = dt;
    g_lastPos = pos;

    // Boost: a full tank lasts 1.6 s and refills in 2.5 s; it has to be a quarter full to light again.
    if (!c.boost || g_boost <= 0) g_boosting = false;
    else if (g_boost > 0.25f) g_boosting = true;
    g_boost = clampf(g_boost + (g_boosting ? -dt / 1.6f : dt / 2.5f), 0, 1);

    // Speed runs along the nose; off the throttle it coasts down to a hover.
    if (g_boosting && !g_boostSound) g_boostSound = soundAt(L"boost.wav", pos, 180, 0.8f);
    if (!g_boosting) soundStop(g_boostSound);
    soundMove(g_boostSound, pos);
    if (g_boosting) g_speed = toward(g_speed, C.boostSpeed, 60 * dt);
    else if (c.brake) g_speed = toward(g_speed, 0, 60 * dt);
    else if (c.throttle > 0) g_speed = toward(g_speed, C.topSpeed * c.throttle, (g_speed > C.topSpeed ? 14 : 24) * dt);
    else if (c.throttle < 0) g_speed = toward(g_speed, g_speed > 0.5f ? 0 : 12 * c.throttle, (g_speed > 0.5f ? 38 : 14) * dt);
    else g_speed = toward(g_speed, 0, 11 * dt);

    // Lean back to climb, forward to dive; let go and the nose comes level. Turning banks the bike.
    const float quick = clampf(std::fabs(g_speed) / C.topSpeed, 0, 1);
    g_yaw = std::remainder(g_yaw - c.steer * C.turnRate * kDeg * (1 - 0.35f * quick) * (c.brake ? 1.35f : 1) * dt, 6.2831853f);
    g_pitch += (c.pitch * 55 * kDeg - g_pitch) * ease(c.pitch != 0 ? 2.8f : 1.9f, dt);
    g_roll += (c.steer * (16 + 26 * quick) * kDeg - g_roll) * ease(5, dt);

    // The velocity follows the nose with a little slide, more of it on the brake.
    const Vec dir = noseDir(g_pitch, g_yaw);
    g_vel = g_vel + (dir * g_speed - g_vel) * ease(c.brake ? 2.2f : 5, dt);

    // Never lower than the hover height over the ground (or the sea), also a moment ahead for slopes and kerbs.
    float floorZ = -1e6f;
    for (float t : {0.f, 0.25f}) {
        const Vec from = pos + V(g_vel.x * t, g_vel.y * t, 1.2f);
        Vec at;
        const bool hit = probe(from, from - V(0, 0, 60), 1 | 16, g_bike, &at);
        if (hit) floorZ = (std::max)(floorZ, at.z);
        if (from.z < 62 && (!hit || at.z < 0)) floorZ = (std::max)(floorZ, 0.f);
    }
    Vec out = g_vel;
    if (c.brake && c.pitch == 0) out.z = (std::min)(out.z, -16 * (1 - quick));  // wings in: straight down
    const float gap = pos.z - floorZ;
    if (gap < C.hoverHeight) out.z = (std::max)(out.z, clampf((C.hoverHeight - gap) * 6, 0, 14));
    else if (gap < C.hoverHeight + 8) out.z = (std::max)(out.z, -(gap - C.hoverHeight) * 5);  // flare before the ground
    if (gap > C.hoverHeight && gap < C.hoverHeight + 3 && std::fabs(g_speed) < 3 && c.pitch == 0)
        out.z = -(std::min)(1.5f, (gap - C.hoverHeight) * 2);  // near the ground and slow: settle to the hover height
    // Kerbs and slopes under a low bike come in softly: a jump in climbing speed throws the rider up from the seat.
    if (gap > 0.5f && gap < C.hoverHeight + 8 && std::fabs(out.z) < 4 && std::fabs(g_told.z) < 4) out.z = toward(g_told.z, out.z, (c.pitch != 0 ? 90 : 20) * dt);  // leaning: never lag behind, or it catches up in one kick

    // The first version's way, on purpose: everything set every frame. Smarter ways all flew worse.
    const float k = g_degrees ? 1 / kDeg : 1;
    setGravity(g_bike, false);
    setRotation(g_bike, V(g_pitch * k, g_roll * k, g_yaw * k));
    setSpin(g_bike, Vec{});
    setVelocity(g_bike, out);
    g_told = out;
    record(pos, out, c.throttle, dt);
    knockOff(g_rider, 1);
    holdBars();
    measureRider();

    // Thrusters: a blue glow, and flames on the boost.
    if (C.effects) {
        light(pos - dir * 1.3f + V(0, 0, 0.1f), 70, 150, 255, g_boosting ? 9.f : 5.f, g_boosting ? 260.f : 60.f + 60.f * quick);
        for (int i = 0; i < 2; ++i) {
            if (g_boosting && g_flame[i] <= 0) g_flame[i] = fxOn("ent_amb_fire_torch", g_bike,
                g_shell ? C.shellAt + V(i ? 0.08f : -0.08f, -1.25f, -0.18f) : kPod[i] + V(0, -0.55f, 0), 0.8f);
            if (!g_boosting) fxStop(g_flame[i]);
        }
    }

    static bool homingWas = false;
    if (c.homing && !homingWas) {
        g_homing = !g_homing;
        showNotification(g_homing ? "Missiles: homing" : "Missiles: straight");
    }
    homingWas = c.homing;

    // Missiles: they leave from the nose, left and right in turn, and home on the locked vehicle.
    g_reload = (std::max)(0.f, g_reload - dt);
    if (c.fire && g_reload <= 0 && g_missiles.size() < 12) {
        static int side = 1;
        side = -side;
        Missile m;
        m.dir = dir;
        m.start = (std::max)(0.f, dot(g_vel, dir));
        m.pos = pos + dir * 2.6f + V(std::cos(g_yaw), std::sin(g_yaw), 0) * (0.35f * side) + V(0, 0, 0.1f);
        m.target = g_homing && g_locked ? g_lock : Entity{};
        if (g_weapon) {
            Vec at;
            m.real = g_weapon;
            m.open = !probe(m.pos, m.pos + dir * 90, -1, g_bike, &at);
            shoot(m.pos, m.pos + dir * 400, g_weapon, g_rider, g_bike);
        } else dressMissile(m);
        soundAt(L"launch.wav", m.pos, 220, 1);
        m.sound = soundAt(L"rocket.wav", m.pos, 160, 0.7f);
        g_missiles.push_back(m);
        g_reload = C.cooldown;
    }

    aim(pos, dir, dt);
}

static void stopMissile(Missile& m) {
    fxStop(m.trail), fxStop(m.fire), soundStop(m.sound);
    if (m.body < 0) return;
    Body& b = g_bodies[m.body];
    if (exists(b.e)) show(b.e, false), setVelocity(b.e, Vec{});
    b.busy = false, m.body = -1;
}
static void endMissile(size_t i) {
    stopMissile(g_missiles[i]);
    g_missiles.erase(g_missiles.begin() + i);
}
static void removeBodies() { for (Body& b : g_bodies) remove(b.e), b.busy = false; }
static void parkBodies(float dt) {  // moved only when left far behind
    static float wait = 0;
    if ((wait -= dt) > 0) return;
    wait = 1;
    for (Body& b : g_bodies)
        if (!b.busy && exists(b.e) && len(coords(b.e) - coords(g_bike)) > 150) place(b.e, coords(g_bike) - V(0, 0, 12)), setVelocity(b.e, Vec{});
}
// Its own script, so flying goes on while the game makes one.
static void bodiesMain() {
    int fails = 0;
    for (;;) {
        scriptWait(50);
        if (!g_flying || fails >= 3) continue;
        for (Body& b : g_bodies) {
            if (b.busy || exists(b.e)) continue;
            Entity e;
            if (!spawnObject(modelKey("prop_am_tank_scuba_01a"), coords(g_bike) - V(0, 0, 12), &e) || !e.valid()) {
                logLine("missile body: not spawned");
                ++fails;
                break;
            }
            noCollision(e), setGravity(e, false), show(e, false);
            if (g_bike.valid()) b.e = e, b.busy = false;
            else remove(e);
            break;
        }
    }
}
// A missile the game fired. The game flies, draws and explodes it; the mod only turns it to its target.
// False once it is over, or never came: then it goes on as the mod's own.
static bool tickReal(Missile& m, float dt, bool* over) {
    *over = false;
    const float speed = (std::min)(130.f, 60 + 120 * m.life);
    if (!m.shell.valid()) {
        m.pos = m.pos + m.dir * (speed * dt);
        Entity e;
        if (projectileOf(me(), m.real, 250, &e)) {
            m.seen = true;
            bool taken = false;
            for (const Missile& o : g_missiles) taken |= o.shell == e;
            if (!taken) m.shell = e;
        } else if (projectileNear(m.pos, m.real, 200)) m.seen = true;
        if (m.seen) {
            static uint32_t told = 0;
            if (told != m.real) told = m.real, logLine("missile %08X flies, %s", m.real, m.shell.valid() ? "steered" : "not steered");
        }
        if (m.life > 0.3f && !m.seen) {
            if (!m.open) { *over = true; return true; }  // it met something at once
            logLine("missile %08X never appears", m.real);
            g_weaponBad = m.real, m.real = 0;
            pickWeapon();
            dressMissile(m);
            return false;
        }
        *over = m.life > 6;
        return true;
    }
    if (!exists(m.shell) || m.life > 12) { *over = true; return true; }
    m.pos = coords(m.shell);
    if (m.target.valid() && (!exists(m.target) || dead(m.target))) m.target = Entity{};
    if (m.target.valid() && m.life > 0.15f) {
        const Vec want = unit(coords(m.target) + V(0, 0, 0.3f) - m.pos);
        m.dir = unit(m.dir + (want - m.dir) * ease(7, dt));
        const float k = g_degrees ? 1 / kDeg : 1;
        setRotation(m.shell, V(std::asin(clampf(m.dir.z, -1, 1)) * k, 0, std::atan2(-m.dir.x, m.dir.y) * k));
        setVelocity(m.shell, m.dir * speed);
    }
    return true;
}

// In the log a few seconds after a blast: what the police made of it. A most of 0 means something switched them off.
static float g_policeIn;
static void tickPolice(float dt) {
    if (g_policeIn <= 0 || (g_policeIn -= dt) > 0) return;
    logLine("police after a blast: %d stars, at most %d allowed", call<int>(0xF6740262543ACD06, me()), call<int>(0x1D4867B52FB3052E));
}

static void tickMissiles(float dt) {
    for (size_t i = 0; i < g_missiles.size();) {
        Missile& m = g_missiles[i];
        m.life += dt;
        if (m.real) {
            bool over;
            if (tickReal(m, dt, &over)) {
                if (over) { endMissile(i); continue; }
                soundMove(m.sound, m.pos);
                ++i;
                continue;
            }
        }
        if (m.target.valid() && m.life > 0.15f) {
            if (!exists(m.target) || dead(m.target)) m.target = Entity{};
            else {
                const Vec want = unit(coords(m.target) + V(0, 0, 0.3f) - m.pos);
                m.dir = unit(m.dir + (want - m.dir) * ease(7, dt));
            }
        }
        // On top of the bike's own speed, or a boosting bike would run into its missile.
        const float speed = (std::min)((std::max)(130.f, m.start + 60), m.start + 60 + 120 * m.life);
        const Vec next = m.pos + m.dir * (speed * dt);
        Vec at;
        const bool hit = probe(m.pos, next, -1, g_bike, &at);
        bool reached = false;
        if (m.target.valid()) {  // anywhere along this step: at speed it could jump past
            const Vec to = coords(m.target) - m.pos;
            reached = len(to - m.dir * clampf(dot(to, m.dir), 0, speed * dt)) < 2.5f;
        }
        if (hit || reached || m.life > 6) {
            if (hit || reached) explode(hit ? at : reached ? coords(m.target) : next, C.missileSize);
            if ((hit || reached) && g_policeIn <= 0) g_policeIn = 5;
            endMissile(i);
            continue;
        }
        m.pos = next;
        if (m.body >= 0 && exists(g_bodies[m.body].e)) {
            const Entity e = g_bodies[m.body].e;
            place(e, m.pos), setRotation(e, missileTurn(m.dir)), setVelocity(e, m.dir * speed);
        } else fxMove(m.trail, m.pos), fxMove(m.fire, m.pos);
        soundMove(m.sound, m.pos);
        if (C.effects) light(m.pos, 255, 150, 60, 6, 150);
        ++i;
    }
}

static void drawHud() {
    if (!C.hud) return;
    char t[96];
    snprintf(t, sizeof t, "%.0f MPH", std::fabs(g_speed) * 2.23694f);
    drawText(t, 0.5f, 0.900f, 0.026f, 0xFFFFFFFF, 1);
    drawText(g_homing ? "HOMING" : "STRAIGHT", 0.5f, 0.945f, 0.016f, g_homing ? 0xFF6060FF : 0xFFFFFFB0, 1);
    drawRect(0.45f, 0.934f, 0.10f, 0.007f, 0x00000090);
    drawRect(0.45f, 0.934f, 0.10f * g_boost, 0.007f, g_boosting ? 0xFF8A2AFF : 0x46A0FFFF);
    float x, y;
    const uint32_t red = 0xFF2020FF;
    if (toScreen(coords(g_bike) + noseDir(g_pitch, g_yaw) * 200, &x, &y)) {  // where the nose points
        const uint32_t col = g_locked ? red : 0xFFFFFFC0;
        for (float d : {-1.f, 1.f}) drawLine(x + d * 0.004f, y, x + d * 0.010f, y, 0.002f, col), drawLine(x, y + d * 0.007f, x, y + d * 0.018f, 0.002f, col);
    }
    if (!g_lock.valid() || !exists(g_lock)) return;
    const Vec at = coords(g_lock) + V(0, 0, 0.5f);
    if (!toScreen(at, &x, &y)) return;
    // The box: white and wide at first, closing in; red once locked.
    const float left = g_locked ? 0 : 1 - clampf(g_lockFor / kLockTime, 0, 1);
    const float size = clampf(55 / (len(at - coords(g_bike)) + 1), 0.6f, 2) * (1 + 1.2f * left), w = 0.016f * size, h = 0.028f * size;
    const uint32_t col = g_locked ? red : 0xFFFFFFE0;
    const float arm = g_locked ? 0.f : 0.45f;  // corners, then a full box
    for (float sx : {-1.f, 1.f})
        for (float sy : {-1.f, 1.f}) {
            drawLine(x + sx * w, y + sy * h, x + sx * w * arm, y + sy * h, 0.003f, col);
            drawLine(x + sx * w, y + sy * h, x + sx * w, y + sy * h * arm, 0.003f, col);
        }
}

static void attachTo(Entity p, Vec off, Vec rot) {
    noCollision(p);
    call<void>(0x54F86920946442C7, p, g_bike, 0, off, rot, BOOL(FALSE), BOOL(FALSE), BOOL(FALSE), BOOL(FALSE), 2);
    g_parts.push_back(p);
}
// All pieces or none: a missing one leaves the bike as it is. The game can take 300 frames to say no, so it is only
// asked when the loader that brings the model is there, and never again after a no.
static bool attachShell(int delivery) {
    static bool broken = false;
    if (broken) return false;
    if (!GetModuleHandleW(L"vicerpf_mods.dll")) {
        broken = true;
        logLine("the Oppressor's own model is off: vicerpf_mods.dll isn't running");
        return false;
    }
    for (const Piece& s : kShell) {
        Entity p;
        const bool ok = spawnObject(modelKey(s.name), coords(g_bike) + V(0, 0, 3), &p) && p.valid();
        if (delivery != g_delivery || !exists(g_bike)) { remove(p); return false; }  // another bike by now
        if (ok) { attachTo(p, C.shellAt - s.mid, Vec{}); continue; }
        logLine("model piece %s: not spawned", s.name);
        broken = true;
        removeParts();
        return false;
    }
    g_shell = true;
    applyLook(C.look);
    logLine("the Oppressor's own model is on, %s", kLook[C.look]);
    return true;
}
static void attachParts() {
    const uint64_t key = modelKey("prop_am_tank_scuba_01a");
    const int delivery = g_delivery;
    for (const Vec& off : kPod) {
        Entity p;
        const bool ok = spawnObject(key, coords(g_bike) + V(0, 0, 3), &p) && p.valid();
        if (delivery != g_delivery || !exists(g_bike)) { remove(p); return; }
        if (!ok) { logLine("thruster pod: not spawned"); continue; }
        attachTo(p, off, V(g_degrees ? 90.f : 90 * kDeg, 0, 0));
    }
}
// Its own script too: you are on the bike and flying while its looks arrive.
static void dressMain() {
    for (;;) {
        scriptWait(0);
        if (!g_dress) continue;
        g_dress = false;
        const Entity bike = g_bike;
        if (!exists(bike)) continue;
        if (!(C.shell && attachShell(g_delivery)) && C.parts && g_bike == bike && !g_dress) attachParts();
    }
}

static void deliver() {
    const Entity ped = me();
    if (!exists(ped) || dead(ped)) return;
    if (inVehicle(ped)) return showNotification("Get out of your vehicle first, then call the Oppressor Mk II");
    const ULONGLONG asked = GetTickCount64();
    stopFlying(false);
    removeParts();
    remove(g_bike);
    const Vec f = forwardOf(ped);
    Entity v;
    const uint64_t key = modelKey(C.model);
    if (!spawnVehicle(key, coords(ped) + V(f.x * 2.5f, f.y * 2.5f, 0.5f), std::atan2(-f.x, f.y), &v) || !v.valid()) {
        logLine("spawn of %s (%016llX) failed", C.model.c_str(), key);
        return showNotification("The Oppressor Mk II couldn't be delivered here. Try again in the open.");
    }
    g_bike = v;
    makeMine(v);
    g_boost = 1;
    pickWeapon();
    if (!dead(me()) && !inVehicle(me())) setInto(me(), g_bike);
    g_dress = true;
    logLine("delivered: %s (%016llX) in %llu ms, missiles %s", C.model.c_str(), key, GetTickCount64() - asked, g_weaponName);
    Pad pad{};
    showNotification(getPadState(&pad) ? "R2 / L2 throttle, left stick steer and climb, L3 boost, R1 brake and descend, cross missile, square homing"
                                       : "W/S throttle, A/D steer, Ctrl climb, Shift dive, E boost, Space brake and descend, click missile, M homing");
}
static void bringVehicle(const Slot& s) {
    const Entity ped = me();
    if (!exists(ped) || dead(ped) || inVehicle(ped)) return;
    const Vec f = forwardOf(ped);
    Entity v;
    if (!spawnVehicle(modelKey(s.what), coords(ped) + V(f.x * 5, f.y * 5, 0.8f), std::atan2(-f.x, f.y), &v) || !v.valid()) {
        logLine("wheel: %s (%s) failed", s.name.c_str(), s.what.c_str());
        return showNotification("That vehicle couldn't be delivered here. Check its model name in OppressorMk2.ini.");
    }
    if (exists(v)) makeMine(v);
    if (exists(v) && !dead(me()) && !inVehicle(me())) setInto(me(), v), engineOn(v);
    logLine("wheel: delivered %s (%s)", s.name.c_str(), s.what.c_str());
    release(v);
}

static void putAway() {
    if (g_flying) return showNotification("Get off the Oppressor Mk II first");
    removeParts();
    remove(g_bike);
}

// ---- The vehicle wheel --------------------------------------------------------------------------------------
// Hold R1 and press d-pad up (or hold the key): it stays open while R1 (the key) is held, and letting go picks. A tap
// picks the first slot. Either stick, d-pad left / right, the mouse wheel or 1 to 8 choose; circle or right click cancels.
static bool g_wheel, g_wheelPad;
static int g_pick;
static bool filled(int i) { return !g_slots[i].what.empty(); }
static void step(int by) {
    for (int i = 0; i < 8; ++i) if (g_pick = (g_pick + by + 8) % 8, filled(g_pick)) return;
}
static void drawWheel() {
    float aspect = 16 / 9.f;
    RECT rc;
    if (GetClientRect(GetForegroundWindow(), &rc) && rc.bottom > 0) aspect = clampf(float(rc.right) / rc.bottom, 1, 4);
    auto x = [&](float a, float rad) { return 0.5f + std::sin(a) * rad / aspect; };
    auto y = [](float a, float rad) { return 0.5f - std::cos(a) * rad; };
    for (int i = 0; i < 8; ++i) {
        const float mid = i * 45 * kDeg, in = 0.13f, out = i == g_pick ? 0.315f : 0.30f;
        const uint32_t col = i == g_pick ? 0xE0468CF0u : filled(i) ? 0x14141CD8u : 0x14141C80u;
        for (int k = 0; k < 6; ++k) {
            const float a0 = mid + (-21.5f + k * 43 / 6.f) * kDeg, a1 = mid + (-21.5f + (k + 1) * 43 / 6.f) * kDeg;
            const float q[8] = {x(a0, in), y(a0, in), x(a0, out), y(a0, out), x(a1, out), y(a1, out), x(a1, in), y(a1, in)};
            drawPoly(q, 4, col);
        }
        drawText(filled(i) ? g_slots[i].name.c_str() : "Empty", x(mid, 0.218f), y(mid, 0.218f) - 0.009f, 0.018f, filled(i) ? 0xFFFFFFFF : 0xFFFFFF60, 1);
    }
    drawText(g_slots[g_pick].name.c_str(), 0.5f, 0.475f, 0.026f, 0xFFFFFFFF, 1);
    drawText(g_wheelPad ? "Let go of R1 to pick   Circle: cancel" : "Let go to pick   Right click: cancel", 0.5f, 0.835f, 0.018f, 0xFFFFFFC0, 1);
}
static void tickWheel() {
    static bool comboWas = false;
    static WORD padWas = 0;
    static int wheelWas = 0;
    Pad p{};
    const bool padOn = getPadState(&p) != 0;
    if (!padOn) p = Pad{};
    const bool combo = (p.buttons & 0x0201) == 0x0201 && !menuOpen();
    const WORD down = p.buttons & ~padWas;
    padWas = p.buttons;
    const bool asked = g_wheelAsked || (combo && !comboWas);
    const bool byPad = !g_wheelAsked;
    comboWas = combo, g_wheelAsked = false;
    Mouse m{};
    m.size = sizeof m;
    getMouseState(&m);
    if (combo) blockGameInput(2);
    if (!g_wheel) {
        if (!asked || menuOpen()) return;
        const Entity ped = me();
        if (!exists(ped) || dead(ped)) return;
        if (inVehicle(ped)) return showNotification("Get out of your vehicle first, then open the vehicle wheel");
        g_wheel = true, g_wheelPad = byPad, wheelWas = m.wheel, g_pick = 7;
        step(1);  // the first filled slot
        if (!filled(g_pick)) { g_wheel = false; return; }
    }
    const bool held = g_wheelPad ? (p.buttons & 0x0200) != 0 : g_keys[C.spawnKey];
    if (!held && gameInView()) {
        g_wheel = false;
        const Slot s = g_slots[g_pick];
        if (!filled(g_pick)) return;
        if (s.what == "oppressor") g_spawnAsked = true;
        else if (s.what == "putaway") g_putAwayAsked = true;
        else bringVehicle(s);
        return;
    }
    blockGameInput(2 | 4);
    blockGameKey(C.spawnKey);
    if ((down & 0x2000) || (m.buttons & 2) || !gameInView() || dead(me())) { g_wheel = false; return; }
    for (const auto& st : {std::pair<SHORT, SHORT>(p.lx, p.ly), std::pair<SHORT, SHORT>(p.rx, p.ry)}) {
        const float sx = st.first / 32767.f, sy = st.second / 32767.f;
        if (sx * sx + sy * sy < 0.36f) continue;
        g_pick = (int(std::lround(std::atan2(sx, sy) / (45 * kDeg))) + 8) % 8;
    }
    if (down & 0x0008) step(1);
    if (down & 0x0004) step(-1);
    if (m.wheel != wheelWas) step(m.wheel < wheelWas ? 1 : -1), wheelWas = m.wheel;
    for (int i = 0; i < 8; ++i) { blockGameKey('1' + i); if (g_keys['1' + i]) g_pick = i; }
    drawWheel();
}

static void scriptMain() {
    loadSettings();
    keyboardHandlerRegister(onKey);
    logLine("Oppressor Mk II %s ready: tap %c or R1 + d-pad up on foot, hold for the wheel", kVersion, C.spawnKey);
    char hint[96];
    snprintf(hint, sizeof hint, "Oppressor Mk II %s: tap R1 + d-pad up or %c, hold for the vehicle wheel", kVersion, C.spawnKey);
    showNotification(hint);
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    for (;;) {
        scriptWait(0);
        QueryPerformanceCounter(&now);
        const float clock = clampf(float(double(now.QuadPart - last.QuadPart) / double(freq.QuadPart)), 0.001f, 0.1f);
        // The bike and the camera move by the game's own frame time (a recorded flight fits it to 0.1 ms), and the real
        // clock is up to 7 ms off it, which made turns uneven. The clock is for turns that came after a missed frame.
        const float step = g_flying ? call<float>(0xEB31C3C7A18DFDD6) : 0;
        const float dt = step > 0.001f && clock > step * 0.6f && clock < step * 1.5f ? step : clock;
        if (g_flying && step > 0 && dt != step) ++g_missed;
        g_gameStep = step, g_clockSum += std::fabs(clock - step) * 1000;
        last = now;
        if (!gameInView()) memset(g_keys, 0, sizeof g_keys);  // a release out of the game never arrives
        if (!g_flying) tickWheel(), learnFromJet(dt);
        else g_wheelAsked = g_wheel = false;
        if (g_putAwayAsked) putAway(), g_putAwayAsked = false;
        if (g_spawnAsked) {
            deliver();
            g_spawnAsked = false;
            QueryPerformanceCounter(&last);
            continue;
        }
        tickMissiles(dt), tickPolice(dt);
        if (!g_bike.valid() && g_missiles.empty()) removeBodies();
        if (!g_bike.valid()) continue;
        if (!exists(g_bike) || dead(g_bike)) {  // despawned or blown up
            stopFlying(true);
            removeParts();
            release(g_bike);
            g_bike = Entity{};
            continue;
        }
        const Entity ped = me();
        const bool riding = !dead(ped) && driverOf(g_bike) == ped;
        if (riding && g_flying && !(ped == g_rider)) stopFlying(true);
        if (riding && !g_flying) startFlying(ped);
        if (!riding && g_flying) stopFlying(true);
        if (g_flying) {
            fly(dt), drawHud(), parkBodies(dt);
            // What it costs, in the log every 20 seconds of flying.
            static double sum = 0, most = 0;
            static int frames = 0;
            LARGE_INTEGER end;
            QueryPerformanceCounter(&end);
            const double ms = double(end.QuadPart - now.QuadPart) * 1000 / double(freq.QuadPart);
            sum += ms, most = (std::max)(most, ms);
            static ULONGLONG since = GetTickCount64();
            ++frames;
            if (GetTickCount64() - since > 20000) {
                logLine("flying costs %.2f ms a frame (most %.1f), %d frames in 20 s; clocks %.1f ms apart; %d full lists (most %.1f ms), %d swept; off its path by %.1f cm a frame (most %.0f)", sum / frames, most, frames, g_clockSum / frames, g_scans, g_scanMost, g_swept, g_toldSum / frames, g_toldMost);
                const auto& s = g_seat;
                const float n = float((std::max)(1, s.n));
                logLine("rider: hips %.3f to %.3f m over the bike, moving %.2f cm a frame (most %.1f); hands %.0f and %.0f cm from the grips; model off by %.1f cm at most; %d turns after missed frames",
                        s.lo, s.hi, s.step / n * 100, s.stepMost * 100, s.hand[0] / n * 100, s.hand[1] / n * 100, s.piece * 100, g_missed);
                g_seat.n = g_missed = 0;
                g_toldSum = g_toldMost = 0;
                g_clockSum = g_scanMost = 0, g_scans = 0, sum = most = 0, frames = 0, since = GetTickCount64();
            }
        }
    }
}

// Before a plugin reload: leave a plain bike behind and nothing else.
static void onUnload() {
    for (Missile& m : g_missiles) stopMissile(m);
    g_missiles.clear();
    removeBodies();
    stopFlying(true);
    removeParts();
    release(g_bike);
    g_bike = Entity{};
}

// ---- What Kerosene looks for in the plugin ----------------------------------------------------------------
struct MenuInfo { uint32_t size, major, minor, flags; char id[65], name[97], version[33]; };
static void onCall(void*) { g_spawnAsked = true; }
static void onPutAway(void*) { g_putAwayAsked = true; }
static void onLook(void*) { g_lookAsked = true; }
static void onHoming(void*, int32_t v) { g_homing = v != 0; }
static void onWeaponText(void*, char* out, uint32_t cap) { snprintf(out, cap, "%s", g_weaponName); }
extern "C" __declspec(dllexport) int32_t kerosene_addon_info(MenuInfo* o) {
    if (!o || o->size < sizeof(MenuInfo)) return 2;
    o->major = 1, o->minor = 1, o->flags = 0;
    strcpy_s(o->id, "local.oppressor-mk2"), strcpy_s(o->name, "Oppressor Mk II"), strcpy_s(o->version, kVersion);
    return 0;
}
extern "C" __declspec(dllexport) int32_t kerosene_addon_init(const MenuApi* api) {
    if (!api || api->size < sizeof(MenuApi)) return 5;
    const uint32_t page = api->menuCreate(api->ctx, "Oppressor Mk II");
    if (!page) return 1;
    api->addAction(api->ctx, page, "Bring Me the Oppressor Mk II", "Delivers it and puts you on it. On foot: tap R1 + d-pad up, or B. Hold them for the wheel.", onCall, nullptr);
    api->addAction(api->ctx, page, "Put It Away", "Takes the bike out of the world.", onPutAway, nullptr);
    api->addToggle(api->ctx, page, "Homing Missiles", "Also square (M) while flying.", g_homing, onHoming, nullptr);
    api->addAction(api->ctx, page, "Next Oppressor Look", "While flying, with the Oppressor's own model on. Also d-pad right, or N.", onLook, nullptr);
    api->addInfo(api->ctx, page, "Missiles From", "Fire one missile from a real P-996 LAZER and the bike copies that weapon.", onWeaponText, nullptr);
    g_menu = api;
    return 0;
}
extern "C" __declspec(dllexport) void kerosene_addon_shutdown() { g_menu = nullptr; }

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        if (!bindApi()) return FALSE;
        unloadHandlerRegister(module, onUnload);
        scriptRegister(module, scriptMain);
        scriptRegister(module, dressMain);
        scriptRegister(module, bodiesMain);
    } else if (reason == DLL_PROCESS_DETACH && scriptUnregister) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
    }
    return TRUE;
}
