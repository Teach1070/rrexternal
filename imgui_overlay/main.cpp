// imgui_overlay/main.cpp — ROB RUN ESP overlay. EFI read + real chain (GOM -> UnityEntry -> Game -> GameModel -> Battle -> World -> players).
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx9.h"
#include <d3d9.h>
#include <psapi.h>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>
#include <string>
#include <unordered_map>
#include <utility>
#include "../client/efi_mem.h"

// ---- confirmed chain offsets (build 0x6B042A5B) ----
#define GOM_RVA              0x2230768u  // UnityPlayer.dll
#define OFF_ENTRY_GAME       0x28u
#define OFF_GAME_GAMEMODEL   0xD8u
#define OFF_GAMEMODEL_BATTLE 0x10u
#define OFF_BATTLE_ENTITIES  0x90u
#define OFF_BATTLE_CAMERA    0x358u
#define OFF_BATTLE_WORLD     0x60u
#define OFF_WEM_BATTLE_CHARS 0x18u
#define DICT_ENTRIES         0x18u
#define DICT_COUNT           0x20u
#define DICT_STRIDE          0x18u
#define DICT_VALUE           0x10u
#define ARR_DATA             0x20u
#define OFF_CHAR_ID          0x38u
#define OFF_CHAR_TRANSFORM   0x58u
#define OFF_CHAR_REPL        0x60u
#define OFF_CHAR_PBM         0x258u
#define OFF_CTM_X            0x10u
#define OFF_CTM_Y            0x14u
#define OFF_CTM_Z            0x18u
#define OFF_CAM_POS          0x10u
#define OFF_CAM_FWD          0x3Cu
#define OFF_CAM_RIGHT        0x48u
#define OFF_CAM_UP           0x54u
#define CAM_FOV_DEG          60.0f

struct V3 { float x, y, z; };

static Mem mem;
static uint32_t pid = 0;
static int SW = 1920, SH = 1080;
static bool g_ready = false;
static bool g_driver_ok = false;

struct Player { uint64_t obj; int id; V3 pos; V3 rawPos; V3 vel; bool local; bool inveh; bool crouch; int health; bool dead; int roleIdx; char weapon[32]; char role[32]; char name[40]; };
static std::vector<Player> g_players;
static V3 g_camPos{}, g_camFwd{}, g_camRight{}, g_camUp{};
static float g_focal = 0;

// ---------- helpers ----------
static bool pl(uint64_t v) { return v >= 0x10000ULL && v < 0x00007FFFFFFFFFFFULL; }
static uint64_t u64r(uint64_t a) { uint64_t v = 0; mem.read(pid, a, v); return v; }
static int32_t i32r(uint64_t a) { int32_t v = 0; mem.read(pid, a, v); return v; }
static bool v3r(uint64_t a, V3& o) { return mem.read(pid, a, &o, sizeof(V3)); }

// IL2CPP string: length @ +0x10, UTF-16 chars @ +0x14
static bool u_string(uint64_t str, char* out, int n) {
    out[0] = 0;
    if (!pl(str)) return false;
    int32_t len = i32r(str + 0x10);
    if (len <= 0 || len > 256) return false;
    wchar_t wbuf[257] = { 0 };
    if (!mem.read(pid, str + 0x14, wbuf, (size_t)len * 2)) return false;
    wbuf[len] = 0;
    WideCharToMultiByte(CP_UTF8, 0, wbuf, len, out, n - 1, NULL, NULL);
    out[n - 1] = 0;
    return out[0] != 0;
}

static bool cls_name(uint64_t klass, char* out, int n) {
    out[0] = 0;
    if (!pl(klass)) return false;
    uint64_t np = u64r(klass + 0x10);
    if (!pl(np)) return false;
    char tmp[160] = { 0 };
    size_t tries[] = { 160, 96, 64, 32, 16, 8 };
    for (auto w : tries) { memset(tmp, 0, sizeof(tmp)); if (mem.read(pid, np, tmp, w)) break; }
    tmp[sizeof(tmp) - 1] = 0;
    strncpy_s(out, n, tmp, n - 1);
    return out[0] != 0;
}
static bool is_class(uint64_t obj, const char* want) {
    if (!pl(obj)) return false;
    char nm[160] = { 0 };
    if (!cls_name(u64r(obj), nm, sizeof(nm))) return false;
    return _stricmp(nm, want) == 0;
}
static bool ascii_at(uint64_t ptr, char* out, int n) {
    out[0] = 0;
    if (!pl(ptr)) return false;
    char tmp[96] = { 0 };
    size_t tries[] = { 96, 64, 32, 16, 8 };
    for (auto w : tries) { memset(tmp, 0, sizeof(tmp)); if (mem.read(pid, ptr, tmp, w)) break; }
    int i = 0;
    while (i < 95 && i + 1 < n && tmp[i]) {
        if ((unsigned char)tmp[i] < 32 || (unsigned char)tmp[i] > 126) return false;
        out[i] = tmp[i]; i++;
    }
    out[i] = 0;
    return i > 0;
}
static uint32_t find_pid(const wchar_t* exe) {
    DWORD pids[2048] = { 0 }; DWORD needed = 0;
    if (!EnumProcesses(pids, sizeof(pids), &needed)) return 0;
    for (DWORD i = 0; i < needed / sizeof(DWORD); i++) {
        if (!pids[i]) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]);
        if (!h) continue;
        wchar_t path[MAX_PATH] = { 0 };
        DWORD n = GetProcessImageFileNameW(h, path, MAX_PATH);
        CloseHandle(h);
        if (!n) continue;
        const wchar_t* base = path;
        for (const wchar_t* p = path; *p; ++p) if (*p == L'\\') base = p + 1;
        if (_wcsicmp(base, exe) == 0) return pids[i];
    }
    return 0;
}
static uint64_t entry_component(uint64_t object) {
    uint64_t array = u64r(object + 0x20);
    int32_t count = i32r(object + 0x30);
    if (!pl(array) || count < 1 || count > 256) return 0;
    for (int i = 0; i < count; i++) {
        uint64_t native = u64r(array + (uint64_t)i * 0x10 + 8);
        if (!pl(native)) continue;
        uint64_t handle = u64r(native + 0x18) & ~7ULL;
        uint64_t managed = pl(handle) ? u64r(handle) : 0;
        if (is_class(managed, "UnityEntry")) return managed;
        managed = u64r(native + 0x28);
        if (is_class(managed, "UnityEntry")) return managed;
    }
    return 0;
}

// ---------- chain ----------
static bool resolve_chain(uint64_t& gameModel, uint64_t& battleModel, uint64_t& battle, uint64_t& world, uint64_t& cam) {
    uint64_t up = 0, usz = 0;
    if (!mem.module(pid, L"UnityPlayer.dll", up, usz)) return false;
    uint64_t gom = u64r(up + GOM_RVA);
    if (!pl(gom)) return false;
    uint64_t entry = 0;
    unsigned lists[] = { 0x18u, 0x28u, 0x08u };
    for (int li = 0; li < 3 && !entry; li++) {
        uint64_t node = u64r(gom + lists[li]);
        uint64_t end = u64r(gom + lists[li] - 8);
        for (int n = 0; pl(node) && node != end && n < 4096; n++) {
            uint64_t object = u64r(node + 0x10);
            char name[64] = { 0 };
            if (pl(object) && ascii_at(u64r(object + 0x50), name, sizeof(name)) && !strcmp(name, "UnityEntry")) {
                entry = entry_component(object);
                break;
            }
            uint64_t next = u64r(node + 8);
            if (next == node) break;
            node = next;
        }
    }
    if (!pl(entry)) return false;
    uint64_t game = u64r(entry + OFF_ENTRY_GAME);
    gameModel = u64r(game + OFF_GAME_GAMEMODEL);
    battleModel = u64r(gameModel + OFF_GAMEMODEL_BATTLE);
    battle = u64r(battleModel + OFF_BATTLE_ENTITIES);
    world = u64r(battle + OFF_BATTLE_WORLD);
    cam = u64r(battleModel + OFF_BATTLE_CAMERA);
    return pl(gameModel) && pl(battleModel) && pl(battle) && pl(world) && pl(cam);
}

