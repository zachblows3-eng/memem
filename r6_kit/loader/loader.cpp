// language: C++17, file: loader.cpp, target: Windows 11 x64, MSVC
// r6_kit loader v1.3 — admin + SeDebugPrivilege + handle hijack fallback
#include <windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <thread>
#include <chrono>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ntdll.lib")

#define IDR_DLL 101

static const wchar_t* k_names[] = {
    L"RainbowSix.exe", L"RainbowSix_Vulkan.exe",
    L"RainbowSix_BE.exe", L"RainbowSix_DX11.exe",
};

// --- Nt types/exports we need that winternl doesn't declare -------------------
typedef struct _SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX {
    PVOID       Object;
    ULONG_PTR   UniqueProcessId;
    HANDLE      HandleValue;
    ACCESS_MASK GrantedAccess;
    USHORT      CreatorBackTraceIndex;
    USHORT      ObjectTypeIndex;
    ULONG       HandleAttributes;
    ULONG       Reserved;
} SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX;

typedef struct _SYSTEM_HANDLE_INFORMATION_EX {
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    SYSTEM_HANDLE_TABLE_ENTRY_INFO_EX Handles[1];
} SYSTEM_HANDLE_INFORMATION_EX;

#define SystemExtendedHandleInformation ((SYSTEM_INFORMATION_CLASS)64)

// --- helpers ------------------------------------------------------------------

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

static bool enable_debug_privilege() {
    HANDLE t;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return false;
    LUID luid;
    if (!LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &luid)) { CloseHandle(t); return false; }
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = AdjustTokenPrivileges(t, FALSE, &tp, 0, nullptr, nullptr) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(t);
    return ok;
}

// enumerate every open handle in the system, pull ones to R6's PID with
// sufficient access, duplicate into our process. bypasses BE's OpenProcess
// strip because we never call OpenProcess on R6 ourselves.
static HANDLE hijack_handle(DWORD target_pid) {
    ULONG need = 0x10000;
    std::vector<BYTE> buf;
    NTSTATUS st;
    for (int i = 0; i < 6; i++) {
        buf.resize(need);
        st = NtQuerySystemInformation(SystemExtendedHandleInformation, buf.data(), (ULONG)buf.size(), &need);
        if (st == 0) break;
        if (st == 0xC0000004 /* STATUS_INFO_LENGTH_MISMATCH */) { need *= 2; continue; }
        return nullptr;
    }
    if (st != 0) return nullptr;

    auto* info = reinterpret_cast<SYSTEM_HANDLE_INFORMATION_EX*>(buf.data());
    const ACCESS_MASK needed = PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_CREATE_THREAD;

    for (ULONG_PTR i = 0; i < info->NumberOfHandles; i++) {
        auto& h = info->Handles[i];
        if ((h.GrantedAccess & needed) != needed) continue;
        if ((DWORD)h.UniqueProcessId == GetCurrentProcessId()) continue;

        HANDLE src = OpenProcess(PROCESS_DUP_HANDLE, FALSE, (DWORD)h.UniqueProcessId);
        if (!src) continue;

        HANDLE dup = nullptr;
        BOOL ok = DuplicateHandle(src, h.HandleValue, GetCurrentProcess(),
                                  &dup, 0, FALSE, DUPLICATE_SAME_ACCESS);
        CloseHandle(src);
        if (!ok || !dup) continue;

        // verify it points at R6
        DWORD pid = GetProcessId(dup);
        if (pid == target_pid) return dup;
        CloseHandle(dup);
    }
    return nullptr;
}

static HANDLE open_r6(DWORD pid) {
    // first try: full rights, BE sees this and often strips
    HANDLE h = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
        PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) return h;

    // second try: PROCESS_ALL_ACCESS with debug privilege already enabled
    h = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (h) return h;

    // third try: hijack a handle a trusted process already holds
    return hijack_handle(pid);
}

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

static bool inject(HANDLE p, const std::wstring& dll) {
    size_t bytes = (dll.size() + 1) * sizeof(wchar_t);
    LPVOID remote = VirtualAllocEx(p, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) return false;
    if (!WriteProcessMemory(p, remote, dll.c_str(), bytes, nullptr)) {
        VirtualFreeEx(p, remote, 0, MEM_RELEASE); return false;
    }
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    LPTHREAD_START_ROUTINE ll = (LPTHREAD_START_ROUTINE)GetProcAddress(k, "LoadLibraryW");
    HANDLE t = CreateRemoteThread(p, nullptr, 0, ll, remote, 0, nullptr);
    if (!t) { VirtualFreeEx(p, remote, 0, MEM_RELEASE); return false; }
    WaitForSingleObject(t, 10000);
    DWORD ret = 0; GetExitCodeThread(t, &ret);
    CloseHandle(t);
    VirtualFreeEx(p, remote, 0, MEM_RELEASE);
    return ret != 0;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    enable_debug_privilege();

    DWORD pid = 0;
    for (int i = 0; i < 60; i++) {
        pid = find_r6();
        if (pid) break;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    if (!pid) {
        MessageBoxA(nullptr, "R6 not detected after 60s.\nlaunch Siege, then run r6_kit.exe.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    HANDLE h = open_r6(pid);
    if (!h) {
        MessageBoxA(nullptr,
            "could not acquire a usable handle to R6.\n\n"
            "BattlEye stripped direct access AND no cooperating process\n"
            "holds a VM_WRITE handle to R6 we could hijack.\n\n"
            "options:\n"
            "  - open Discord/OBS first, THEN r6_kit (they often hold one)\n"
            "  - fall back to the driver build (needs HVCI off)",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    std::wstring dll;
    if (!extract_dll(dll)) {
        MessageBoxA(nullptr, "failed to extract embedded DLL. check antivirus.",
            "r6_kit", MB_ICONERROR); CloseHandle(h); return 1;
    }
    copy_offsets_ini(dll);

    bool ok = inject(h, dll);
    CloseHandle(h);

    if (!ok) {
        MessageBoxA(nullptr,
            "handle acquired, but CreateRemoteThread/LoadLibraryW was blocked.\n"
            "BE's second-stage callback caught the thread creation.",
            "r6_kit", MB_ICONERROR);
        return 1;
    }

    MessageBoxA(nullptr,
        "r6_kit injected.\n\n"
        "control panel is open on your desktop.\n"
        "INS toggle menu, END unload.",
        "r6_kit", MB_ICONINFORMATION);
    return 0;
}
