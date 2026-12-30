#pragma once
#include <atomic>
#include <windows.h>

enum : int { BONE_HEAD = 0, BONE_NECK = 1, BONE_BODY = 2 };

struct Cfg {
    std::atomic<bool>  aim_on       { true };
    std::atomic<bool>  esp_on       { true };
    std::atomic<bool>  esp_box      { true };
    std::atomic<bool>  esp_hp       { true };
    std::atomic<bool>  esp_text     { true };
    std::atomic<bool>  esp_skeleton { false };

    std::atomic<int>   aim_bone     { BONE_HEAD };
    std::atomic<int>   aim_key      { VK_XBUTTON2 };
    std::atomic<float> aim_fov_px   { 160.0f };
    std::atomic<float> aim_smooth   { 2.8f };
    std::atomic<float> aim_sens     { 1.0f };   // multiplier on the computed delta
    std::atomic<bool>  aim_debug    { true };

    // live telemetry, written by aim thread, read by draw thread
    std::atomic<bool>  dbg_key_down { false };
    std::atomic<bool>  dbg_locked   { false };
    std::atomic<int>   dbg_dx       { 0 };
    std::atomic<int>   dbg_dy       { 0 };
};

extern Cfg g_cfg;
