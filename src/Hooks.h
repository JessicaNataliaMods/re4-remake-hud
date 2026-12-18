#pragma once
#include <windows.h>

namespace Hooks {
    void Start(HMODULE hModule);
    void Stop();
}
