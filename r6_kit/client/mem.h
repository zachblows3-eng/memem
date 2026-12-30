// usermode memory access + process attach
#pragma once
#include <windows.h>
#include <cstdint>
#include "offsets.h"
#include <vector>

struct Player {
    uint64_t ent, pawn;
    int team;
    float hp, hp_max;
    Vec3 head, neck, chest, pelvis, lfoot, rfoot;
};

enum class AttachResult {
    Ok,
    NotFound,
    AccessDenied,
    ModuleFail,
};

namespace mem {
    extern HANDLE g_proc;
    extern uint64_t g_base;

    AttachResult attach_any();
    void detach();

    bool read_raw(uint64_t addr, void* out, size_t size);

    template<typename T>
    inline T read(uint64_t addr) {
        T v{};
        read_raw(addr, &v, sizeof(T));
        return v;
    }

    uint64_t local_player();
    int local_team();
    Mat4 view_matrix();
    Vec3 read_bone(uint64_t pawn, int idx);
    std::vector<Player> players();
    bool world_to_screen(const Vec3& p, const Mat4& v, int sw, int sh, Vec2& out);
}