static void read_camera(uint64_t cam) {
    v3r(cam + OFF_CAM_POS, g_camPos);
    v3r(cam + OFF_CAM_FWD, g_camFwd);
    v3r(cam + OFF_CAM_RIGHT, g_camRight);
    v3r(cam + OFF_CAM_UP, g_camUp);
    g_focal = (SH / 2.0f) / tanf(CAM_FOV_DEG * 3.14159265f / 360.0f);
}

// ---------- skeleton: native Unity TransformAccess bones ----------
#pragma pack(push, 1)
struct MESH_TRS { float p[4], q[4], s[4]; };   // 48 bytes: position, quaternion, scale
#pragma pack(pop)

// world position of one bone from its local TRS walked up through the parents
static int mesh_point(const MESH_TRS* trs, const int* parents, int count, int index, float* out) {
    if (index < 0 || index >= count) return 0;
    float vx = trs[index].p[0], vy = trs[index].p[1], vz = trs[index].p[2];
    int parent = parents[index], steps = 0;
    while (parent >= 0 && parent < count && steps++ < 128) {
        const MESH_TRS* m = &trs[parent];
        float x = vx * m->s[0], y = vy * m->s[1], z = vz * m->s[2];
        float qx = m->q[0], qy = m->q[1], qz = m->q[2], qw = m->q[3];
        float tx = 2 * (qy * z - qz * y), ty = 2 * (qz * x - qx * z), tz = 2 * (qx * y - qy * x);
        vx = m->p[0] + x + qw * tx + (qy * tz - qz * ty);
        vy = m->p[1] + y + qw * ty + (qz * tx - qx * tz);
        vz = m->p[2] + z + qw * tz + (qx * ty - qy * tx);
        parent = parents[parent];
    }
    if (parent != -1 || !std::isfinite(vx) || !std::isfinite(vy) || !std::isfinite(vz)) return 0;
    out[0] = vx; out[1] = vy; out[2] = vz; return 1;
}

struct SkelData {
    uint64_t trsArr = 0;
    int cap = 0;
    std::vector<int> parents;
    std::vector<MESH_TRS> trs;    // per-frame buffer
    std::vector<float> world;     // per-frame world positions (cap * 3)
};
static std::unordered_map<int, SkelData> g_skel;   // entity id -> skeleton
static uint64_t g_updater = 0;
static bool opt_skel = true;
static char g_myRole[32] = { 0 };   // forward declaration; defined later with the aim settings

// Find BattleEntitiesUpdater: an object whose field +0x18 points at `battle`.
// In combat the heap is far larger than in the lobby: measured distance between the
// battle object and its updater was ~4.4 GB, so a 1 GB window misses it.
// We scan 1 GB first (fast, usually enough in the lobby), then 8 GB.
// The wide pass is RESUMABLE: it keeps its cursor across calls so a long scan does not
// stall a single frame, and progress continues on the following ticks.
struct UpdaterScan {
    uint64_t battle = 0;      // scan target this cursor belongs to
    uint64_t cursor = 0;      // next address to read
    uint64_t hi = 0;          // end of the current window
    int pass = 0;             // 0 = 1 GB window, 1 = 8 GB window
    bool active = false;
};
static UpdaterScan g_upScan;

static void updater_scan_reset(uint64_t battle) {
    g_upScan = UpdaterScan{};
    g_upScan.battle = battle;
    g_upScan.pass = 0;
    g_upScan.active = true;
    g_upScan.cursor = battle > 0x40000000ULL ? battle - 0x40000000ULL : 0x10000;
    g_upScan.hi = battle + 0x40000000ULL;
}

// Scans at most `budgetBytes` per call. Returns the updater when found, 0 otherwise.
static uint64_t scan_for_updater(uint64_t battle, uint64_t budgetBytes = 0x4000000ULL) {
    static std::vector<uint8_t> buf(0x100000);
    if (!g_upScan.active || g_upScan.battle != battle) updater_scan_reset(battle);

    uint64_t scanned = 0;
    while (g_upScan.active && scanned < budgetBytes) {
        if (g_upScan.cursor >= g_upScan.hi) {
            // window exhausted: move to the wide 8 GB window, or give up
            if (g_upScan.pass == 0) {
                g_upScan.pass = 1;
                g_upScan.cursor = battle > 0x200000000ULL ? battle - 0x200000000ULL : 0x10000;
                g_upScan.hi = battle + 0x200000000ULL;
                continue;
            }
            g_upScan.active = false;
            return 0;
        }
        uint64_t a = g_upScan.cursor;
        size_t n = (size_t)((g_upScan.hi - a) < buf.size() ? (g_upScan.hi - a) : buf.size());
        g_upScan.cursor = a + n;
        scanned += n;
        if (!mem.read(pid, a, buf.data(), n)) continue;
        for (size_t i = 0; i + 8 <= n; i += 8) {
            uint64_t v; memcpy(&v, &buf[i], 8);
            if (v != battle) continue;
            uint64_t cand = a + i - 0x18;
            if (!pl(cand) || !is_class(cand, "BattleEntitiesUpdater")) continue;
            if (!is_class(u64r(cand + 0x70), "BattleModel")) continue;
            g_upScan.active = false;
            return cand;
        }
    }
    return 0;
}

// resolve every character's native bone hierarchy: view -> anim -> head/torso anchors -> TransformAccess
// NOTE: builds into a local map and only REPLACES g_skel when at least one rig resolved.
// Clearing up-front used to wipe a good cache on every retry tick, so a slow 8 GB scan
// left the skeleton permanently empty in the render path.
static void refresh_skeletons(uint64_t battle) {
    if (!(pl(g_updater) && u64r(g_updater + 0x18) == battle && is_class(g_updater, "BattleEntitiesUpdater")))
        g_updater = scan_for_updater(battle);
    if (!pl(g_updater)) return;
    uint64_t views = u64r(g_updater + 0x110);
    if (!pl(views)) return;                       // transient: keep the updater, retry next tick
    int32_t nv = i32r(views + 0x20);
    uint64_t arr = u64r(views + 0x18);
    if (!pl(arr) || nv <= 0 || nv > 4096) return; // transient: keep the updater, retry next tick
    std::unordered_map<int, SkelData> fresh;
    for (int i = 0; i < nv; i++) {
        uint64_t entry = arr + 0x20 + (uint64_t)i * 0x18;
        int32_t eid = i32r(entry + 8);
        uint64_t view = u64r(entry + 0x10);
        if (!pl(view)) continue;
        uint64_t anim = u64r(view + 0x28);
        if (!pl(anim)) continue;
        uint64_t head = u64r(anim + 0x28);
        uint64_t torso = u64r(anim + 0x30);
        if (!pl(head) || !pl(torso)) continue;
        uint64_t t[5] = { u64r(head + 0x28), u64r(head + 0x20),
                          u64r(torso + 0x30), u64r(torso + 0x28), u64r(torso + 0x20) };
        uint64_t h = 0; int ok = 1;
        for (int k = 0; k < 5; k++) {
            uint64_t native = pl(t[k]) ? u64r(t[k] + 0x10) : 0;
            uint64_t hk = pl(native) ? u64r(native + 0x28) : 0;
            int idx = pl(native) ? i32r(native + 0x30) : -1;
            int cap = pl(hk) ? i32r(hk + 0x10) : 0;
            if (!pl(hk) || (k && hk != h) || cap < 1 || cap > 2048 || idx < 0 || idx >= cap) { ok = 0; break; }
            if (!k) h = hk;
        }
        if (!ok) continue;
        int cap = i32r(h + 0x10);
        if (cap < 1 || cap > 2048) continue;
        uint64_t arrays[4] = { 0 };
        if (!mem.read(pid, h + 0x18, arrays, sizeof(arrays))) continue;
        if (!pl(arrays[0]) || !pl(arrays[1])) continue;
        SkelData sd;
        sd.trsArr = arrays[0];
        sd.cap = cap;
        sd.parents.resize(cap);
        if (!mem.read(pid, arrays[1], sd.parents.data(), (size_t)cap * 4)) continue;
        sd.trs.resize(cap);
        sd.world.resize((size_t)cap * 3);
        fresh[eid] = std::move(sd);
    }
    if (!fresh.empty()) g_skel = std::move(fresh);   // keep the old cache if this pass found nothing
}

