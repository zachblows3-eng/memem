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
};

extern Cfg g_cfg;
