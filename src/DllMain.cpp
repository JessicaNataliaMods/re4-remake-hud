#include <windows.h>
#include "Hooks.h"

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID /*lpReserved*/) {
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(hModule);
            Hooks::Start(hModule);
            break;
        case DLL_PROCESS_DETACH:
            Hooks::Stop();
            break;
    }
    return TRUE;
}