// cached player objects (resolved rarely); positions re-sampled every frame
static std::vector<uint64_t> g_objs;
static std::vector<int32_t> g_ids;
static std::vector<bool> g_locals;
static std::vector<uint64_t> g_trs;
static std::vector<bool> g_inveh;
static std::vector<uint64_t> g_hp, g_deadptr, g_crouchptr;
static std::unordered_map<int, std::string> g_names;   // entity id -> nickname
static std::unordered_map<uint64_t, std::pair<V3, DWORD>> g_lastPos;   // velocity tracking
static std::unordered_map<uint64_t, V3> g_smoothPos;                  // interpolated positions
static float esp_smooth = 0.35f;
static std::vector<std::string> g_weapons, g_roles;
static std::vector<int> g_roleIdx;
static bool g_chainOk = false;
static int g_frame = 0;
static uint64_t g_world = 0, g_cam = 0;
static uint64_t g_battleModel = 0, g_aimTarget = 0, g_rotation = 0;

// ---------- world objects (cargo / vehicles / containers) ----------
struct WorldObj { uint64_t obj; int kind; V3 pos; char label[48]; };
// kinds: 0 cargo, 1 car, 2 helicopter, 3 container, 4 loot, 5 static loot
static std::vector<WorldObj> g_worldObjs;

// ILootModel.Transform sits at 0x30 (after Id/SpawnTickIndex); LootObjectModel adds IsTaken @ 0x10
static void read_dict_positions(uint64_t dict, int kind, const char* tag, std::vector<WorldObj>& out, bool skipTaken) {
    if (!pl(dict)) return;
    int32_t n = i32r(dict + DICT_COUNT);
    uint64_t arr = u64r(dict + DICT_ENTRIES);
    if (!pl(arr) || n <= 0 || n > 8192) return;
    uint64_t data = arr + ARR_DATA;
    for (int i = 0; i < n; i++) {
        uint64_t m = u64r(data + (uint64_t)i * DICT_STRIDE + DICT_VALUE);
        if (!pl(m)) continue;
        if (skipTaken) {
            // LootObjectModel._isTaken -> IPrimitiveData<bool> value at +0x18
            uint64_t taken = u64r(m + 0x10);
            if (pl(taken)) { uint8_t t = 0; if (mem.read(pid, taken + 0x18, &t, 1) && t) continue; }
        }
        uint64_t tr = u64r(m + 0x30);
        if (!pl(tr)) continue;
        V3 p;
        if (!v3r(tr + 0x10, p)) continue;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
        if (p.x == 0.0f && p.y == 0.0f && p.z == 0.0f) continue;
        WorldObj w{};
        w.obj = m; w.kind = kind; w.pos = p;
        strncpy_s(w.label, sizeof(w.label), tag, sizeof(w.label) - 1);
        out.push_back(w);
    }
}

static void read_world_objects(uint64_t world) {
    g_worldObjs.clear();
    read_dict_positions(u64r(world + 0xC8), 0, "CARGO", g_worldObjs, false);   // _cargos
    read_dict_positions(u64r(world + 0x60), 1, "CAR", g_worldObjs, false);     // _cars
    read_dict_positions(u64r(world + 0x68), 2, "HELI", g_worldObjs, false);    // _helicopters
    read_dict_positions(u64r(world + 0x20), 3, "BOX", g_worldObjs, false);     // _containers
    read_dict_positions(u64r(world + 0x38), 4, "LOOT", g_worldObjs, true);     // _loots
    read_dict_positions(u64r(world + 0x98), 5, "SLOOT", g_worldObjs, true);    // _staticLootObjects
}

