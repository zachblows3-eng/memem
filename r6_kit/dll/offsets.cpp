#include "offsets.h"
#include <windows.h>
#include <cstdio>
#include <string>
#include <cstring>
#include <cctype>

namespace off {

struct Entry { const char* key; uint64_t* dst; };

static Entry g_table[] = {
    { "GameManager",       &GAME_MANAGER },
    { "GameRenderer",      &GAME_RENDERER },
    { "RendererDeref",     &RENDERER_DEREF },
    { "DerefEngineLink",   &DEREF_ENGINELINK },
    { "EngineLinkEngine",  &ENGINELINK_ENGINE },
    { "EngineCamera",      &ENGINE_CAMERA },
    { "CamRight",          &CAM_RIGHT },
    { "CamUp",             &CAM_UP },
    { "CamForward",        &CAM_FORWARD },
    { "CamPos",            &CAM_POS },
    { "CamFovX",           &CAM_FOVX },
    { "CamFovY",           &CAM_FOVY },
    { "EntityList",        &ENTITY_LIST },
    { "EntInfo",           &ENT_INFO },
    { "InfoMain",          &INFO_MAIN },
    { "MainChild",         &MAIN_CHILD },
    { "ChildHealth",       &CHILD_HEALTH },
    { "EntPlayerInfo",     &ENT_PLAYERINFO },
    { "PlayerTeamId",      &PLAYER_TEAMID },
    { "PlayerName",        &PLAYER_NAME },
    { "EntPos",            &ENT_POS },
    { "EntNeck",           &ENT_NECK },
    { "EntHead",           &ENT_HEAD },
};

static void trim(std::string& s) {
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && std::isspace((unsigned char)s.back()))  s.pop_back();
}

bool load_ini(const wchar_t* path) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"r") != 0 || !f) return false;
    char line[512]; int set = 0;
    while (fgets(line, sizeof(line), f)) {
        std::string s = line;
        auto h = s.find('#'); if (h != std::string::npos) s.erase(h);
        auto c = s.find(';'); if (c != std::string::npos) s.erase(c);
        auto eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        trim(k); trim(v);
        if (k.empty() || v.empty()) continue;
        for (auto& e : g_table) {
            if (_stricmp(e.key, k.c_str()) == 0) {
                *e.dst = strtoull(v.c_str(), nullptr, 0);
                set++;
                break;
            }
        }
    }
    fclose(f);
    return set > 0;
}

}
