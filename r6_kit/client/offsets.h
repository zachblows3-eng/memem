#pragma once
#include <cstdint>

namespace off {
    // module-relative
    inline uint64_t GAME_MANAGER       = 0x04807FC8;
    inline uint64_t GAME_RENDERER      = 0x047BC660;

    // GameRenderer chain -> Camera
    inline uint64_t RENDERER_DEREF     = 0x0;
    inline uint64_t DEREF_ENGINELINK   = 0xD8;
    inline uint64_t ENGINELINK_ENGINE  = 0x218;
    inline uint64_t ENGINE_CAMERA      = 0x38;

    // Camera members
    inline uint64_t CAM_RIGHT          = 0x170;
    inline uint64_t CAM_UP             = 0x180;
    inline uint64_t CAM_FORWARD        = 0x190;
    inline uint64_t CAM_POS            = 0x1A0;
    inline uint64_t CAM_FOVX           = 0x1B0;
    inline uint64_t CAM_FOVY           = 0x1C4;

    // GameManager -> entity list (array of Entity*)
    inline uint64_t ENTITY_LIST        = 0xD0;
    inline int      ENTITY_LIST_MAX    = 64;

    // Entity chain
    inline uint64_t ENT_INFO           = 0x18;
    inline uint64_t INFO_MAIN          = 0xB8;
    inline uint64_t MAIN_CHILD         = 0x8;
    inline uint64_t CHILD_HEALTH       = 0x108;

    inline uint64_t ENT_PLAYERINFO     = 0x2A0;
    inline uint64_t PLAYER_TEAMID      = 0x140;
    inline uint64_t PLAYER_NAME        = 0x158;

    // Entity direct members
    inline uint64_t ENT_POS            = 0x1C0;
    inline uint64_t ENT_NECK           = 0x160;
    inline uint64_t ENT_HEAD           = 0x170;

    bool load_ini(const wchar_t* path);
}

struct Vec3 { float x, y, z;
    Vec3 operator-(const Vec3& o) const { return { x-o.x, y-o.y, z-o.z }; }
    float dot(const Vec3& o) const { return x*o.x + y*o.y + z*o.z; }
};
struct Vec2 { float x, y; };