static void refresh_world() {
    uint64_t gm = 0, bm = 0, b = 0, w = 0, cam = 0;
    if (!resolve_chain(gm, bm, b, w, cam)) { g_chainOk = false; return; }
    g_battleModel = bm; g_world = w; g_cam = cam;
    g_rotation = u64r(bm + 0x40);
    g_aimTarget = u64r(bm + 0x198);
    g_objs.clear(); g_ids.clear(); g_locals.clear(); g_trs.clear(); g_inveh.clear();
    g_hp.clear(); g_deadptr.clear(); g_crouchptr.clear(); g_weapons.clear(); g_roles.clear();
    g_roleIdx.clear();
    g_names.clear();

    // nicknames: BattleModel.BattleCharacterSlotsModel -> _slots dict -> SlotModel._data
    {
        uint64_t slotsModel = u64r(bm + 0x4D0);
        if (pl(slotsModel)) {
            uint64_t dict = u64r(slotsModel + 0x10);
            if (pl(dict)) {
                int32_t sn = i32r(dict + 0x20);
                uint64_t sarr = u64r(dict + 0x18);
                if (pl(sarr) && sn > 0 && sn <= 256) {
                    uint64_t sdata = sarr + 0x20;
                    for (int i = 0; i < sn; i++) {
                        uint64_t slot = u64r(sdata + (uint64_t)i * 0x18 + 0x10);
                        if (!pl(slot)) continue;
                        uint64_t sd = u64r(slot + 0x10);
                        if (!pl(sd)) continue;
                        int32_t eid = i32r(sd + 0x20);
                        uint64_t nick = u64r(sd + 0x30);
                        char nm[40] = { 0 };
                        if (pl(nick)) u_string(nick, nm, sizeof(nm));
                        if (nm[0]) g_names[eid] = nm;
                    }
                }
            }
        }
    }
    uint64_t dict = u64r(w + OFF_WEM_BATTLE_CHARS);
    if (pl(dict)) {
        int32_t count = i32r(dict + DICT_COUNT);
        uint64_t arr = u64r(dict + DICT_ENTRIES);
        if (pl(arr) && count > 0 && count <= 256) {
            uint64_t data = arr + ARR_DATA;
            for (int i = 0; i < count; i++) {
                uint64_t val = u64r(data + (uint64_t)i * DICT_STRIDE + DICT_VALUE);
                if (!pl(val)) continue;
                uint64_t tr = u64r(val + OFF_CHAR_TRANSFORM);
                if (!pl(tr)) continue;
                g_objs.push_back(val);
                g_ids.push_back(i32r(val + OFF_CHAR_ID));
                g_locals.push_back(pl(u64r(val + OFF_CHAR_PBM)));
                // seated in a vehicle? InVehicleModel._entityId.value >= 0
                bool inveh = false;
                {
                    uint64_t iv = u64r(val + 0x1C8);
                    if (pl(iv)) {
                        uint64_t eid = u64r(iv + 0x10);
                        int32_t seat = -1;
                        if (pl(eid)) mem.read(pid, eid + 0x18, &seat, 4);
                        inveh = seat >= 0;
                    }
                }
                g_inveh.push_back(inveh);
                g_trs.push_back(tr);
                // cache health value holder + dead value holder (an IPrimitiveData pointer each)
                uint64_t hpModel = 0, deadPtr = 0;
                {
                    uint64_t cdata = u64r(val + 0x40);          // BattleCharacterData
                    if (pl(cdata)) {
                        uint64_t priv = u64r(cdata + 0x28);     // PrivateData
                        if (pl(priv)) {
                            uint64_t h = u64r(priv + 0x38);     // Health (IPrimitiveData<int>)
                            if (pl(h)) hpModel = h;
                        }
                    }
                    uint64_t isdead = u64r(val + 0xF0);         // IsDead (IPrimitiveModel<bool>)
                    if (pl(isdead)) {
                        uint64_t d = u64r(isdead + 0x10);
                        if (pl(d)) deadPtr = d;
                    }
                }
                g_hp.push_back(hpModel);
                g_deadptr.push_back(deadPtr);
                uint64_t crouchPtr = 0;
                {
                    uint64_t cm = u64r(val + 0x160);   // CrouchModel
                    if (pl(cm)) {
                        uint64_t cb = u64r(cm + 0x10); // _isCrouching (IPrimitiveData<bool>)
                        if (pl(cb)) crouchPtr = cb;
                    }
                }
                g_crouchptr.push_back(crouchPtr);
                char weapon[32] = { 0 }, role[32] = { 0 };
                int roleIdx = -1;
                uint64_t dd = u64r(val + 0x40);
                if (pl(dd)) {
                    uint64_t common = u64r(dd + 0x20);
                    if (pl(common)) {
                        uint64_t ref = u64r(common + 0xB8);
                        uint64_t desc = pl(ref) ? u64r(ref + 0x18) : 0;
                        uint64_t str = pl(desc) ? u64r(desc + 0x10) : 0;
                        if (pl(str)) u_string(str, weapon, sizeof(weapon));
                        // role: CommonData.Role -> value -> Id (string). Classify by the id string (robust).
                        uint64_t ref2 = u64r(common + 0x20);
                        uint64_t desc2 = pl(ref2) ? u64r(ref2 + 0x18) : 0;
                        if (pl(desc2)) {
                            uint64_t str2 = u64r(desc2 + 0x10);   // Identified.Id
                            if (pl(str2)) u_string(str2, role, sizeof(role));
                        }
                    }
                }
                g_weapons.push_back(weapon);
                g_roles.push_back(role);
                g_roleIdx.push_back(roleIdx);
            }
        }
    }
    refresh_skeletons(b);
    read_world_objects(w);
    g_chainOk = true;
}

static void sample_players() {
    g_players.clear();
    read_camera(g_cam);
    DWORD now = GetTickCount();
    for (size_t i = 0; i < g_objs.size(); i++) {
        V3 pos;
        if (!v3r(g_trs[i] + OFF_CTM_X, pos)) continue;
        if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z)) continue;
        Player p;
        p.obj = g_objs[i]; p.id = g_ids[i]; p.local = g_locals[i]; p.pos = pos;
        p.inveh = g_inveh[i];
        p.crouch = false;
        if (pl(g_crouchptr[i])) { uint8_t c = 0; mem.read(pid, g_crouchptr[i] + 0x18, &c, 1); p.crouch = c != 0; }
        p.health = -1; p.dead = false;
        if (pl(g_hp[i])) { int32_t hp = -1; mem.read(pid, g_hp[i] + 0x18, &hp, 4); if (hp >= 0) p.health = hp; }
        if (pl(g_deadptr[i])) { uint8_t d = 0; mem.read(pid, g_deadptr[i] + 0x18, &d, 1); p.dead = d != 0; }
        // velocity (smoothed) for target lead
        p.vel = { 0, 0, 0 };
        auto it = g_lastPos.find(p.obj);
        if (it != g_lastPos.end()) {
            DWORD dt = now - it->second.second;
            if (dt > 0 && dt < 500) {
                float inv = 1000.0f / (float)dt;
                V3 v{ (pos.x - it->second.first.x) * inv,
                      (pos.y - it->second.first.y) * inv,
                      (pos.z - it->second.first.z) * inv };
                // discard teleports / respawns
                if (fabsf(v.x) < 60.0f && fabsf(v.y) < 60.0f && fabsf(v.z) < 60.0f) p.vel = v;
            }
        }
        g_lastPos[p.obj] = std::make_pair(pos, now);
        // interpolate: the network transform only updates ~20 Hz, the render runs faster.
        p.rawPos = pos;
        auto sit = g_smoothPos.find(p.obj);
        if (sit == g_smoothPos.end()) {
            p.pos = pos;
            g_smoothPos[p.obj] = pos;
        } else {
            const V3& prev = sit->second;
            float d = fabsf(pos.x - prev.x) + fabsf(pos.y - prev.y) + fabsf(pos.z - prev.z);
            if (d > 6.0f) {                      // teleport / respawn: snap
                p.pos = pos;
            } else {
                float k = esp_smooth;            // 0..1, higher = snappier
                p.pos.x = prev.x + (pos.x - prev.x) * k;
                p.pos.y = prev.y + (pos.y - prev.y) * k;
                p.pos.z = prev.z + (pos.z - prev.z) * k;
            }
            g_smoothPos[p.obj] = p.pos;
        }
        strncpy_s(p.weapon, sizeof(p.weapon), g_weapons[i].c_str(), sizeof(p.weapon) - 1);
        strncpy_s(p.role, sizeof(p.role), g_roles[i].c_str(), sizeof(p.role) - 1);
        p.roleIdx = g_roleIdx[i];
        auto it2 = g_names.find(p.id);
        strncpy_s(p.name, sizeof(p.name), it2 != g_names.end() ? it2->second.c_str() : "", sizeof(p.name) - 1);
        if (p.local && p.role[0]) strncpy_s(g_myRole, sizeof(g_myRole), p.role, sizeof(g_myRole) - 1);
        g_players.push_back(p);
    }
}

static bool world_to_screen(const V3& w, float& sx, float& sy) {
    float dx = w.x - g_camPos.x, dy = w.y - g_camPos.y, dz = w.z - g_camPos.z;
    float cx = dx * g_camRight.x + dy * g_camRight.y + dz * g_camRight.z;
    float cy = dx * g_camUp.x + dy * g_camUp.y + dz * g_camUp.z;
    float cz = dx * g_camFwd.x + dy * g_camFwd.y + dz * g_camFwd.z;
    if (cz <= 0.1f) return false;
    sx = SW * 0.5f + (cx / cz) * g_focal;
    sy = SH * 0.5f - (cy / cz) * g_focal;
    return true;
}

