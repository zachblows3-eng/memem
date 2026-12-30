// language: C++17, file: app.cpp, target: Windows 11 x64, MSVC
// r6_kit v1.0 — single-exe aim + ESP, usermode
#include "mem.h"
#include <windows.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <cmath>
#include <string>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

struct Cfg {
    int   aim_key    = VK_XBUTTON2;
    float fov_px     = 160.0f;
    float smooth     = 2.8f;
    int   bone       = off::BONE_HEAD;
    int   aim_sleep  = 3;
    int   esp_sleep  = 8;
};
static Cfg cfg;

static int g_sw, g_sh;
static std::atomic<bool> g_run{ true };
static std::atomic<Mat4> g_vm_snap;
static std::vector<Player> g_players_snap;
static SRWLOCK g_lock = SRWLOCK_INIT;

static void snapshot_loop() {
    while (g_run.load()) {
        Mat4 v = mem::view_matrix();
        auto ps = mem::players();
        AcquireSRWLockExclusive(&g_lock);
        g_vm_snap.store(v);
        g_players_snap = std::move(ps);
        ReleaseSRWLockExclusive(&g_lock);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

static int pick_target(const std::vector<Player>& ps, const Mat4& v) {
    int best = -1;
    float best_d = cfg.fov_px * cfg.fov_px;
    float cx = g_sw / 2.0f, cy = g_sh / 2.0f;
    for (size_t i = 0; i < ps.size(); i++) {
        Vec3 bp;
        switch (cfg.bone) {
            case off::BONE_HEAD:  bp = ps[i].head; break;
            case off::BONE_NECK:  bp = ps[i].neck; break;
            case off::BONE_CHEST: bp = ps[i].chest; break;
            default:              bp = ps[i].head;
        }
        Vec2 sp;
        if (!mem::world_to_screen(bp, v, g_sw, g_sh, sp)) continue;
        float dx = sp.x - cx, dy = sp.y - cy;
        float d = dx*dx + dy*dy;
        if (d < best_d) { best_d = d; best = (int)i; }
    }
    return best;
}

static void nudge(int dx, int dy) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    SendInput(1, &in, sizeof(in));
}

static void aim_loop() {
    float cx = g_sw / 2.0f, cy = g_sh / 2.0f;
    while (g_run.load()) {
        if (GetAsyncKeyState(cfg.aim_key) & 0x8000) {
            std::vector<Player> ps;
            Mat4 v;
            AcquireSRWLockShared(&g_lock);
            ps = g_players_snap;
            v = g_vm_snap.load();
            ReleaseSRWLockShared(&g_lock);

            int idx = pick_target(ps, v);
            if (idx >= 0) {
                Vec3 bp;
                switch (cfg.bone) {
                    case off::BONE_HEAD:  bp = ps[idx].head; break;
                    case off::BONE_NECK:  bp = ps[idx].neck; break;
                    case off::BONE_CHEST: bp = ps[idx].chest; break;
                    default:              bp = ps[idx].head;
                }
                Vec2 sp;
                if (mem::world_to_screen(bp, v, g_sw, g_sh, sp)) {
                    int mx = (int)std::round((sp.x - cx) / cfg.smooth);
                    int my = (int)std::round((sp.y - cy) / cfg.smooth);
                    if (mx || my) nudge(mx, my);
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(cfg.aim_sleep));
    }
}

static ID2D1Factory* d2d = nullptr;
static ID2D1HwndRenderTarget* rt = nullptr;
static ID2D1SolidColorBrush *br_red, *br_green, *br_black, *br_white;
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
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(&dwf));
    dwf->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"", &fmt);
}

static void draw_text(float x, float y, const std::wstring& s, ID2D1SolidColorBrush* b) {
    D2D1_RECT_F r{ x, y, x + 260, y + 20 };
    rt->DrawTextW(s.c_str(), (UINT32)s.size(), fmt, r, b);
}

