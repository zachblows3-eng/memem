// language: C++17, file: loader.cpp, target: Windows 11 x64, MSVC
// r6_kit loader — extracts embedded r6_kit.dll and injects into RainbowSix.exe
#include <windows.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <string>
#include <thread>
#include <chrono>

#pragma comment(lib, "shell32.lib")

#define IDR_DLL 101

static const wchar_t* k_names[] = {
    L"RainbowSix.exe",
    L"RainbowSix_Vulkan.exe",
    L"RainbowSix_BE.exe",
    L"RainbowSix_DX11.exe",
};

static DWORD find_r6() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) do {
        for (auto n : k_names) if (!_wcsicmp(pe.szExeFile, n)) { pid = pe.th32ProcessID; goto d; }
    } while (Process32NextW(snap, &pe));
d:  CloseHandle(snap);
    return pid;
}

// pull the embedded DLL resource out to %TEMP%\r6_kit.dll
static bool extract_dll(std::wstring& out_path) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_DLL), RT_RCDATA);
    if (!res) return false;
    HGLOBAL g = LoadResource(nullptr, res);
    if (!g) return false;
    void* data = LockResource(g);
    DWORD size = SizeofResource(nullptr, res);
    if (!data || !size) return false;

    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    out_path = std::wstring(tmp) + L"r6_kit.dll";

    HANDLE f = CreateFileW(out_path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD w;
    bool ok = WriteFile(f, data, size, &w, nullptr) && w == size;
    CloseHandle(f);
    return ok;
}

// also copy offsets.ini next to the DLL so the DLL can find it
static void copy_offsets_ini(const std::wstring& dll_path) {
    wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
    if (wchar_t* s = wcsrchr(self, L'\\')) *(s + 1) = 0;
    std::wstring src = std::wstring(self) + L"offsets.ini";
    if (GetFileAttributesW(src.c_str()) == INVALID_FILE_ATTRIBUTES) return;

    std::wstring dst = dll_path;
    size_t slash = dst.find_last_of(L'\\');
    if (slash != std::wstring::npos) dst = dst.substr(0, slash + 1) + L"offsets.ini";
    CopyFileW(src.c_str(), dst.c_str(), FALSE);
}

static bool inject(DWORD pid, const std::wstring& dll) {
    HANDLE p = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
        PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return false;

    size_t bytes = (dll.size() + 1) * sizeof(wchar_t);
    LPVOID remote = VirtualAllocEx(p, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) { CloseHandle(p); return false; }

    if (!WriteProcessMemory(p, remote, dll.c_str(), bytes, nullptr)) {
        VirtualFreeEx(p, remote, 0, MEM_RELEASE); CloseHandle(p); return false;
    }

    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    LPTHREAD_START_ROUTINE ll = (LPTHREAD_START_ROUTINE)GetProcAddress(k, "LoadLibraryW");
    HANDLE t = CreateRemoteThread(p, nullptr, 0, ll, remote, 0, nullptr);
    if (!t) { VirtualFreeEx(p, remote, 0, MEM_RELEASE); CloseHandle(p); return false; }

    WaitForSingleObject(t, 10000);
    DWORD ret = 0; GetExitCodeThread(t, &ret);
    CloseHandle(t);
    VirtualFreeEx(p, remote, 0, MEM_RELEASE);
    CloseHandle(p);
    return ret != 0;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    DWORD pid = 0;
    for (int i = 0; i < 60; i++) {
        pid = find_r6();
        if (pid) break;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    if (!pid) {
        MessageBoxA(nullptr, "R6 not detected after 60s.\nlaunch Siege, then re-run r6_kit.exe.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    std::wstring dll;
    if (!extract_dll(dll)) {
        MessageBoxA(nullptr, "failed to extract embedded DLL. check antivirus.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }
    copy_offsets_ini(dll);

    if (!inject(pid, dll)) {
        MessageBoxA(nullptr,
            "injection failed.\n\n"
            "common causes:\n"
            "  - R6 blocked the handle (BattlEye active)\n"
            "  - antivirus ate the DLL\n"
            "  - need to run r6_kit.exe as administrator",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    MessageBoxA(nullptr,
        "r6_kit injected.\n\n"
        "the control panel is open on your desktop.\n"
        "INS to toggle menu, END to unload.",
        "r6_kit", MB_ICONINFORMATION);
    return 0;
}