// ---------- D3D9 ----------
static LPDIRECT3D9         g_pD3D = NULL;
static LPDIRECT3DDEVICE9   g_pd3dDevice = NULL;
static D3DPRESENT_PARAMETERS g_d3dpp = {};
static HWND hwnd = NULL;
static bool opt_esp = true, opt_boxes = true, opt_local = false, opt_dead = false;
static bool opt_aim = true;
static int  aim_mode = 0;        // 0 = silent (write AimTargetModel), 1 = mouse
static float aim_fov = 150.0f;   // crosshair radius, px
static float aim_smooth = 0.30f; // 0.05 slow .. 1.0 instant
static float aim_height = 1.55f; // standing aim height above feet
static float aim_lead = 0.06f;   // velocity lead in seconds
static float aim_maxdist = 200.0f;
static int   aim_role = 0;       // 0 all, 1 cops only, 2 robbers only, 3 citizens only
static bool  aim_no_role = true; // ignore role filtering entirely (target everyone)
static bool  aim_no_dead = true; // skip dead players
static int  aim_key = VK_RBUTTON;
static bool opt_radar = true;
static bool opt_cargo = true, opt_cars = true, opt_boxes2 = true, opt_loot = true;
static bool aim_ignore_dead = true;
static float cargo_range = 300.0f;
static float radar_range = 150.0f;   // metres shown from the edge to the centre
static const int radar_px = 210;
static bool menu_open = true;
static int menu_key = VK_INSERT;
static bool capturing_key = false;
static bool prevDown[256] = { false };

static const char* key_name(int vk) {
    switch (vk) {
    case VK_INSERT: return "INSERT";
    case VK_HOME:   return "HOME";
    case VK_END:    return "END";
    case VK_DELETE: return "DEL";
    case VK_PRIOR:  return "PGUP";
    case VK_NEXT:   return "PGDN";
    case VK_TAB:    return "TAB";
    case VK_CAPITAL:return "CAPS";
    case VK_SPACE:  return "SPACE";
    case VK_RETURN: return "ENTER";
    case VK_BACK:   return "BACK";
    case VK_ESCAPE: return "ESC";
    case VK_F1: return "F1";  case VK_F2: return "F2";
    case VK_F3: return "F3";  case VK_F4: return "F4";
    case VK_F5: return "F5";  case VK_F6: return "F6";
    case VK_F7: return "F7";  case VK_F8: return "F8";
    case VK_F9: return "F9";  case VK_F10: return "F10";
    case VK_F11: return "F11"; case VK_F12: return "F12";
    default:
        if (vk >= 'A' && vk <= 'Z') { static char c[2]; c[0] = (char)vk; c[1] = 0; return c; }
        if (vk >= '0' && vk <= '9') { static char d[2]; d[0] = (char)vk; d[1] = 0; return d; }
        return "???";
    }
}

static void save_cfg() {
    FILE* f = nullptr;
    if (fopen_s(&f, "rr_esp.cfg", "wb") == 0 && f) { fwrite(&menu_key, 4, 1, f); fclose(f); }
}
static void load_cfg() {
    FILE* f = nullptr;
    if (fopen_s(&f, "rr_esp.cfg", "rb") == 0 && f) {
        int k = 0;
        if (fread(&k, 4, 1, f) == 1 && k >= 0x08 && k <= 0xFE) menu_key = k;
        fclose(f);
    }
}
static void capture_menu_key() {
    if (!capturing_key) return;
    for (int k = 0x08; k <= 0xFE; k++) {
        if (k == VK_LBUTTON || k == VK_RBUTTON || k == VK_MBUTTON ||
            k == VK_XBUTTON1 || k == VK_XBUTTON2 ||
            k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU ||
            k == VK_LWIN || k == VK_RWIN) continue;
        bool down = (GetAsyncKeyState(k) & 0x8000) != 0;
        if (down && !prevDown[k]) { menu_key = k; capturing_key = false; save_cfg(); }
        prevDown[k] = down;
    }
}

