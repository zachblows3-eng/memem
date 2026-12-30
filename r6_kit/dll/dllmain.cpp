#include <windows.h>

DWORD WINAPI r6_kit_main(LPVOID);

BOOL WINAPI DllMain(HMODULE hMod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hMod);
        HANDLE t = CreateThread(nullptr, 0, r6_kit_main, hMod, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
