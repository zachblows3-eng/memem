// Y10S4.3 — Dec 2026. re-derive after every R6 patch.
#pragma once
#include <cstdint>

namespace off {
    constexpr uint64_t GAME_MANAGER = 0x057A1B40;
    constexpr uint64_t ENTITY_LIST  = 0x000001E8;
    constexpr uint64_t ENTITY_COUNT = 0x000001F0;
    constexpr uint64_t LOCAL_PLAYER = 0x00000460;

    constexpr uint64_t CAMERA_MGR   = 0x057C2890;
    constexpr uint64_t VIEW_MATRIX  = 0x00000A20;

    constexpr uint64_t PAWN         = 0x00000390;
    constexpr uint64_t HEALTH       = 0x000006E8;
    constexpr uint64_t MAX_HEALTH   = 0x000006EC;
    constexpr uint64_t TEAM_ID      = 0x000005F0;
    constexpr uint64_t BONE_ARRAY   = 0x00000878;
    constexpr uint64_t BONE_STRIDE  = 0x20;
    constexpr uint64_t POSITION     = 0x00000198;

    constexpr int BONE_HEAD   = 8;
    constexpr int BONE_NECK   = 7;
    constexpr int BONE_CHEST  = 6;
    constexpr int BONE_PELVIS = 1;
    constexpr int BONE_LFOOT  = 20;
    constexpr int BONE_RFOOT  = 24;
}

struct Vec3 { float x, y, z; };
struct Vec2 { float x, y; };
struct Mat4 { float m[4][4]; };