static bool CreateDeviceD3D(HWND h) {
    if ((g_pD3D = Direct3DCreate9(D3D_SDK_VERSION)) == NULL) return false;
    ZeroMemory(&g_d3dpp, sizeof(g_d3dpp));
    g_d3dpp.Windowed = TRUE;
    g_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_d3dpp.BackBufferFormat = D3DFMT_UNKNOWN;
    g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    if (g_pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, h, D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_d3dpp, &g_pd3dDevice) < 0) return false;
    return true;
}
static void CleanupDeviceD3D() {
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = NULL; }
    if (g_pD3D) { g_pD3D->Release(); g_pD3D = NULL; }
}
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (ImGui_ImplWin32_WndProcHandler(h, msg, w, l)) return true;
    switch (msg) {
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_SIZE: if (g_pd3dDevice && w != SIZE_MINIMIZED) { g_d3dpp.BackBufferWidth = LOWORD(l); g_d3dpp.BackBufferHeight = HIWORD(l); g_pd3dDevice->Reset(&g_d3dpp); } return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

static void draw_menu() {
    ImGui::SetNextWindowSize(ImVec2(320, 260), ImGuiCond_FirstUseEver);
    ImGui::Begin("ROB RUN | ESP", nullptr, ImGuiWindowFlags_NoCollapse);
    ImGui::TextColored(ImVec4(0.55f, 0.75f, 1.0f, 1.0f), "EFI driver: %s | game: %s | players: %d",
        g_driver_ok ? "YES" : "NO", g_ready ? "YES" : "NO", (int)g_players.size());
    ImGui::Separator();
    ImGui::Checkbox("ESP", &opt_esp);
    ImGui::Checkbox("Boxes", &opt_boxes);
    ImGui::Checkbox("Local", &opt_local);
    ImGui::Checkbox("Dead", &opt_dead);
    ImGui::Separator();
    ImGui::Checkbox("Radar", &opt_radar);
    ImGui::SliderFloat("Radar range", &radar_range, 50.0f, 400.0f, "%.0f m");
    ImGui::Separator();
    ImGui::Checkbox("Cargo ESP", &opt_cargo);
    ImGui::Checkbox("Vehicles ESP", &opt_cars);
    ImGui::Checkbox("Containers ESP", &opt_boxes2);
    ImGui::Checkbox("Loot ESP", &opt_loot);
    ImGui::SliderFloat("World range", &cargo_range, 50.0f, 800.0f, "%.0f m");
    ImGui::SliderFloat("ESP smooth", &esp_smooth, 0.10f, 1.0f, "%.2f");
    ImGui::Separator();
    ImGui::Checkbox("Aim assist", &opt_aim);
    const char* modes[] = { "Silent", "Mouse" };
    ImGui::Combo("Mode", &aim_mode, modes, 2);
    ImGui::SliderFloat("FOV", &aim_fov, 30.0f, 500.0f, "%.0f px");
    ImGui::SliderFloat("Smooth", &aim_smooth, 0.05f, 1.0f, "%.2f");
    ImGui::SliderFloat("Height", &aim_height, 1.20f, 1.80f, "%.2f");
    ImGui::SliderFloat("Lead", &aim_lead, 0.0f, 0.20f, "%.2f s");
    ImGui::SliderFloat("Max dist", &aim_maxdist, 10.0f, 400.0f, "%.0f m");
    ImGui::Checkbox("Target everyone (no role filter)", &aim_no_role);
    if (!aim_no_role) {
        const char* roles[] = { "All", "Cops only", "Robbers only", "Citizens only" };
        ImGui::Combo("Target role", &aim_role, roles, 4);
    }
    ImGui::Checkbox("Ignore dead", &aim_no_dead);
    ImGui::Text("Hold right mouse = aim");
    ImGui::Separator();
    ImGui::Text("Menu key: %s", key_name(menu_key));
    if (ImGui::Button("Set menu key")) {
        capturing_key = true;
        for (int k = 0; k < 256; k++) prevDown[k] = (GetAsyncKeyState(k) & 0x8000) != 0;
    }
    if (capturing_key) { ImGui::SameLine(); ImGui::TextColored(ImVec4(1, 1, 0, 1), "press a key..."); }
    ImGui::Text("END = quit overlay");
    ImGui::End();
}

// classify by the role id string (robust vs enum-index drift)
static ImU32 roleColor(const Player& p) {
    if (p.local) return IM_COL32(90, 200, 255, 255);          // self: cyan
    if (p.dead)  return IM_COL32(130, 130, 130, 170);        // dead: grey
    if (!_stricmp(p.role, "cop"))    return IM_COL32(70, 130, 240, 255);  // police: blue
    if (!_stricmp(p.role, "robber")) return IM_COL32(255, 70, 70, 255);   // robber: red
    return IM_COL32(235, 235, 235, 255);                     // civilian/other: white
}

static void draw_radar() {
    if (!opt_radar || !g_ready) return;
    const Player* me = nullptr;
    for (auto& p : g_players) if (p.local) { me = &p; break; }
    if (!me) return;

    ImGui::SetNextWindowSize(ImVec2((float)radar_px + 16.0f, (float)radar_px + 46.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Radar", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoResize);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float R = (float)radar_px * 0.46f;
    ImVec2 c(origin.x + (float)radar_px * 0.5f, origin.y + (float)radar_px * 0.5f);

    dl->AddCircleFilled(c, R, IM_COL32(10, 10, 14, 170));
    dl->AddCircle(c, R, IM_COL32(120, 160, 220, 120), 64, 1.0f);
    dl->AddCircle(c, R * 0.5f, IM_COL32(120, 160, 220, 60), 48, 1.0f);
    dl->AddLine(ImVec2(c.x - R, c.y), ImVec2(c.x + R, c.y), IM_COL32(120, 160, 220, 40));
    dl->AddLine(ImVec2(c.x, c.y - R), ImVec2(c.x, c.y + R), IM_COL32(120, 160, 220, 40));

    float cyaw = atan2f(g_camFwd.x, g_camFwd.z);
    float rng = radar_range > 1.0f ? radar_range : 1.0f;
    for (auto& p : g_players) {
        if (p.local) continue;
        if (!opt_dead && p.dead) continue;
        float rx = p.pos.x - me->pos.x;
        float rz = p.pos.z - me->pos.z;
        float dist = sqrtf(rx * rx + rz * rz);
        if (dist > rng) continue;
        float ang = atan2f(rx, rz) - cyaw;
        float px = c.x + (sinf(ang) * dist / rng) * R;
        float py = c.y - (cosf(ang) * dist / rng) * R;
        dl->AddCircleFilled(ImVec2(px, py), 3.2f, roleColor(p));
    }
    // local player + facing arrow
    dl->AddCircleFilled(c, 4.0f, IM_COL32(90, 200, 255, 255));
    dl->AddTriangleFilled(ImVec2(c.x, c.y - 9.0f), ImVec2(c.x - 5.0f, c.y + 3.0f), ImVec2(c.x + 5.0f, c.y + 3.0f),
                          IM_COL32(90, 200, 255, 220));

    ImGui::Dummy(ImVec2((float)radar_px, (float)radar_px));
    ImGui::Text("%.0f m", rng);
    ImGui::End();
}

static void draw_world_esp() {
    if (!g_ready || !opt_esp) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    for (auto& w : g_worldObjs) {
        if (w.kind == 0 && !opt_cargo) continue;
        if ((w.kind == 1 || w.kind == 2) && !opt_cars) continue;
        if (w.kind == 3 && !opt_boxes2) continue;
        if ((w.kind == 4 || w.kind == 5) && !opt_loot) continue;
        float dx = w.pos.x - g_camPos.x, dy = w.pos.y - g_camPos.y, dz = w.pos.z - g_camPos.z;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist > cargo_range) continue;
        float sx, sy;
        if (!world_to_screen(w.pos, sx, sy)) continue;

        ImU32 col = IM_COL32(255, 215, 60, 235);            // cargo: gold
        if (w.kind == 1) col = IM_COL32(90, 230, 190, 235); // car: teal
        if (w.kind == 2) col = IM_COL32(200, 140, 255, 235);// heli: violet
        if (w.kind == 3) col = IM_COL32(255, 150, 60, 235); // container: orange
        if (w.kind == 4) col = IM_COL32(120, 255, 120, 245); // loot: green
        if (w.kind == 5) col = IM_COL32(120, 255, 120, 160); // static loot: dim green

        float s = 5.0f + 900.0f / (dist > 1 ? dist : 1);
        if (s < 6.0f) s = 6.0f;
        if (s > 26.0f) s = 26.0f;

        dl->AddRect(ImVec2(sx - s * 0.5f, sy - s), ImVec2(sx + s * 0.5f, sy), col, 0, 0, 1.3f);
        dl->AddCircleFilled(ImVec2(sx, sy - s * 0.5f), 1.6f, col);
        char buf[96];
        snprintf(buf, sizeof(buf), "%s %.0fm", w.label, dist);
        dl->AddText(ImVec2(sx + s * 0.6f, sy - s * 0.75f), col, buf);
    }
}

static void draw_esp() {
    if (!opt_esp || !g_ready) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    for (auto& p : g_players) {
        if (!opt_local && p.local) continue;
        if (!opt_dead && p.dead) continue;
        // project feet + head so the box matches the real player size at any distance
        float fx, fy, hx, hy;
        if (!world_to_screen(p.pos, fx, fy)) continue;
        V3 head = p.pos; head.y += p.inveh ? 1.0f : 1.75f;
        bool haveHead = world_to_screen(head, hx, hy);
        float bh = haveHead ? (fy - hy) : 0.0f;
        if (!(bh > 4.0f)) bh = 40.0f;
        if (bh > 900.0f) bh = 900.0f;
        float bw = bh * 0.44f;
        float dist = sqrtf((p.pos.x - g_camPos.x) * (p.pos.x - g_camPos.x) + (p.pos.y - g_camPos.y) * (p.pos.y - g_camPos.y) + (p.pos.z - g_camPos.z) * (p.pos.z - g_camPos.z));
        ImU32 col = roleColor(p);
        ImVec2 a(hx - bw * 0.5f, hy), b(hx + bw * 0.5f, fy);

        // boxes / names / hp are controlled by opt_boxes
        if (opt_boxes) {
            dl->AddRect(a, b, col, 0, 0, 1.6f);
            // corner ticks
            float tick = bw * 0.22f;
            dl->AddLine(ImVec2(a.x, a.y), ImVec2(a.x + tick, a.y), col, 2.0f);
            dl->AddLine(ImVec2(a.x, a.y), ImVec2(a.x, a.y + tick), col, 2.0f);
            dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x - tick, a.y), col, 2.0f);
            dl->AddLine(ImVec2(b.x, a.y), ImVec2(b.x, a.y + tick), col, 2.0f);
            dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x + tick, b.y), col, 2.0f);
            dl->AddLine(ImVec2(a.x, b.y), ImVec2(a.x, b.y - tick), col, 2.0f);
            dl->AddLine(ImVec2(b.x, b.y), ImVec2(b.x - tick, b.y), col, 2.0f);
            dl->AddLine(ImVec2(b.x, b.y), ImVec2(b.x, b.y - tick), col, 2.0f);
        }
        // health bar on the left edge
        if (opt_boxes && p.health >= 0 && bh > 8.0f) {
            float frac = p.health / 100.0f; if (frac > 1.0f) frac = 1.0f; if (frac < 0.0f) frac = 0.0f;
            float barW = 3.0f, gap = 3.0f;
            float x0 = a.x - gap - barW;
            dl->AddRectFilled(ImVec2(x0, a.y), ImVec2(x0 + barW, b.y), IM_COL32(0, 0, 0, 160));
            dl->AddRectFilled(ImVec2(x0, b.y - bh * frac), ImVec2(x0 + barW, b.y),
                frac > 0.5f ? IM_COL32(90, 230, 90, 255) : (frac > 0.25f ? IM_COL32(240, 200, 60, 255) : IM_COL32(235, 70, 70, 255)));
        }
        if (opt_boxes) {
            char buf[128];
            const char* top = p.name[0] ? p.name : (p.weapon[0] ? p.weapon : p.role);
            if (p.health >= 0)
                snprintf(buf, sizeof(buf), "%s%s  %d  %.0fm", p.local ? "[me] " : "", top, p.health, dist);
            else
                snprintf(buf, sizeof(buf), "%s%s  %.0fm", p.local ? "[me] " : "", top, dist);
            dl->AddText(ImVec2(a.x, a.y - 14), IM_COL32(255, 255, 255, 235), buf);
        }
        // skeleton: world bone positions from the animated TRS, drawn as body joints
        if (opt_esp && dist < 120.0f) {
            auto it = g_skel.find(p.id);
            if (it != g_skel.end()) {
                SkelData& sd = it->second;
                if (mem.read(pid, sd.trsArr, sd.trs.data(), (size_t)sd.cap * 48)) {
                    for (int b = 0; b < sd.cap; b++) {
                        float* w = &sd.world[(size_t)b * 3];
                        if (!mesh_point(sd.trs.data(), sd.parents.data(), sd.cap, b, w)) w[0] = NAN;
                    }
                    // Anchor on the skeleton itself, not on p.pos: in combat the character
                    // transform and the bone root do not always sit at the same height.
                    // The root bone (parent == -1) is the true origin of this rig.
                    float ox = p.pos.x, oy = p.pos.y, oz = p.pos.z;
                    for (int b = 0; b < sd.cap; b++) {
                        if (sd.parents[b] != -1) continue;
                        const float* w = &sd.world[(size_t)b * 3];
                        if (std::isfinite(w[0])) { ox = w[0]; oy = w[1]; oz = w[2]; }
                        break;
                    }
                    // reject bones that fly away from the rig root (> 2.5 m in any axis)
                    for (int b = 0; b < sd.cap; b++) {
                        float* w = &sd.world[(size_t)b * 3];
                        if (!std::isfinite(w[0])) continue;
                        if (fabsf(w[0] - ox) > 2.5f || fabsf(w[2] - oz) > 2.5f ||
                            w[1] < oy - 1.2f || w[1] > oy + 3.0f) w[0] = NAN;
                    }
                    // has-child map: leaf bones are finger tips, teeth, hair helpers -> skipped
                    std::vector<uint8_t> hasChild(sd.cap, 0);
                    for (int b = 1; b < sd.cap; b++) {
                        int q = sd.parents[b];
                        if (q > 0 && q < sd.cap) hasChild[q] = 1;
                    }
                    for (int b = 1; b < sd.cap; b++) {
                        int par = sd.parents[b];
                        if (par <= 0 || par >= sd.cap) continue;
                        const MESH_TRS& lb = sd.trs[b];
                        float sx = fabsf(lb.s[0]), sy = fabsf(lb.s[1]), sz = fabsf(lb.s[2]);
                        if (!(sx > 0.35f && sx < 2.5f)) continue;
                        if (sy > sx * 2.2f || sz > sx * 2.2f) continue;   // non-uniform: cloth/props
                        const float* w = &sd.world[(size_t)b * 3];
                        const float* pw = &sd.world[(size_t)par * 3];
                        if (!std::isfinite(w[0]) || !std::isfinite(pw[0])) continue;
                        float lx = w[0] - pw[0], ly = w[1] - pw[1], lz = w[2] - pw[2];
                        float len = sqrtf(lx * lx + ly * ly + lz * lz);
                        if (len < 0.09f || len > 0.45f) continue;
                        // face/jaw/hair fans: leaf bones inside the head sphere (relative to rig root)
                        float hx = w[0] - ox, hz = w[2] - oz;
                        float headTop = oy + (p.inveh ? 1.05f : 1.75f);
                        bool inHead = w[1] > headTop - 0.28f &&
                                      (hx * hx + hz * hz) < 0.14f * 0.14f;
                        if (inHead) continue;
                        if (!hasChild[b]) continue;
                        float s1x, s1y, s2x, s2y;
                        if (!world_to_screen(V3{ w[0], w[1], w[2] }, s1x, s1y)) continue;
                        if (!world_to_screen(V3{ pw[0], pw[1], pw[2] }, s2x, s2y)) continue;
                        dl->AddLine(ImVec2(s1x, s1y), ImVec2(s2x, s2y), col, 1.3f);
                    }
                }
            }
        }
    }
    if (opt_aim && aim_mode == 1) {
        ImDrawList* d2 = ImGui::GetBackgroundDrawList();
        d2->AddCircle(ImVec2(SW * 0.5f, SH * 0.5f), aim_fov, IM_COL32(255, 255, 255, 90), 64, 1.0f);
    }
}

