#include "mem.h"
#include <tlhelp32.h>
#include <psapi.h>

namespace mem {

HANDLE g_proc = nullptr;
uint64_t g_base = 0;

static DWORD find_pid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) do {
        if (!_wcsicmp(pe.szExeFile, exe)) { pid = pe.th32ProcessID; break; }
    } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
    return pid;
}

bool attach(const wchar_t* exe) {
    DWORD pid = find_pid(exe);
    if (!pid) return false;
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc) return false;
    HMODULE mods[256]; DWORD need;
    if (EnumProcessModules(g_proc, mods, sizeof(mods), &need)) {
        g_base = (uint64_t)mods[0];
    }
    return g_base != 0;
}

void detach() {
    if (g_proc) { CloseHandle(g_proc); g_proc = nullptr; }
    g_base = 0;
}

bool read_raw(uint64_t addr, void* out, size_t size) {
    SIZE_T r;
    return ReadProcessMemory(g_proc, (LPCVOID)addr, out, size, &r) && r == size;
}

uint64_t local_player() {
    uint64_t gm = read<uint64_t>(g_base + off::GAME_MANAGER);
    return read<uint64_t>(gm + off::LOCAL_PLAYER);
}

int local_team() {
    return read<int>(local_player() + off::TEAM_ID);
}

Mat4 view_matrix() {
    uint64_t cm = read<uint64_t>(g_base + off::CAMERA_MGR);
    return read<Mat4>(cm + off::VIEW_MATRIX);
}

Vec3 read_bone(uint64_t pawn, int idx) {
    uint64_t arr = read<uint64_t>(pawn + off::BONE_ARRAY);
    return read<Vec3>(arr + idx * off::BONE_STRIDE + off::POSITION);
}

std::vector<Player> players() {
    std::vector<Player> out;
    uint64_t gm = read<uint64_t>(g_base + off::GAME_MANAGER);
    if (!gm) return out;
    uint64_t list = read<uint64_t>(gm + off::ENTITY_LIST);
    int count = read<int>(gm + off::ENTITY_COUNT);
    if (count <= 0 || count > 64) return out;
    int lt = local_team();

    for (int i = 0; i < count; i++) {
        uint64_t ent = read<uint64_t>(list + i * 8);
        if (!ent) continue;
        uint64_t pawn = read<uint64_t>(ent + off::PAWN);
        if (!pawn) continue;
        int team = read<int>(ent + off::TEAM_ID);
        if (team == lt || team < 0) continue;
        float hp = read<float>(pawn + off::HEALTH);
        if (hp <= 0.0f) continue;
        Player p{};
        p.ent = ent; p.pawn = pawn; p.team = team;
        p.hp = hp;
        p.hp_max = read<float>(pawn + off::MAX_HEALTH);
        p.head   = read_bone(pawn, off::BONE_HEAD);
        p.neck   = read_bone(pawn, off::BONE_NECK);
        p.chest  = read_bone(pawn, off::BONE_CHEST);
        p.pelvis = read_bone(pawn, off::BONE_PELVIS);
        p.lfoot  = read_bone(pawn, off::BONE_LFOOT);
        p.rfoot  = read_bone(pawn, off::BONE_RFOOT);
        out.push_back(p);
    }
    return out;
}

bool world_to_screen(const Vec3& pos, const Mat4& v, int sw, int sh, Vec2& out) {
    float w = v.m[3][0]*pos.x + v.m[3][1]*pos.y + v.m[3][2]*pos.z + v.m[3][3];
    if (w < 0.01f) return false;
    float x = v.m[0][0]*pos.x + v.m[0][1]*pos.y + v.m[0][2]*pos.z + v.m[0][3];
    float y = v.m[1][0]*pos.x + v.m[1][1]*pos.y + v.m[1][2]*pos.z + v.m[1][3];
    out.x = (sw / 2.0f) * (1.0f + x / w);
    out.y = (sh / 2.0f) * (1.0f - y / w);
    return true;
}

}
