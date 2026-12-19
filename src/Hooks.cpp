#include "Hooks.h"
#include "GtaSA.h"
#include "Config.h"
#include "Renderer.h"
#include <d3d9.h>
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <atomic>
#include <fstream>
#include <cstdio>
#include <cstdarg>

namespace {
    using EndSceneFn   = HRESULT(WINAPI*)(IDirect3DDevice9*);
    using ResetFn      = HRESULT(WINAPI*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
    using VoidFn       = void(__cdecl*)();
    using PrintStrFn   = void(__cdecl*)(float, float, const char*);
    using LookBehindFn = bool(__thiscall*)(void*);
    using LookBehindFastFn = bool(__fastcall*)(void*, void*);

    ModConfig          g_cfg;
    Renderer           g_renderer;
    HudState           g_state;

    // Chained hook originals
    VoidFn                  g_origHudDraw        = nullptr;
    GtaSA::CallHookRecord   g_recHudDraw{};

    VoidFn                  g_origDrawPlayerInfo = nullptr;
    GtaSA::CallHookRecord   g_recDrawPlayerInfo{};

    VoidFn                  g_origDrawWanted     = nullptr;
    GtaSA::CallHookRecord   g_recDrawWanted{};

    constexpr int           MAX_LOOK_HOOKS       = 8;
    LookBehindFn            g_origLookBehind[MAX_LOOK_HOOKS] = {};
    GtaSA::CallHookRecord   g_recLookBehind[MAX_LOOK_HOOKS]  = {};
    int                     g_numLookHooks       = 0;

    template <int Idx>
    bool __fastcall HookedLookBehindPed(void* pad, void* /*edx*/) {
        if (g_cfg.enableMouseWheel && g_state.crossAlpha > 0.05f) {
            return false;
        }
        return g_origLookBehind[Idx] ? g_origLookBehind[Idx](pad) : false;
    }

    LookBehindFastFn GetLookHookTrampoline(int idx) {
        switch (idx) {
            case 0: return &HookedLookBehindPed<0>;
            case 1: return &HookedLookBehindPed<1>;
            case 2: return &HookedLookBehindPed<2>;
            case 3: return &HookedLookBehindPed<3>;
            case 4: return &HookedLookBehindPed<4>;
            case 5: return &HookedLookBehindPed<5>;
            case 6: return &HookedLookBehindPed<6>;
            case 7: return &HookedLookBehindPed<7>;
            default: return nullptr;
        }
    }

    void InterceptLookBehindInRange(uintptr_t startAddr, size_t len) {
        for (size_t i = 0; i + 5 <= len && g_numLookHooks < MAX_LOOK_HOOKS; ++i) {
            uint8_t* p = reinterpret_cast<uint8_t*>(startAddr + i);
            if (p[0] != 0xE8) continue;
            int32_t rel = *reinterpret_cast<int32_t*>(p + 1);
            uintptr_t target = (startAddr + i + 5) + static_cast<intptr_t>(rel);
            if (target == GtaSA::ADDR_PAD_LOOK_BEHIND_PED) {
                int slot = g_numLookHooks;
                auto tramp = reinterpret_cast<LookBehindFn>(GetLookHookTrampoline(slot));
                if (GtaSA::InterceptCall(&g_origLookBehind[slot], tramp, startAddr + i, g_recLookBehind[slot])) {
                    ++g_numLookHooks;
                }
            }
        }
    }

    constexpr int           MAX_TEXT_HOOKS       = 4;
    PrintStrFn              g_origPrintText[MAX_TEXT_HOOKS] = {};
    GtaSA::CallHookRecord   g_recPrintText[MAX_TEXT_HOOKS]  = {};
    int                     g_numTextHooks       = 0;

    template <int Idx>
    void __cdecl HookedPrintTextSlot(float x, float y, const char* text) {
        if (g_cfg.moveZoneTextUp) {
            float scale = (static_cast<float>(GtaSA::GetScreenHeight()) / 1080.0f) * g_cfg.hudScale;
            y -= g_cfg.zoneTextShiftY * scale;
        }
        if (g_origPrintText[Idx]) {
            g_origPrintText[Idx](x, y, text);
        }
    }

    PrintStrFn GetTextHookTrampoline(int idx) {
        switch (idx) {
            case 0: return &HookedPrintTextSlot<0>;
            case 1: return &HookedPrintTextSlot<1>;
            case 2: return &HookedPrintTextSlot<2>;
            case 3: return &HookedPrintTextSlot<3>;
            default: return nullptr;
        }
    }

    void InterceptFontPrintsInRange(uintptr_t funcStart, size_t funcLen) {
        for (size_t i = 0; i + 5 <= funcLen && g_numTextHooks < MAX_TEXT_HOOKS; ++i) {
            uint8_t* p = reinterpret_cast<uint8_t*>(funcStart + i);
            if (p[0] != 0xE8) continue;
            int32_t rel = *reinterpret_cast<int32_t*>(p + 1);
            uintptr_t target = (funcStart + i + 5) + static_cast<intptr_t>(rel);
            if (target == GtaSA::ADDR_FONT_PRINT_STR || target == GtaSA::ADDR_FONT_PRINT_STR_BOT) {
                int slot = g_numTextHooks;
                if (GtaSA::InterceptCall(&g_origPrintText[slot], GetTextHookTrampoline(slot), funcStart + i, g_recPrintText[slot])) {
                    ++g_numTextHooks;
                }
            }
        }
    }

    IDirect3DDevice9*  g_device       = nullptr;
    void**             g_vtable       = nullptr;
    ResetFn            g_origReset    = nullptr;

    std::atomic<bool>  g_running{ false };
    std::atomic<bool>  g_hooksInstalled{ false };
    HANDLE             g_initThread = nullptr;

    bool               g_rendererInit     = false;
    bool               g_loggedEndScene   = false;
    bool               g_loggedRender     = false;
    uint32_t           g_hudCallCount     = 0;
    uint32_t           g_renderCallCount  = 0;
    float              g_heartbeatTimer   = 0.0f;
    std::wstring       g_logPath;

    void WriteLog(const char* fmt, ...) {
        if (!g_cfg.enableLog || g_logPath.empty()) return;
        std::ofstream f(g_logPath, std::ios::app);
        if (!f.is_open()) return;
        char buf[512];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        f << buf << "\n";
    }
    bool               g_slowMoActive     = false;
    bool               g_wasOnFoot        = false;
    uint8_t            g_lastGtaSlot      = 255;
    float              g_crossTimer       = 0.0f;
    float              g_switchInputGrace = 0.0f;
    bool               g_prevKeyState[12] = {}; // 1..8 (Page 1), 9, 0, -, = (Page 2)
    bool               g_prevMButton      = false;
    bool               g_prevQEState[2]   = {};
    HudSlotInfo        g_page1Cache[8]    = {};
    HudSlotInfo        g_page2Cache[8]    = {};
    LARGE_INTEGER      g_freq{};
    LARGE_INTEGER      g_lastTime{};

    void __cdecl HookedDrawPlayerInfo() {
        if (!g_cfg.hideVanillaHUD && g_origDrawPlayerInfo) {
            g_origDrawPlayerInfo();
        }
    }

    void __cdecl HookedDrawWanted() {
        if (!g_cfg.showWantedStars && g_origDrawWanted) {
            g_origDrawWanted();
        }
    }

    uintptr_t FindCallSite(uintptr_t funcStart, size_t funcLen, uintptr_t expectedTarget) {
        for (size_t i = 0; i + 5 <= funcLen; ++i) {
            uint8_t* p = reinterpret_cast<uint8_t*>(funcStart + i);
            if (p[0] != 0xE8) continue;
            int32_t rel = *reinterpret_cast<int32_t*>(p + 1);
            uintptr_t target = (funcStart + i + 5) + static_cast<intptr_t>(rel);
            if (target == expectedTarget) {
                return funcStart + i;
            }
        }
        return 0;
    }

    bool PatchVtableSlot(void** vtable, int index, void* newFn, void** outOrig) {
        DWORD oldProtect = 0;
        if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect)) {
            return false;
        }
        if (outOrig) *outOrig = vtable[index];
        vtable[index] = newFn;
        VirtualProtect(&vtable[index], sizeof(void*), oldProtect, &oldProtect);
        return true;
    }

    bool IsSlotPopulated(uintptr_t ped, int gtaSlot) {
        if (gtaSlot == 0) return true;
        const auto& w = GtaSA::GetWeaponSlot(ped, gtaSlot);
        if (w.m_nType == 0) return false;
        return GtaSA::IsMeleeOrUnarmed(w.m_nType, gtaSlot) || w.m_nTotalAmmo > 0;
    }

    void PopulateWheelSlots(uintptr_t ped, uint8_t curSlot) {
        HudSlotInfo page1[8] = {};
        HudSlotInfo page2[8] = {};
        bool slotUsed[13] = {};

        // 1. Primary 8 slots on Page 1 from config (default GTA slots 1..8)
        for (int i = 0; i < 8; ++i) {
            int mappedGtaSlot = g_cfg.quickSlotToGtaSlot[i];
            bool valid = IsSlotPopulated(ped, mappedGtaSlot) && (mappedGtaSlot != 0);
            const auto& w = GtaSA::GetWeaponSlot(ped, mappedGtaSlot);

            page1[i].gtaSlot    = mappedGtaSlot;
            page1[i].weaponId   = valid ? w.m_nType : 0;
            page1[i].ammoInClip = valid ? w.m_nAmmoInClip : 0;
            page1[i].totalAmmo  = valid ? w.m_nTotalAmmo : 0;
            page1[i].hasWeapon  = valid;
            page1[i].isSelected = (curSlot == mappedGtaSlot && valid);
            if (valid && mappedGtaSlot >= 0 && mappedGtaSlot <= 12) {
                slotUsed[mappedGtaSlot] = true;
            }
        }

        // If Slot 1 is empty and player is unarmed (slot 0), show Fist in Slot 1
        if (!page1[0].hasWeapon && curSlot == 0) {
            page1[0].gtaSlot    = 0;
            page1[0].weaponId   = GtaSA::WEAPON_UNARMED;
            page1[0].hasWeapon  = true;
            page1[0].isSelected = true;
            slotUsed[0] = true;
        }

        // 2. Gather extra GTA SA weapon slots (9=Spray/Camera, 10=Gifts, 11=Parachute/Goggles,
        // 12=Detonator, and 0=Fist when active while Slot 1 already holds a melee weapon)
        int page2Count = 0;
        const int extraCandidates[] = { 9, 10, 11, 12, 0 };
        for (int extra : extraCandidates) {
            if (slotUsed[extra]) continue;
            if (extra == 0 || extra == 12) {
                // Only show Fist (0) or Detonator (12) on Page 2 when actively held
                if (curSlot != extra) continue;
                if (extra == 12 && !IsSlotPopulated(ped, 12)) continue;
            } else {
                if (!IsSlotPopulated(ped, extra)) continue;
            }

            // Place into an empty slot on Page 1 first if available
            int freeIdx = -1;
            for (int i = 0; i < 8; ++i) {
                if (!page1[i].hasWeapon) {
                    freeIdx = i;
                    break;
                }
            }

            const auto& w = GtaSA::GetWeaponSlot(ped, extra);
            if (freeIdx >= 0) {
                page1[freeIdx].gtaSlot    = extra;
                page1[freeIdx].weaponId   = (extra == 0) ? GtaSA::WEAPON_UNARMED : w.m_nType;
                page1[freeIdx].ammoInClip = w.m_nAmmoInClip;
                page1[freeIdx].totalAmmo  = w.m_nTotalAmmo;
                page1[freeIdx].hasWeapon  = true;
                page1[freeIdx].isSelected = (curSlot == extra);
                slotUsed[extra] = true;
            } else if (page2Count < 8) {
                page2[page2Count].gtaSlot    = extra;
                page2[page2Count].weaponId   = (extra == 0) ? GtaSA::WEAPON_UNARMED : w.m_nType;
                page2[page2Count].ammoInClip = w.m_nAmmoInClip;
                page2[page2Count].totalAmmo  = w.m_nTotalAmmo;
                page2[page2Count].hasWeapon  = true;
                page2[page2Count].isSelected = (curSlot == extra);
                slotUsed[extra] = true;
                ++page2Count;
            }
        }

        // 3. Determine active page automatically from current scrolled weapon!
        bool onPage2 = false;
        for (int i = 0; i < page2Count; ++i) {
            if (page2[i].isSelected) {
                onPage2 = true;
                break;
            }
        }

        g_state.totalPages  = (page2Count > 0) ? 2 : 1;
        g_state.currentPage = (onPage2 && page2Count > 0) ? 1 : 0;

        for (int i = 0; i < 8; ++i) {
            g_page1Cache[i] = page1[i];
            g_page2Cache[i] = page2[i];
        }

        const HudSlotInfo* activePage = (g_state.currentPage == 1) ? page2 : page1;
        for (int i = 0; i < 8; ++i) {
            g_state.slots[i] = activePage[i];
        }

        // Track which cross arm is active (0=top, 1=left, 2=bottom, 3=right)
        g_state.selectedArm = -1;
        for (int i = 0; i < 8; ++i) {
            if (g_state.slots[i].isSelected) {
                g_state.selectedArm = i % 4;
                break;
            }
        }
    }

    inline float SanitizeFloat(float v, float fallback, float minV, float maxV) {
        if (!std::isfinite(v)) return fallback;
        return (std::max)(minV, (std::min)(maxV, v));
    }

    void UpdateLogic(float dt) {
        if (!std::isfinite(dt) || dt < 0.0001f || dt > 0.1f) dt = 0.016f;
        g_state.timeSec = std::isfinite(g_state.timeSec) ? (g_state.timeSec + dt) : 0.0f;

        uintptr_t ped = GtaSA::GetPlayerPed();
        if (!ped || GtaSA::IsMenuActive() || GtaSA::IsCutsceneActive()) {
            if (g_slowMoActive) {
                GtaSA::SetTimeScale(1.0f);
                g_slowMoActive = false;
            }
            return;
        }

        // Health & Armor smooth interpolation (with NaN/Inf safeguards)
        float hp    = SanitizeFloat(GtaSA::GetPlayerHealth(ped), 100.0f, 0.0f, 10000.0f);
        float maxHp = SanitizeFloat(GtaSA::GetPlayerMaxHealth(ped), 100.0f, 1.0f, 10000.0f);
        float arm   = SanitizeFloat(GtaSA::GetPlayerArmour(ped), 0.0f, 0.0f, 1000.0f);

        g_state.healthRatio   = SanitizeFloat(hp / maxHp, 1.0f, 0.0f, 1.0f);
        g_state.armourRatio   = SanitizeFloat(arm / 100.0f, 0.0f, 0.0f, 1.0f);
        g_state.displayHealth = SanitizeFloat(g_state.displayHealth, g_state.healthRatio, 0.0f, 1.0f);
        g_state.displayArmour = SanitizeFloat(g_state.displayArmour, g_state.armourRatio, 0.0f, 1.0f);
        g_state.damageTrail   = SanitizeFloat(g_state.damageTrail, g_state.displayHealth, 0.0f, 1.0f);
        g_state.crossAlpha    = SanitizeFloat(g_state.crossAlpha, 0.0f, 0.0f, 1.0f);
        g_state.wantedAlpha   = SanitizeFloat(g_state.wantedAlpha, 0.0f, 0.0f, 1.0f);
        g_crossTimer          = SanitizeFloat(g_crossTimer, 0.0f, 0.0f, 30.0f);
        g_switchInputGrace    = SanitizeFloat(g_switchInputGrace, 0.0f, 0.0f, 2.0f);

        float hpLerp = (std::min)(1.0f, dt * 10.0f);
        g_state.displayHealth += (g_state.healthRatio - g_state.displayHealth) * hpLerp;
        g_state.displayArmour += (g_state.armourRatio - g_state.displayArmour) * hpLerp;

        if (g_state.damageTrail < g_state.displayHealth) {
            g_state.damageTrail = g_state.displayHealth;
        } else {
            float trailLerp = (std::min)(1.0f, dt * 2.2f);
            g_state.damageTrail += (g_state.displayHealth - g_state.damageTrail) * trailLerp;
        }

        bool onFoot = !GtaSA::IsPlayerInVehicle(ped) && hp > 0.0f;
        uint8_t curSlot = GtaSA::GetActiveWeaponSlot(ped);

        if (g_cfg.enableWeaponCross) {
            PopulateWheelSlots(ped, curSlot);

            // Hold key (default TAB) keeps cross visible
            bool holdDown = (GetAsyncKeyState(g_cfg.crossHoldKey) & 0x8000) != 0;
            if (holdDown) {
                g_crossTimer = (std::max)(g_crossTimer, 0.25f);
                if (g_cfg.slowMoWhenHeld && onFoot) {
                    GtaSA::SetTimeScale(g_cfg.slowMoScale);
                    g_slowMoActive = true;
                }
            } else if (g_slowMoActive) {
                GtaSA::SetTimeScale(1.0f);
                g_slowMoActive = false;
            }

            // Direct quick-select keys (1-8 -> Page 1, 9/0/-/= -> Page 2)
            if (g_cfg.enableNumberKeys && onFoot) {
                const int vkeys[12] = { '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', VK_OEM_MINUS, VK_OEM_PLUS };
                for (int i = 0; i < 12; ++i) {
                    bool down = (GetAsyncKeyState(vkeys[i]) & 0x8000) != 0;
                    if (down && !g_prevKeyState[i]) {
                        if (i < 8) {
                            if (g_page1Cache[i].hasWeapon) {
                                GtaSA::SetCurrentWeaponSlot(ped, g_page1Cache[i].gtaSlot);
                            } else if (i == 0) {
                                GtaSA::SetCurrentWeaponSlot(ped, 0);
                            }
                            g_crossTimer = g_cfg.crossDisplaySeconds;
                            g_switchInputGrace = 0.25f;
                        } else {
                            int p2Idx = i - 8;
                            if (g_page2Cache[p2Idx].hasWeapon) {
                                GtaSA::SetCurrentWeaponSlot(ped, g_page2Cache[p2Idx].gtaSlot);
                                g_crossTimer = g_cfg.crossDisplaySeconds;
                                g_switchInputGrace = 0.25f;
                            }
                        }
                    }
                    g_prevKeyState[i] = down;
                }
            }

            // Middle click swaps inner/outer slot on the active arm while the cross is open
            if (g_cfg.enableMouseWheel && onFoot && g_state.crossAlpha > 0.15f) {
                bool mbDown = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
                if (mbDown && !g_prevMButton) {
                    for (int i = 0; i < 8; ++i) {
                        if (g_state.slots[i].isSelected) {
                            int paired = (i < 4) ? (i + 4) : (i - 4);
                            if (g_state.slots[paired].hasWeapon) {
                                GtaSA::SetCurrentWeaponSlot(ped, g_state.slots[paired].gtaSlot);
                                g_switchInputGrace = 0.25f;
                            }
                            g_crossTimer = g_cfg.crossDisplaySeconds;
                            break;
                        }
                    }
                }
                g_prevMButton = mbDown;
            } else {
                g_prevMButton = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0;
            }

            if (g_switchInputGrace > 0.0f) {
                g_switchInputGrace -= dt;
                if (g_switchInputGrace < 0.0f) g_switchInputGrace = 0.0f;
            }

            // Track Q / E native GTA SA weapon-cycle keys (only while on foot)
            if (onFoot) {
                bool qDown = (GetAsyncKeyState('Q') & 0x8000) != 0;
                bool eDown = (GetAsyncKeyState('E') & 0x8000) != 0;
                if ((qDown && !g_prevQEState[0]) || (eDown && !g_prevQEState[1])) {
                    g_switchInputGrace = 0.25f;
                }
                g_prevQEState[0] = qDown;
                g_prevQEState[1] = eDown;
            } else {
                g_prevQEState[0] = false;
                g_prevQEState[1] = false;
            }

            // DirectInput mouse wheel state
            bool diWheel = (*reinterpret_cast<uint8_t*>(GtaSA::ADDR_MOUSE_WHEEL_UP) != 0) ||
                           (*reinterpret_cast<uint8_t*>(GtaSA::ADDR_MOUSE_WHEEL_DOWN) != 0);
            if (g_cfg.enableMouseWheel && diWheel && onFoot) {
                g_switchInputGrace = 0.25f;
                g_crossTimer = g_cfg.crossDisplaySeconds;
            }

            // Detect real weapon slot changes (works with mouse wheel, Q/E, and GInputSA gamepad)
            // while ignoring automatic holstering during falls (!standing) or vehicle enter/exit (!g_wasOnFoot)
            curSlot = GtaSA::GetActiveWeaponSlot(ped);
            bool standing = GtaSA::IsPlayerStanding(ped);
            if (g_lastGtaSlot != 255 && curSlot != g_lastGtaSlot && onFoot && g_wasOnFoot) {
                if (standing || g_switchInputGrace > 0.0f) {
                    g_crossTimer = g_cfg.crossDisplaySeconds;
                }
            }
            g_lastGtaSlot = curSlot;
            g_wasOnFoot   = onFoot;

            // Cross fade animation
            if (g_crossTimer > 0.0f && !holdDown) {
                g_crossTimer -= dt;
                if (g_crossTimer < 0.0f) g_crossTimer = 0.0f;
            }

            float targetAlpha = (holdDown || g_crossTimer > 0.0f) ? 1.0f : 0.0f;
            float fadeSpeed   = (targetAlpha > g_state.crossAlpha) ? 12.0f : 4.5f;
            g_state.crossAlpha += (targetAlpha - g_state.crossAlpha) * (std::min)(1.0f, dt * fadeSpeed);
            if (g_state.crossAlpha < 0.005f && targetAlpha == 0.0f) g_state.crossAlpha = 0.0f;
        } else {
            g_state.crossAlpha = 0.0f;
            g_crossTimer = 0.0f;
        }

        g_state.healthHudAlpha = 1.0f;

        // Wanted level & smooth fade animation
        int wanted = GtaSA::GetPlayerWantedLevel();
        g_state.wantedLevel = wanted;
        float targetWantedAlpha = (g_cfg.showWantedStars && wanted > 0) ? 1.0f : 0.0f;
        float wantedFadeSpeed   = (targetWantedAlpha > g_state.wantedAlpha) ? 8.0f : 3.5f;
        g_state.wantedAlpha += (targetWantedAlpha - g_state.wantedAlpha) * (std::min)(1.0f, dt * wantedFadeSpeed);
        if (g_state.wantedAlpha < 0.005f && targetWantedAlpha == 0.0f) g_state.wantedAlpha = 0.0f;

        // Populate active weapon info
        const auto& activeW = GtaSA::GetWeaponSlot(ped, curSlot);
        g_state.activeWeaponId = activeW.m_nType;
        g_state.activeGtaSlot  = curSlot;
        g_state.activeClip     = activeW.m_nAmmoInClip;
        g_state.activeTotal    = activeW.m_nTotalAmmo;
        g_state.activeState    = activeW.m_nState;
    }

    void __cdecl HookedHudDraw() {
        if (g_origHudDraw) {
            g_origHudDraw();
        }
        if (!g_running.load()) return;

        IDirect3DDevice9* device = GtaSA::GetD3D9Device();
        if (!device) return;

        if (!g_rendererInit || device != g_device) {
            if (g_rendererInit && device != g_device) {
                g_renderer.Shutdown();
            }
            g_device = device;
            std::wstring iconsDir = g_cfg.asiDirectory + L"\\RE4R_HUD\\icons";
            g_renderer.Initialize(device, iconsDir, g_cfg);
            QueryPerformanceFrequency(&g_freq);
            QueryPerformanceCounter(&g_lastTime);
            g_rendererInit = true;
        }

        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        float dt = (g_freq.QuadPart > 0)
            ? static_cast<float>(now.QuadPart - g_lastTime.QuadPart) / static_cast<float>(g_freq.QuadPart)
            : 0.016f;
        g_lastTime = now;
        if (dt < 0.0001f) dt = 0.0001f;
        if (dt > 0.1f)    dt = 0.1f;

        UpdateLogic(dt);
        ++g_hudCallCount;
        g_heartbeatTimer += dt;

        if (!g_loggedEndScene) {
            g_loggedEndScene = true;
            D3DVIEWPORT9 vp{};
            HRESULT hrVp = device->GetViewport(&vp);
            WriteLog("HudDraw first call: hrVp=0x%08X viewport=%ux%u", static_cast<unsigned>(hrVp), vp.Width, vp.Height);
        }

        uintptr_t ped = GtaSA::GetPlayerPed();
        bool menu = GtaSA::IsMenuActive();
        bool cut  = GtaSA::IsCutsceneActive();

        if (ped && !menu && !cut) {
            D3DVIEWPORT9 vp{};
            HRESULT hrVp = device->GetViewport(&vp);
            int drawW = (SUCCEEDED(hrVp) && vp.Width >= 320)  ? static_cast<int>(vp.Width)  : GtaSA::GetScreenWidth();
            int drawH = (SUCCEEDED(hrVp) && vp.Height >= 200) ? static_cast<int>(vp.Height) : GtaSA::GetScreenHeight();
            if (!g_loggedRender) {
                g_loggedRender = true;
                WriteLog("Render first frame: ped=0x%08X viewport=%dx%d", static_cast<unsigned>(ped), drawW, drawH);
            }
            ++g_renderCallCount;
            g_renderer.Render(device, drawW, drawH, g_cfg, g_state);
        }
    }

    HRESULT WINAPI HookedReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pp) {
        WriteLog("Reset called: device=0x%p", device);
        g_renderer.OnLostDevice();
        g_rendererInit = false;
        HRESULT hr = g_origReset(device, pp);
        WriteLog("Reset returned: hr=0x%08X", static_cast<unsigned>(hr));
        if (SUCCEEDED(hr)) {
            g_renderer.OnResetDevice(device);
        }
        return hr;
    }

    DWORD WINAPI InitThreadProc(LPVOID param) {
        HMODULE hMod = reinterpret_cast<HMODULE>(param);

        wchar_t pathBuf[MAX_PATH] = {};
        GetModuleFileNameW(hMod, pathBuf, MAX_PATH);
        std::wstring fullPath(pathBuf);
        size_t slash = fullPath.find_last_of(L"\\/");
        std::wstring dir = (slash != std::wstring::npos) ? fullPath.substr(0, slash) : L".";

        g_cfg.Load(dir);

        if (g_cfg.enableLog) {
            g_logPath = dir + L"\\RE4R_HUD.log";
            std::ofstream clearLog(g_logPath, std::ios::trunc);
            clearLog.close();
            WriteLog("RE4R_HUD initialized (HideVanillaHUD=%d, MoveZoneTextUp=%d, ShowWanted=%d)",
                g_cfg.hideVanillaHUD ? 1 : 0, g_cfg.moveZoneTextUp ? 1 : 0, g_cfg.showWantedStars ? 1 : 0);
        }

        IDirect3DDevice9* dev = nullptr;
        while (g_running.load()) {
            dev = GtaSA::GetD3D9Device();
            if (dev != nullptr) {
                D3DDEVICE_CREATION_PARAMETERS cp{};
                if (SUCCEEDED(dev->GetCreationParameters(&cp)) && cp.hFocusWindow) {
                    break;
                }
            }
            Sleep(50);
        }

        if (!g_running.load() || !dev) {
            WriteLog("Init aborted before D3D9 device was ready.");
            return 0;
        }

        g_device = dev;
        g_vtable = *reinterpret_cast<void***>(dev);
        WriteLog("D3D9 device=0x%p vtable=0x%p", dev, g_vtable);

        // Install chained hooks
        {
            bool okHud = GtaSA::InterceptCall(&g_origHudDraw, &HookedHudDraw, GtaSA::ADDR_HUD_CALL_DRAW, g_recHudDraw);
            WriteLog("Hook CHud::Draw (0x53E4FF): %s (orig=0x%p)", okHud ? "OK" : "FAILED", g_origHudDraw);
        }
        if (g_cfg.hideVanillaHUD) {
            bool ok = GtaSA::InterceptCall(&g_origDrawPlayerInfo, &HookedDrawPlayerInfo, GtaSA::ADDR_HUD_CALL_PINFO, g_recDrawPlayerInfo);
            WriteLog("Hook DrawPlayerInfo: %s (orig=0x%p)", ok ? "OK" : "FAILED", g_origDrawPlayerInfo);
        }
        if (g_cfg.showWantedStars) {
            uintptr_t wantedCall = FindCallSite(GtaSA::ADDR_HUD_DRAW, 0x260, GtaSA::ADDR_HUD_DRAW_WANTED);
            bool ok = wantedCall && GtaSA::InterceptCall(&g_origDrawWanted, &HookedDrawWanted, wantedCall, g_recDrawWanted);
            WriteLog("Hook DrawWanted: %s (site=0x%08X orig=0x%p)", ok ? "OK" : "FAILED", static_cast<unsigned>(wantedCall), g_origDrawWanted);
        }
        if (g_cfg.enableHealthHUD && g_cfg.moveZoneTextUp) {
            InterceptFontPrintsInRange(GtaSA::ADDR_HUD_DRAW_AREA_NAME, 0x440);
            InterceptFontPrintsInRange(GtaSA::ADDR_HUD_DRAW_VEH_NAME,  0x2E0);
            WriteLog("Hook Area/Veh text calls: %d site(s)", g_numTextHooks);
        }
        if (g_cfg.enableWeaponCross && g_cfg.enableMouseWheel) {
            InterceptLookBehindInRange(GtaSA::ADDR_CAMERA_CODE_START, GtaSA::ADDR_CAMERA_CODE_LEN);
            WriteLog("Hook LookBehindForPed calls: %d site(s)", g_numLookHooks);
        }

        bool okReset = PatchVtableSlot(g_vtable, 16, reinterpret_cast<void*>(&HookedReset), reinterpret_cast<void**>(&g_origReset));
        WriteLog("Vtable hook: Reset=%s (orig=0x%p)", okReset ? "OK" : "FAILED", g_origReset);

        g_hooksInstalled.store(true);
        return 0;
    }
}

namespace Hooks {
    void Start(HMODULE hModule) {
        g_running.store(true);
        g_initThread = CreateThread(nullptr, 0, InitThreadProc, hModule, 0, nullptr);
    }

    void Stop() {
        g_running.store(false);
        if (g_initThread) {
            WaitForSingleObject(g_initThread, 1000);
            CloseHandle(g_initThread);
            g_initThread = nullptr;
        }
        if (g_hooksInstalled.load()) {
            if (g_vtable) {
                if (g_origReset) PatchVtableSlot(g_vtable, 16, reinterpret_cast<void*>(g_origReset), nullptr);
            }
            for (int i = g_numLookHooks - 1; i >= 0; --i) {
                GtaSA::RestoreCall(g_recLookBehind[i]);
            }
            g_numLookHooks = 0;
            for (int i = g_numTextHooks - 1; i >= 0; --i) {
                GtaSA::RestoreCall(g_recPrintText[i]);
            }
            g_numTextHooks = 0;
            GtaSA::RestoreCall(g_recDrawWanted);
            GtaSA::RestoreCall(g_recDrawPlayerInfo);
            GtaSA::RestoreCall(g_recHudDraw);
            g_renderer.Shutdown();
            g_hooksInstalled.store(false);
        }
    }
}