static void do_aim() {
    if (!g_ready || !opt_aim) return;
    bool held = (GetAsyncKeyState(aim_key) & 0x8000) != 0;
    static uint64_t lockObj = 0;   // sticky target (avoids flipping between two players)
    static DWORD lockAt = 0;
    if (!held) { lockObj = 0; return; }
    if (g_players.empty() || !g_camPos.x && !g_camPos.y && !g_camPos.z) { lockObj = 0; return; }

    // aim point: feet + height, adjusted for seated/crouched, plus a small velocity lead
    auto aimPoint = [](const Player& p, V3& out) {
        float h = p.inveh ? (aim_height - 1.15f) : (p.crouch ? (aim_height - 0.42f) : aim_height);
        out.x = p.pos.x + p.vel.x * aim_lead;
        out.y = p.pos.y + h + p.vel.y * aim_lead;
        out.z = p.pos.z + p.vel.z * aim_lead;
    };

    // FOV expressed as an angle so selection is resolution/focal independent
    float fovAng = atanf(aim_fov / g_focal);
    if (!(fovAng > 0.0f)) fovAng = 0.1f;

    auto angleTo = [&](const Player& p, float& outAng) -> bool {
        V3 a; aimPoint(p, a);
        float dx = a.x - g_camPos.x;
        float dy = a.y - g_camPos.y;
        float dz = a.z - g_camPos.z;
        float len = sqrtf(dx * dx + dy * dy + dz * dz);
        if (len < 0.5f) return false;
        float dot = (dx * g_camFwd.x + dy * g_camFwd.y + dz * g_camFwd.z) / len;
        if (dot <= 0.05f) return false;         // behind the camera
        outAng = acosf(dot > 1.0f ? 1.0f : dot);
        return true;
    };

    // ---- candidate filter ----
    // only distance and (optionally) dead matter. NO role filtering: every player is
    // lockable, whatever their role, unless the user explicitly picks a role filter.
    auto eligible = [](const Player& p) {
        if (p.local) return false;
        if (aim_no_dead && p.dead) return false;
        if (aim_no_role) return true;                    // hard bypass: role never disqualifies
        float d = sqrtf((p.pos.x - g_camPos.x) * (p.pos.x - g_camPos.x) +
                        (p.pos.y - g_camPos.y) * (p.pos.y - g_camPos.y) +
                        (p.pos.z - g_camPos.z) * (p.pos.z - g_camPos.z));
        if (d > aim_maxdist) return false;
        if (aim_role == 1) {
            if (_stricmp(p.role, "cop") != 0) return false;
        } else if (aim_role == 2) {
            if (_stricmp(p.role, "robber") != 0) return false;
        } else if (aim_role == 3) {
            if (_stricmp(p.role, "cop") == 0 || _stricmp(p.role, "robber") == 0) return false;
        }
        return true;
    };

    // keep the locked target while it stays inside a slightly wider cone
    int bestIdx = -1; float bestAng = fovAng;
    float lockAng = 0.0f;
    if (lockObj) {
        for (int i = 0; i < (int)g_players.size(); i++) {
            if (g_players[i].obj != lockObj) continue;
            if (eligible(g_players[i]) && angleTo(g_players[i], lockAng) && lockAng <= fovAng * 1.35f) {
                bestIdx = i; bestAng = lockAng;
            }
            break;
        }
    }
    if (bestIdx < 0) {
        for (int i = 0; i < (int)g_players.size(); i++) {
            if (!eligible(g_players[i])) continue;
            float ang;
            if (!angleTo(g_players[i], ang)) continue;
            if (ang < bestAng) { bestAng = ang; bestIdx = i; }
        }
        if (bestIdx >= 0) lockAt = GetTickCount();
    }
    if (bestIdx < 0) { lockObj = 0; return; }

    const Player& tp = g_players[bestIdx];
    V3 ap; aimPoint(tp, ap);
    float dx = ap.x - g_camPos.x;
    float dy = ap.y - g_camPos.y;
    float dz = ap.z - g_camPos.z;
    float horiz = sqrtf(dx * dx + dz * dz);
    if (horiz < 0.5f) { lockObj = 0; return; }
    float tYaw = atan2f(dx, dz);
    float tPitch = -atan2f(dy, horiz);

    if (aim_mode == 0) {
        lockObj = g_players[bestIdx].obj;
        if (!g_rotation) return;
        // smooth toward the target angle instead of teleporting (keeps it stable)
        float curYaw = 0.0f, curPitch = 0.0f;
        mem.read(pid, g_rotation + 0x10, &curYaw, 4);
        mem.read(pid, g_rotation + 0x14, &curPitch, 4);
        // adaptive smoothing: snap hard when far off, keep the fine tracking smooth
        float k = aim_smooth;
        float err = sqrtf(bestAng * bestAng);
        if (err > 0.14f) {                     // > ~8 deg -> acquire fast
            float boost = (err - 0.14f) / 0.35f; if (boost > 1.0f) boost = 1.0f;
            k = aim_smooth + (1.0f - aim_smooth) * boost;
        }
        // shortest way around the yaw circle
        float dyaw = tYaw - curYaw;
        while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
        while (dyaw < -3.14159265f) dyaw += 6.2831853f;
        float yaw = curYaw + dyaw * k;
        float pitch = curPitch + (tPitch - curPitch) * k;
        if (yaw > 3.14159265f) yaw -= 6.2831853f;
        if (yaw < -3.14159265f) yaw += 6.2831853f;
        mem.write(pid, g_rotation + 0x10, &yaw, 4);
        mem.write(pid, g_rotation + 0x14, &pitch, 4);
    } else {
        if (!held) return;
        float sx, sy;
        if (world_to_screen(tp.pos, sx, sy)) SetCursorPos((int)sx, (int)(sy - 30));
    }
}

