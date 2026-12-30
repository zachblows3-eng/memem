#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include "offsets.h"

struct Camera {
    Vec3 right, up, forward, pos;
    float fovx, fovy;
};

struct Player {
    uint64_t ent;
    int team;
    float hp;
    Vec3 pos, neck, head;
};

enum class AttachResult { Ok, NotFound, AccessDenied, ModuleFail };

namespace mem {
    extern HANDLE g_proc;
    extern uint64_t g_base;

    AttachResult attach_any();
    void detach();

    bool read_raw(uint64_t addr, void* out, size_t size);
    template<typename T> inline T read(uint64_t addr) {
        T v{}; read_raw(addr, &v, sizeof(T)); return v;
    }

    uint64_t game_manager();
    uint64_t camera_addr();
    bool read_camera(Camera& c);
    int local_team();
    std::vector<Player> players();
}
