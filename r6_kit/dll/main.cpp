// language: C++17, file: main.cpp, target: Windows 11 x64, MSVC
// r6_kit internal DLL — thread body, started by DllMain
#include "mem.h"
#include "cfg.h"
#include "ui.h"
#include "offsets.h"
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

Cfg g_cfg;

static int g_sw, g_sh;
static std::atomic<bool> g_run{ true };
static Camera g_cam_snap{};
static std::vector<Player> g_players_snap;
static SRWLOCK g_lock = SRWLOCK_INIT;

static bool w2s(const Vec3& world, const Camera& c, int sw, int sh, Vec2& out) {
    Vec3 d = world - c.pos;
    float fx = d.dot(c.forward);
    if (fx < 0.01f) return false;
    float rx = d.dot(c.right);
    float uy = d.dot(c.up);
    float tx = c.fovx, ty = c.fovy;
    if (tx <= 0.0f || ty <= 0.0f) return false;
    out.x = (sw * 0.5f) + (sw * 0.5f) * (rx / fx) / tx;
    out.y = (sh * 0.5f) - (sh * 0.5f) * (uy / fx) / ty;
    return true;
}

static void snapshot_loop() {
    while (g_run.load()) {
        Camera c;
        bool ok = mem::read_camera(c);
        auto ps = mem::players();
        AcquireSRWLockExclusive(&g_lock);
        if (ok) g_cam_snap = c;
        g_players_snap = std::move(ps);
        ReleaseSRWLockExclusive(&g_lock);
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
}

static Vec3 pick_bone(const Player& p, int b) {
    switch (b) {
        case BONE_HEAD: return p.head;
        case BONE_NECK: return p.neck;
        case BONE_BODY: return p.pos;
    }
    return p.head;
}

static int pick_target(const std::vector<Player>& ps, const Camera& c, int bone, float fov_px) {
    int best = -1;
    float best_d = fov_px * fov_px;
    float cx = g_sw / 2.0f, cy = g_sh / 2.0f;
    for (size_t i = 0; i < ps.size(); i++) {
        Vec2 sp;
        if (!w2s(pick_bone(ps[i], bone), c, g_sw, g_sh, sp)) continue;
        float dx = sp.x - cx, dy = sp.y - cy;
        float d = dx*dx + dy*dy;
        if (d < best_d) { best_d = d; best = (int)i; }
    }
    return best;
}

static void nudge(int dx, int dy) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_MOVE_NOCOALESCE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    if (SendInput(1, &in, sizeof(in)) == 0) mouse_event(MOUSEEVENTF_MOVE, dx, dy, 0, 0);
}

static void aim_loop() {
    float cx = g_sw / 2.0f, cy = g_sh / 2.0f;
    while (g_run.load()) {
        if (!g_cfg.aim_on.load()) {
            g_cfg.dbg_key_down.store(false);
            g_cfg.dbg_locked.store(false);
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            continue;
        }
        int key = g_cfg.aim_key.load();
        bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
        g_cfg.dbg_key_down.store(down);
        if (down) {
            int bone = g_cfg.aim_bone.load();
            float fov = g_cfg.aim_fov_px.load();
            float sm  = g_cfg.aim_smooth.load();
            float ks  = g_cfg.aim_sens.load();

            std::vector<Player> ps; Camera c;
            AcquireSRWLockShared(&g_lock);
            ps = g_players_snap; c = g_cam_snap;
            ReleaseSRWLockShared(&g_lock);

            int idx = pick_target(ps, c, bone, fov);
            g_cfg.dbg_locked.store(idx >= 0);
            if (idx >= 0) {
                Vec2 sp;
                if (w2s(pick_bone(ps[idx], bone), c, g_sw, g_sh, sp)) {
                    float fx = (sp.x - cx) * ks / sm;
                    float fy = (sp.y - cy) * ks / sm;
                    int mx = (int)std::round(fx);
                    int my = (int)std::round(fy);
                    if (mx == 0 && fx != 0.0f) mx = (fx > 0) ? 1 : -1;
                    if (my == 0 && fy != 0.0f) my = (fy > 0) ? 1 : -1;
                    g_cfg.dbg_dx.store(mx); g_cfg.dbg_dy.store(my);
                    if (mx || my) nudge(mx, my);
                }
            } else {
                g_cfg.dbg_dx.store(0); g_cfg.dbg_dy.store(0);
            }
        } else {
            g_cfg.dbg_locked.store(false);
            g_cfg.dbg_dx.store(0); g_cfg.dbg_dy.store(0);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
}

static ID2D1Factory* d2d = nullptr;
static ID2D1HwndRenderTarget* rt = nullptr;
static ID2D1SolidColorBrush *br_red, *br_green, *br_black, *br_white, *br_yellow;
static IDWriteFactory* dwf = nullptr;
static IDWriteTextFormat* fmt = nullptr;

static void init_d2d(HWND hw) {
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    RECT rc; GetClientRect(hw, &rc);
    d2d->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hw, D2D1::SizeU(rc.right, rc.bottom), D2D1_PRESENT_OPTIONS_IMMEDIATELY),
        &rt);
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 0.1f, 0.1f, 1), &br_red);
    rt->CreateSolidColorBrush(D2D1::ColorF(0.1f, 1, 0.3f, 1), &br_green);
    rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &br_black);
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br_white);
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 0.85f, 0.1f, 1), &br_yellow);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(&dwf));
    dwf->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"", &fmt);
}

static void draw_text(float x, float y, const std::wstring& s, ID2D1SolidColorBrush* b) {
    D2D1_RECT_F r{ x, y, x + 500, y + 20 };
    rt->DrawTextW(s.c_str(), (UINT32)s.size(), fmt, r, b);
}
static void line(Vec2 a, Vec2 b, ID2D1SolidColorBrush* br, float w = 1.5f) {
    rt->DrawLine(D2D1::Point2F(a.x, a.y), D2D1::Point2F(b.x, b.y), br, w);
}