int main() {
    load_cfg();
    SW = GetSystemMetrics(SM_CXSCREEN);
    SH = GetSystemMetrics(SM_CYSCREEN);
    g_driver_ok = mem.open();
    if (!g_driver_ok) { printf("[-] EFI driver unreachable\n"); }
    pid = find_pid(L"ROB RUN.exe");
    printf("[*] pid=%u\n", pid);
    g_ready = pid != 0;

    RECT rc; GetWindowRect(GetDesktopWindow(), &rc);
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, L"RREsp", NULL };
    RegisterClassExW(&wc);
    hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED, wc.lpszClassName, L"", WS_POPUP, 0, 0, SW, SH, NULL, NULL, wc.hInstance, NULL);
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    if (!CreateDeviceD3D(hwnd)) { CleanupDeviceD3D(); return 1; }
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->AddFontDefault();
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init(g_pd3dDevice);

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (GetAsyncKeyState(menu_key) & 1) {
            menu_open = !menu_open;
            LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            if (menu_open) ex &= ~WS_EX_TRANSPARENT; else ex |= WS_EX_TRANSPARENT;
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
        }
        if (GetAsyncKeyState(VK_END) & 1) { done = true; break; }   // END quits the overlay

        // re-find the game if it isn't running yet (launcher may start it after us)
        if (!pid) { pid = find_pid(L"ROB RUN.exe"); g_ready = pid != 0; }

        // refresh game state
        if (g_ready) {
            // re-resolve the whole chain more often and immediately when the world pointer
            // changed (new match / map / lobby transition invalidates every cached pointer)
            bool force = false;
            if (g_chainOk) {
                // cheap validity probe: world root must still be a WorldEntitiesModel with a live dict
                uint64_t probe = u64r(g_world + OFF_WEM_BATTLE_CHARS);
                if (!pl(probe)) force = true;
                // and the aim rotation must still be sane
                if (pl(g_rotation)) {
                    float yaw = 0.0f;
                    if (!mem.read(pid, g_rotation + 0x10, &yaw, 4) || !std::isfinite(yaw) || fabsf(yaw) > 7.0f)
                        force = true;
                }
            }
            if (!g_chainOk || force || (++g_frame % 90 == 0)) {
                uint64_t prevWorld = g_world;
                refresh_world();
                if (g_chainOk && g_world != prevWorld) {
                    // session changed: drop every cache built on the old world
                    g_skel.clear();
                    g_updater = 0;
                    g_smoothPos.clear();
                    g_lastPos.clear();
                    g_players.clear();
                    g_worldObjs.clear();
                }
            }
            if (g_chainOk) {
                sample_players();
                // skeleton data lives on a slow refresh; if it came back empty (session change,
                // views not populated yet) keep trying every frame until it fills up
                if (g_skel.empty() && opt_esp) refresh_skeletons(u64r(g_battleModel + OFF_BATTLE_ENTITIES));
            } else {
                g_players.clear();
                g_aimTarget = 0;
                g_rotation = 0;
                g_skel.clear();
                g_updater = 0;
            }
            // nothing valid to aim at -> drop the lock instead of writing stale angles
            if (g_chainOk && g_players.empty()) { g_aimTarget = 0; }
        }

        do_aim();

        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        draw_esp();
        draw_world_esp();
        draw_radar();
        if (menu_open) draw_menu();
        capture_menu_key();
        ImGui::EndFrame();

        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_ARGB(0, 0, 0, 0), 1.0f, 0);
        if (g_pd3dDevice->BeginScene() >= 0) {
            ImGui::Render();
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            g_pd3dDevice->EndScene();
        }
        g_pd3dDevice->Present(NULL, NULL, NULL, NULL);
    }
    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}
