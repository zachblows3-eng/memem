#include "mem.h"
#include <tlhelp32.h>
#include <psapi.h>

namespace mem {

HANDLE g_proc = nullptr;
uint64_t g_base = 0;

static const wchar_t* k_names[] = {
    L"RainbowSix.exe",
    L"RainbowSix_Vulkan.exe",
    L"RainbowSix_BE.exe",
    L"RainbowSix_DX11.exe",
};

static DWORD find_r6_pid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) do {
        for (auto n : k_names) {
            if (!_wcsicmp(pe.szExeFile, n)) { pid = pe.th32ProcessID; goto done; }
        }
    } while (Process32NextW(snap, &pe));
done:
    CloseHandle(snap);
    return pid;
}

AttachResult attach_any() {
    DWORD pid = find_r6_pid();
    if (!pid) return AttachResult::NotFound;
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc) return AttachResult::AccessDenied;
    HMODULE mods[256]; DWORD need = 0;
    if (!EnumProcessModules(g_proc, mods, sizeof(mods), &need) || need == 0) {
        CloseHandle(g_proc); g_proc = nullptr;
        return AttachResult::ModuleFail;
    }
    g_base = (uint64_t)mods[0];
    return g_base ? AttachResult::Ok : AttachResult::ModuleFail;
}

void detach() {
    if (g_proc) { CloseHandle(g_proc); g_proc = nullptr; }
    g_base = 0;
}

bool read_raw(uint64_t addr, void* out, size_t size) {
    if (!g_proc || !addr) return false;
    SIZE_T r;
    return ReadProcessMemory(g_proc, (LPCVOID)addr, out, size, &r) && r == size;
}

uint64_t game_manager() {
    return read<uint64_t>(g_base + off::GAME_MANAGER);
}

uint64_t camera_addr() {
    uint64_t gr = read<uint64_t>(g_base + off::GAME_RENDERER);
    if (!gr) return 0;
    uint64_t d = read<uint64_t>(gr + off::RENDERER_DEREF);
    if (!d) return 0;
    uint64_t el = read<uint64_t>(d + off::DEREF_ENGINELINK);
    if (!el) return 0;
    uint64_t eng = read<uint64_t>(el + off::ENGINELINK_ENGINE);
    if (!eng) return 0;
    return read<uint64_t>(eng + off::ENGINE_CAMERA);
}

bool read_camera(Camera& c) {
    uint64_t cam = camera_addr();
    if (!cam) return false;
    c.right   = read<Vec3>(cam + off::CAM_RIGHT);
    c.up      = read<Vec3>(cam + off::CAM_UP);
    c.forward = read<Vec3>(cam + off::CAM_FORWARD);
    c.pos     = read<Vec3>(cam + off::CAM_POS);
    c.fovx    = read<float>(cam + off::CAM_FOVX);
    c.fovy    = read<float>(cam + off::CAM_FOVY);
    return true;
}

int local_team() {
    uint64_t gm = game_manager();
    if (!gm) return -1;
    uint64_t list = read<uint64_t>(gm + off::ENTITY_LIST);
    if (!list) return -1;
    uint64_t ent = read<uint64_t>(list);
    if (!ent) return -1;
    uint64_t pi = read<uint64_t>(ent + off::ENT_PLAYERINFO);
    if (!pi) return -1;
    return read<int>(pi + off::PLAYER_TEAMID);
}

std::vector<Player> players() {
    std::vector<Player> out;
    uint64_t gm = game_manager();
    if (!gm) return out;
    uint64_t list = read<uint64_t>(gm + off::ENTITY_LIST);
    if (!list) return out;

    int lt = local_team();

    for (int i = 0; i < off::ENTITY_LIST_MAX; i++) {
        uint64_t ent = read<uint64_t>(list + i * 8);
        if (!ent) continue;

        uint64_t pi = read<uint64_t>(ent + off::ENT_PLAYERINFO);
        if (!pi) continue;
        int team = read<int>(pi + off::PLAYER_TEAMID);
        if (team < 0) continue;
        if (lt >= 0 && team == lt) continue;

        uint64_t info = read<uint64_t>(ent + off::ENT_INFO);
        if (!info) continue;
        uint64_t main = read<uint64_t>(info + off::INFO_MAIN);
        if (!main) continue;
        uint64_t child = read<uint64_t>(main + off::MAIN_CHILD);
        if (!child) continue;
        float hp = read<float>(child + off::CHILD_HEALTH);
        if (hp <= 0.0f || hp > 500.0f) continue;

        Player p{};
        p.ent  = ent;
        p.team = team;
        p.hp   = hp;
        p.pos  = read<Vec3>(ent + off::ENT_POS);
        p.neck = read<Vec3>(ent + off::ENT_NECK);
        p.head = read<Vec3>(ent + off::ENT_HEAD);
        out.push_back(p);
    }
    return out;
}

}