static void draw_player(const Player& p, const Mat4& v) {
    Vec2 head, feet;
    if (!mem::world_to_screen(p.head, v, g_sw, g_sh, head)) return;
    if (!mem::world_to_screen(p.lfoot, v, g_sw, g_sh, feet)) return;
    float ht = feet.y - head.y;
    if (ht < 10) return;
    float w = ht * 0.5f;
    float x = head.x - w / 2;
    float y = head.y - ht * 0.12f;
    float total_h = ht * 1.15f;
    D2D1_RECT_F box{ x, y, x + w, y + total_h };
    rt->DrawRectangle(box, br_black, 3.0f);
    rt->DrawRectangle(box, br_red, 1.2f);

    float pct = p.hp_max > 0 ? p.hp / p.hp_max : 1.0f;
    if (pct < 0) pct = 0; if (pct > 1) pct = 1;
    D2D1_RECT_F bg{ x - 7, y, x - 2, y + total_h };
    D2D1_RECT_F fg{ x - 7, y + total_h * (1 - pct), x - 2, y + total_h };
    rt->FillRectangle(bg, br_black);
    rt->FillRectangle(fg, br_green);

    wchar_t buf[48];
    swprintf_s(buf, L"%d / %d", (int)p.hp, (int)p.hp_max);
    draw_text(x + w + 5, y, buf, br_white);
}

static void draw_status() {
    draw_text(12, 10, L"r6_kit  |  mouse5 aim  |  END quit", br_white);
}

LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

static bool is_admin() {
    BOOL is = FALSE;
    PSID grp = nullptr;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
            DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &grp)) {
        CheckTokenMembership(nullptr, grp, &is);
        FreeSid(grp);
    }
    return is == TRUE;
}

static void relaunch_elevated() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    SHELLEXECUTEINFOW se{ sizeof(se) };
    se.lpVerb = L"runas";
    se.lpFile = path;
    se.nShow  = SW_NORMAL;
    se.fMask  = SEE_MASK_NOCLOSEPROCESS;
    ShellExecuteExW(&se);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    AttachResult ar = AttachResult::NotFound;
    HWND found_dlg = nullptr;
    for (int tries = 0; tries < 60; tries++) {
        ar = mem::attach_any();
        if (ar == AttachResult::Ok) break;
        if (ar == AttachResult::AccessDenied) break;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    if (ar == AttachResult::AccessDenied) {
        if (!is_admin()) {
            int r = MessageBoxA(nullptr,
                "r6_kit needs admin to read R6's memory.\n\n"
                "click OK to relaunch as administrator.",
                "r6_kit", MB_OKCANCEL | MB_ICONWARNING);
            if (r == IDOK) { relaunch_elevated(); return 0; }
            return 1;
        }
        MessageBoxA(nullptr,
            "found R6 but can't open it. close any other cheat/overlay and retry.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }
    if (ar == AttachResult::ModuleFail) {
        MessageBoxA(nullptr,
            "attached but can't read R6's main module. try running as administrator.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }
    if (ar != AttachResult::Ok) {
        MessageBoxA(nullptr,
            "R6 not detected after 60s. make sure Siege is launched to the main menu.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    g_sw = GetSystemMetrics(SM_CXSCREEN);
    g_sh = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSW wc{}; wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = L"r6ov";
    RegisterClassW(&wc);
    HWND hw = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"r6ov", L"", WS_POPUP, 0, 0, g_sw, g_sh, nullptr, nullptr, hi, nullptr);
    SetLayeredWindowAttributes(hw, RGB(0, 0, 0), 0, LWA_COLORKEY);
    ShowWindow(hw, SW_SHOW);
    init_d2d(hw);

    std::thread t_snap(snapshot_loop);
    std::thread t_aim(aim_loop);

    MSG msg;
    while (g_run.load()) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) g_run.store(false);
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        if (GetAsyncKeyState(VK_END) & 0x8000) g_run.store(false);

        std::vector<Player> ps;
        Mat4 v;
        AcquireSRWLockShared(&g_lock);
        ps = g_players_snap;
        v = g_vm_snap.load();
        ReleaseSRWLockShared(&g_lock);

        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        for (auto& p : ps) draw_player(p, v);
        draw_status();
        rt->EndDraw();

        std::this_thread::sleep_for(std::chrono::milliseconds(cfg.esp_sleep));
    }

    t_snap.join();
    t_aim.join();
    mem::detach();
    return 0;
}
