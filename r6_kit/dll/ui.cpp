#include "ui.h"
#include "cfg.h"
#include "offsets.h"
#include <commctrl.h>
#include <atomic>
#include <string>

#pragma comment(lib, "comctl32.lib")

#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

enum : int {
    ID_AIM = 1001, ID_ESP, ID_BOX, ID_HP, ID_TEXT, ID_SKEL,
    ID_BONE_HEAD, ID_BONE_NECK, ID_BONE_CHEST,
    ID_KEY_M5, ID_KEY_RMB, ID_KEY_SHIFT,
    ID_FOV_SLIDER, ID_SMOOTH_SLIDER, ID_SENS_SLIDER,
    ID_QUIT,
};

static HWND g_hwnd = nullptr;
static HWND g_fov_label = nullptr;
static HWND g_smooth_label = nullptr;
static HWND g_sens_label = nullptr;
static std::atomic<bool> g_quit{ false };
static bool g_visible = true;

static HWND mk_btn(HWND p, const wchar_t* t, int id, int x, int y, int w, int h, DWORD style) {
    return CreateWindowExW(0, L"BUTTON", t, WS_CHILD | WS_VISIBLE | style,
        x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
}
static HWND mk_label(HWND p, const wchar_t* t, int x, int y, int w, int h) {
    return CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE,
        x, y, w, h, p, nullptr, GetModuleHandleW(nullptr), nullptr);
}
static HWND mk_slider(HWND p, int id, int x, int y, int w, int h, int lo, int hi, int pos) {
    HWND s = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
        x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(s, TBM_SETRANGE, TRUE, MAKELONG(lo, hi));
    SendMessageW(s, TBM_SETPOS, TRUE, pos);
    return s;
}

static void set_bone_radios(int bone) {
    CheckRadioButton(g_hwnd, ID_BONE_HEAD, ID_BONE_CHEST,
        bone == BONE_HEAD ? ID_BONE_HEAD :
        bone == BONE_NECK ? ID_BONE_NECK : ID_BONE_CHEST);
}
static void set_key_radios(int key) {
    CheckRadioButton(g_hwnd, ID_KEY_M5, ID_KEY_SHIFT,
        key == VK_XBUTTON2 ? ID_KEY_M5 :
        key == VK_RBUTTON  ? ID_KEY_RMB : ID_KEY_SHIFT);
}

static void update_fov_label() {
    wchar_t buf[32];
    swprintf_s(buf, L"FOV: %d px", (int)g_cfg.aim_fov_px.load());
    SetWindowTextW(g_fov_label, buf);
}
static void update_smooth_label() {
    wchar_t buf[32];
    swprintf_s(buf, L"Smooth: %.1f", g_cfg.aim_smooth.load());
    SetWindowTextW(g_smooth_label, buf);
}
static void update_sens_label() {
    wchar_t buf[32];
    swprintf_s(buf, L"Aim sens x: %.2f", g_cfg.aim_sens.load());
    SetWindowTextW(g_sens_label, buf);
}