static void draw_player(const Player& p, const Camera& c) {
    Vec2 head, feet;
    if (!w2s(p.head, c, g_sw, g_sh, head)) return;
    if (!w2s(p.pos,  c, g_sw, g_sh, feet)) return;
    float ht = feet.y - head.y;
    if (ht < 10) return;
    float w = ht * 0.5f;
    float x = head.x - w / 2;
    float y = head.y - ht * 0.12f;
    float total_h = ht * 1.15f;
    if (g_cfg.esp_box.load()) {
        D2D1_RECT_F box{ x, y, x + w, y + total_h };
        rt->DrawRectangle(box, br_black, 3.0f);
        rt->DrawRectangle(box, br_red, 1.2f);
    }
    if (g_cfg.esp_hp.load()) {
        float pct = p.hp / 100.0f;
        if (pct < 0) pct = 0; if (pct > 1) pct = 1;
        D2D1_RECT_F bg{ x - 7, y, x - 2, y + total_h };
        D2D1_RECT_F fg{ x - 7, y + total_h * (1 - pct), x - 2, y + total_h };
        rt->FillRectangle(bg, br_black);
        rt->FillRectangle(fg, br_green);
    }
    if (g_cfg.esp_text.load()) {
        wchar_t buf[48]; swprintf_s(buf, L"%d hp", (int)p.hp);
        draw_text(x + w + 5, y, buf, br_white);
    }
    if (g_cfg.esp_skeleton.load()) {
        Vec2 neck, pos;
        if (w2s(p.neck, c, g_sw, g_sh, neck) && w2s(p.pos, c, g_sw, g_sh, pos)) {
            line(head, neck, br_yellow); line(neck, pos, br_yellow);
        }
    }
}

static void draw_fov_circle() {
    if (!g_cfg.aim_on.load()) return;
    float r = g_cfg.aim_fov_px.load();
    float cx = g_sw / 2.0f, cy = g_sh / 2.0f;
    D2D1_ELLIPSE e = D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r);
    rt->DrawEllipse(e, br_white, 1.0f);
}

LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

static std::wstring dll_dir(HMODULE self) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    if (wchar_t* slash = wcsrchr(path, L'\\')) *(slash + 1) = 0;
    return path;
}

DWORD WINAPI r6_kit_main(LPVOID param) {
    HMODULE self = (HMODULE)param;

    // offsets.ini next to the DLL; fall back to the host exe's folder.
    off::load_ini((dll_dir(self) + L"offsets.ini").c_str());
    {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        if (wchar_t* slash = wcsrchr(exe, L'\\')) *(slash + 1) = 0;
        off::load_ini((std::wstring(exe) + L"offsets.ini").c_str());
    }

    if (!mem::init()) return 1;

    g_sw = GetSystemMetrics(SM_CXSCREEN);
    g_sh = GetSystemMetrics(SM_CYSCREEN);

    HINSTANCE hi = GetModuleHandleW(nullptr);
    WNDCLASSW wc{}; wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = L"r6ov";
    RegisterClassW(&wc);
    HWND hw = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"r6ov", L"", WS_POPUP, 0, 0, g_sw, g_sh, nullptr, nullptr, hi, nullptr);
    SetLayeredWindowAttributes(hw, RGB(0, 0, 0), 0, LWA_COLORKEY);
    ShowWindow(hw, SW_SHOW);
    init_d2d(hw);

    ui::create(hi);

    std::thread t_snap(snapshot_loop);
    std::thread t_aim(aim_loop);

    bool prev_ins = false;
    while (g_run.load()) {
        if (!ui::pump()) g_run.store(false);
        if (GetAsyncKeyState(VK_END) & 0x8000) g_run.store(false);
        bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (ins && !prev_ins) ui::toggle_visible();
        prev_ins = ins;

        std::vector<Player> ps; Camera c;
        AcquireSRWLockShared(&g_lock);
        ps = g_players_snap; c = g_cam_snap;
        ReleaseSRWLockShared(&g_lock);

        uint64_t gm = mem::game_manager();
        uint64_t camaddr = mem::camera_addr();

        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        draw_text(12, 10, L"r6_kit internal  |  INS menu  |  END unload", br_white);

        wchar_t dbg[256];
        swprintf_s(dbg, L"base=%016llX  gm=%016llX  cam=%016llX",
            (unsigned long long)mem::g_base, (unsigned long long)gm, (unsigned long long)camaddr);
        draw_text(12, 28, dbg, br_yellow);
        swprintf_s(dbg, L"fovx=%.4f fovy=%.4f  enemies=%zu  team=%d",
            c.fovx, c.fovy, ps.size(), mem::local_team());
        draw_text(12, 44, dbg, br_yellow);
        swprintf_s(dbg, L"aim: key=%s lock=%s dx=%+d dy=%+d sens=%.2f",
            g_cfg.dbg_key_down.load() ? L"DOWN" : L"up  ",
            g_cfg.dbg_locked.load() ? L"YES" : L"no ",
            g_cfg.dbg_dx.load(), g_cfg.dbg_dy.load(),
            g_cfg.aim_sens.load());
        draw_text(12, 60, dbg, br_yellow);

        draw_fov_circle();
        if (g_cfg.esp_on.load()) {
            for (auto& p : ps) draw_player(p, c);
        }
        rt->EndDraw();
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }

    t_snap.join();
    t_aim.join();
    DestroyWindow(hw);
    FreeLibraryAndExitThread(self, 0);
    return 0;
}