static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND: {
        int id = LOWORD(w);
        switch (id) {
        case ID_AIM:  g_cfg.aim_on.store(IsDlgButtonChecked(h, ID_AIM) != 0); break;
        case ID_ESP:  g_cfg.esp_on.store(IsDlgButtonChecked(h, ID_ESP) != 0); break;
        case ID_BOX:  g_cfg.esp_box.store(IsDlgButtonChecked(h, ID_BOX) != 0); break;
        case ID_HP:   g_cfg.esp_hp.store(IsDlgButtonChecked(h, ID_HP) != 0); break;
        case ID_TEXT: g_cfg.esp_text.store(IsDlgButtonChecked(h, ID_TEXT) != 0); break;
        case ID_SKEL: g_cfg.esp_skeleton.store(IsDlgButtonChecked(h, ID_SKEL) != 0); break;
        case ID_BONE_HEAD:  g_cfg.aim_bone.store(BONE_HEAD);  set_bone_radios(BONE_HEAD);  break;
        case ID_BONE_NECK:  g_cfg.aim_bone.store(BONE_NECK);  set_bone_radios(BONE_NECK);  break;
        case ID_BONE_CHEST: g_cfg.aim_bone.store(BONE_BODY);  set_bone_radios(BONE_BODY);  break;
        case ID_KEY_M5:    g_cfg.aim_key.store(VK_XBUTTON2); set_key_radios(VK_XBUTTON2); break;
        case ID_KEY_RMB:   g_cfg.aim_key.store(VK_RBUTTON);  set_key_radios(VK_RBUTTON);  break;
        case ID_KEY_SHIFT: g_cfg.aim_key.store(VK_LSHIFT);   set_key_radios(VK_LSHIFT);   break;
        case ID_QUIT:      g_quit.store(true); break;
        }
        return 0;
    }
    case WM_HSCROLL: {
        HWND slider = (HWND)l;
        int id = GetDlgCtrlID(slider);
        int pos = (int)SendMessageW(slider, TBM_GETPOS, 0, 0);
        if (id == ID_FOV_SLIDER) {
            g_cfg.aim_fov_px.store((float)pos);
            update_fov_label();
        } else if (id == ID_SMOOTH_SLIDER) {
            g_cfg.aim_smooth.store(pos / 10.0f);
            update_smooth_label();
        } else if (id == ID_SENS_SLIDER) {
            g_cfg.aim_sens.store(pos / 100.0f);
            update_sens_label();
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        g_visible = false;
        return 0;
    case WM_DESTROY:
        g_quit.store(true);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

namespace ui {

bool create(HINSTANCE hi) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSW wc{};
    wc.lpfnWndProc = wp;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"r6_kit_ui";
    RegisterClassW(&wc);

    g_hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        L"r6_kit_ui", L"r6_kit  —  INS to toggle",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        40, 40, 300, 540,
        nullptr, nullptr, hi, nullptr);
    if (!g_hwnd) return false;

    int y = 10;
    mk_label(g_hwnd, L"── features ──", 12, y, 260, 18); y += 22;
    mk_btn(g_hwnd, L"aimbot",     ID_AIM, 12, y, 130, 22, BS_AUTOCHECKBOX); CheckDlgButton(g_hwnd, ID_AIM, BST_CHECKED);
    mk_btn(g_hwnd, L"ESP",        ID_ESP, 150, y, 130, 22, BS_AUTOCHECKBOX); CheckDlgButton(g_hwnd, ID_ESP, BST_CHECKED);
    y += 30;

    mk_label(g_hwnd, L"── ESP options ──", 12, y, 260, 18); y += 22;
    mk_btn(g_hwnd, L"box",        ID_BOX,  12, y, 80, 22, BS_AUTOCHECKBOX); CheckDlgButton(g_hwnd, ID_BOX, BST_CHECKED);
    mk_btn(g_hwnd, L"HP bar",     ID_HP,   100, y, 80, 22, BS_AUTOCHECKBOX); CheckDlgButton(g_hwnd, ID_HP, BST_CHECKED);
    mk_btn(g_hwnd, L"text",       ID_TEXT, 188, y, 80, 22, BS_AUTOCHECKBOX); CheckDlgButton(g_hwnd, ID_TEXT, BST_CHECKED);
    y += 26;
    mk_btn(g_hwnd, L"skeleton",   ID_SKEL, 12, y, 120, 22, BS_AUTOCHECKBOX);
    y += 30;

    mk_label(g_hwnd, L"── aim bone ──", 12, y, 260, 18); y += 22;
    mk_btn(g_hwnd, L"head",   ID_BONE_HEAD,  12,  y, 80, 22, BS_AUTORADIOBUTTON | WS_GROUP);
    mk_btn(g_hwnd, L"neck",   ID_BONE_NECK,  100, y, 80, 22, BS_AUTORADIOBUTTON);
    mk_btn(g_hwnd, L"body",   ID_BONE_CHEST, 188, y, 80, 22, BS_AUTORADIOBUTTON);
    set_bone_radios(BONE_HEAD);
    y += 30;

    mk_label(g_hwnd, L"── aim key ──", 12, y, 260, 18); y += 22;
    mk_btn(g_hwnd, L"mouse5",  ID_KEY_M5,    12,  y, 80, 22, BS_AUTORADIOBUTTON | WS_GROUP);
    mk_btn(g_hwnd, L"RMB/ADS", ID_KEY_RMB,   100, y, 80, 22, BS_AUTORADIOBUTTON);
    mk_btn(g_hwnd, L"L-Shift", ID_KEY_SHIFT, 188, y, 80, 22, BS_AUTORADIOBUTTON);
    set_key_radios(VK_XBUTTON2);
    y += 30;

    g_fov_label = mk_label(g_hwnd, L"", 12, y, 260, 18); y += 20;
    mk_slider(g_hwnd, ID_FOV_SLIDER, 12, y, 260, 24, 20, 600, (int)g_cfg.aim_fov_px.load());
    update_fov_label();
    y += 30;

    g_smooth_label = mk_label(g_hwnd, L"", 12, y, 260, 18); y += 20;
    mk_slider(g_hwnd, ID_SMOOTH_SLIDER, 12, y, 260, 24, 10, 100, (int)(g_cfg.aim_smooth.load() * 10));
    update_smooth_label();
    y += 30;

    g_sens_label = mk_label(g_hwnd, L"", 12, y, 260, 18); y += 20;
    mk_slider(g_hwnd, ID_SENS_SLIDER, 12, y, 260, 24, 10, 500, (int)(g_cfg.aim_sens.load() * 100));
    update_sens_label();
    y += 36;

    mk_btn(g_hwnd, L"quit  (END)", ID_QUIT, 12, y, 260, 28, BS_PUSHBUTTON);

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    return true;
}

void toggle_visible() {
    g_visible = !g_visible;
    ShowWindow(g_hwnd, g_visible ? SW_SHOW : SW_HIDE);
}

bool pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return !g_quit.load();
}

}
