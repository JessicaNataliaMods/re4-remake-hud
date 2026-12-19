#pragma once
#include <cstdint>
#include <d3d9.h>

namespace GtaSA {

    // GTA San Andreas 1.0 US weapon types
    enum eWeaponType : uint32_t {
        WEAPON_UNARMED = 0,
        WEAPON_BRASSKNUCKLE = 1,
        WEAPON_GOLFCLUB = 2,
        WEAPON_NIGHTSTICK = 3,
        WEAPON_KNIFE = 4,
        WEAPON_BASEBALLBAT = 5,
        WEAPON_SHOVEL = 6,
        WEAPON_POOLCUE = 7,
        WEAPON_KATANA = 8,
        WEAPON_CHAINSAW = 9,
        WEAPON_DILDO1 = 10,
        WEAPON_DILDO2 = 11,
        WEAPON_VIBE1 = 12,
        WEAPON_VIBE2 = 13,
        WEAPON_FLOWERS = 14,
        WEAPON_CANE = 15,
        WEAPON_GRENADE = 16,
        WEAPON_TEARGAS = 17,
        WEAPON_MOLOTOV = 18,
        WEAPON_PISTOL = 22,
        WEAPON_PISTOL_SILENCED = 23,
        WEAPON_DESERT_EAGLE = 24,
        WEAPON_SHOTGUN = 25,
        WEAPON_SAWNOFF = 26,
        WEAPON_SPAS12 = 27,
        WEAPON_MICRO_UZI = 28,
        WEAPON_MP5 = 29,
        WEAPON_AK47 = 30,
        WEAPON_M4 = 31,
        WEAPON_TEC9 = 32,
        WEAPON_COUNTRYRIFLE = 33,
        WEAPON_SNIPERRIFLE = 34,
        WEAPON_RLAUNCHER = 35,
        WEAPON_RLAUNCHER_HS = 36,
        WEAPON_FLAMETHROWER = 37,
        WEAPON_MINIGUN = 38,
        WEAPON_SATCHEL_CHARGE = 39,
        WEAPON_DETONATOR = 40,
        WEAPON_SPRAYCAN = 41,
        WEAPON_EXTINGUISHER = 42,
        WEAPON_CAMERA = 43,
        WEAPON_NIGHTVISION = 44,
        WEAPON_INFRARED = 45,
        WEAPON_PARACHUTE = 46
    };

    struct CWeapon {
        uint32_t m_nType;
        uint32_t m_nState;          // 0=ready, 1=firing, 2=reloading, 3=out of ammo
        uint32_t m_nAmmoInClip;
        uint32_t m_nTotalAmmo;
        uint32_t m_nTimeForNextShot;
        uint8_t  m_bAddRotOffset;
        uint8_t  pad[3];
        void*    m_pFxSystem;
    };
    static_assert(sizeof(CWeapon) == 0x1C, "CWeapon size must be 0x1C");

    // Memory addresses for GTA SA 1.0 US (Hoodlum / Steam downgraded)
    constexpr uintptr_t ADDR_D3D9_DEVICE      = 0xC97C28;
    constexpr uintptr_t ADDR_RS_GLOBAL_WIDTH  = 0xC17044;
    constexpr uintptr_t ADDR_RS_GLOBAL_HEIGHT = 0xC17048;
    constexpr uintptr_t ADDR_PLAYER_PED       = 0xB6F5F0;
    constexpr uintptr_t ADDR_MENU_ACTIVE      = 0xBA67A4;
    constexpr uintptr_t ADDR_CODE_PAUSE       = 0xB7CB48;
    constexpr uintptr_t ADDR_USER_PAUSE       = 0xB7CB49;
    constexpr uintptr_t ADDR_TIME_SCALE       = 0xB7CB64;
    constexpr uintptr_t ADDR_WIDESCREEN_ON    = 0xB6F065;
    constexpr uintptr_t ADDR_SET_CUR_WEAPON      = 0x5E61F0;
    constexpr uintptr_t ADDR_FIND_PLAYER_WANTED  = 0x56E230; // CWanted* __cdecl FindPlayerWanted(int)
    constexpr uintptr_t ADDR_HUD_CALL_PINFO      = 0x58FBD6; // call CHud::DrawPlayerInfo (E8 15 EF FF FF)
    constexpr uintptr_t ADDR_HUD_CALL_DRAW       = 0x53E4FF; // call CHud::Draw inside Render2dStuff
    constexpr uintptr_t ADDR_HUD_DRAW            = 0x58FAE0; // CHud::Draw
    constexpr uintptr_t ADDR_HUD_DRAW_WANTED     = 0x58D9A0; // CHud::DrawWanted
    constexpr uintptr_t ADDR_HUD_DRAW_AREA_NAME  = 0x58AA50;
    constexpr uintptr_t ADDR_HUD_DRAW_VEH_NAME   = 0x58AEA0;
    constexpr uintptr_t ADDR_FONT_PRINT_STR      = 0x71A700; // void __cdecl CFont::PrintString(float x, float y, const char* text)
    constexpr uintptr_t ADDR_FONT_PRINT_STR_BOT  = 0x71A820; // void __cdecl CFont::PrintStringFromBottom(float x, float y, const char* text)
    constexpr uintptr_t ADDR_CAMERA_CODE_START   = 0x50A000; // CCam / CCamera code range
    constexpr uintptr_t ADDR_CAMERA_CODE_LEN     = 0x024000;
    constexpr uintptr_t ADDR_PAD_LOOK_BEHIND_PED = 0x53FEC0; // bool __thiscall CPad::GetLookBehindForPed(CPad*)
    constexpr uintptr_t ADDR_MOUSE_WHEEL_UP      = 0xB7341B; // CPad::NewMouseControllerState.wheelUp (uint8_t)
    constexpr uintptr_t ADDR_MOUSE_WHEEL_DOWN    = 0xB7341C; // CPad::NewMouseControllerState.wheelDown (uint8_t)
    constexpr uintptr_t OFF_WANTED_LEVEL         = 0x2C;     // CWanted::m_nWantedLevel (uint32_t)

    // CPed offsets (1.0 US)
    constexpr uintptr_t OFF_PED_FLAGS         = 0x46C; // uint32_t m_nPedFlags (bit 0 = bIsStanding)
    constexpr uintptr_t OFF_PED_HEALTH        = 0x540;
    constexpr uintptr_t OFF_PED_MAX_HEALTH    = 0x544;
    constexpr uintptr_t OFF_PED_ARMOUR        = 0x548;
    constexpr uintptr_t OFF_PED_VEHICLE       = 0x58C;
    constexpr uintptr_t OFF_PED_WEAPONS       = 0x5A0; // CWeapon[13]
    constexpr uintptr_t OFF_PED_ACTIVE_SLOT   = 0x718; // uint8_t

    inline IDirect3DDevice9* GetD3D9Device() {
        return *reinterpret_cast<IDirect3DDevice9**>(ADDR_D3D9_DEVICE);
    }

    inline uintptr_t GetPlayerPed() {
        return *reinterpret_cast<uintptr_t*>(ADDR_PLAYER_PED);
    }

    inline bool IsMenuActive() {
        return (*reinterpret_cast<uint8_t*>(ADDR_MENU_ACTIVE) != 0);
    }

    inline bool IsGamePaused() {
        return (*reinterpret_cast<uint8_t*>(ADDR_MENU_ACTIVE) != 0) ||
               (*reinterpret_cast<uint8_t*>(ADDR_CODE_PAUSE) != 0) ||
               (*reinterpret_cast<uint8_t*>(ADDR_USER_PAUSE) != 0);
    }

    inline int GetScreenWidth() {
        int w = *reinterpret_cast<int*>(ADDR_RS_GLOBAL_WIDTH);
        return (w > 0) ? w : 1920;
    }

    inline bool IsCutsceneActive() {
        return *reinterpret_cast<uint8_t*>(ADDR_WIDESCREEN_ON) != 0;
    }

    inline int GetScreenHeight() {
        int h = *reinterpret_cast<int*>(ADDR_RS_GLOBAL_HEIGHT);
        return (h > 0) ? h : 1080;
    }

    inline int GetPlayerWantedLevel() {
        using FindWantedFn = uintptr_t(__cdecl*)(int);
        auto fn = reinterpret_cast<FindWantedFn>(ADDR_FIND_PLAYER_WANTED);
        uintptr_t wanted = fn(-1);
        if (!wanted) return 0;
        uint32_t lvl = *reinterpret_cast<uint32_t*>(wanted + OFF_WANTED_LEVEL);
        if (lvl > 6) lvl = 6;
        return static_cast<int>(lvl);
    }

    inline float GetPlayerHealth(uintptr_t ped) {
        return *reinterpret_cast<float*>(ped + OFF_PED_HEALTH);
    }

    inline float GetPlayerMaxHealth(uintptr_t ped) {
        float maxH = *reinterpret_cast<float*>(ped + OFF_PED_MAX_HEALTH);
        return (maxH > 1.0f) ? maxH : 100.0f;
    }

    inline float GetPlayerArmour(uintptr_t ped) {
        return *reinterpret_cast<float*>(ped + OFF_PED_ARMOUR);
    }

    inline bool IsPlayerInVehicle(uintptr_t ped) {
        return (*reinterpret_cast<uintptr_t*>(ped + OFF_PED_VEHICLE) != 0);
    }

    inline bool IsPlayerStanding(uintptr_t ped) {
        return ((*reinterpret_cast<uint32_t*>(ped + OFF_PED_FLAGS)) & 0x1u) != 0;
    }

    inline uint8_t GetActiveWeaponSlot(uintptr_t ped) {
        return *reinterpret_cast<uint8_t*>(ped + OFF_PED_ACTIVE_SLOT);
    }

    inline const CWeapon& GetWeaponSlot(uintptr_t ped, int slot) {
        const CWeapon* weapons = reinterpret_cast<const CWeapon*>(ped + OFF_PED_WEAPONS);
        if (slot < 0) slot = 0;
        if (slot > 12) slot = 12;
        return weapons[slot];
    }

    inline void SetCurrentWeaponSlot(uintptr_t ped, int slot) {
        if (!ped || slot < 0 || slot > 12) return;
        using SetWeaponFn = void(__thiscall*)(void*, int);
        auto fn = reinterpret_cast<SetWeaponFn>(ADDR_SET_CUR_WEAPON);
        fn(reinterpret_cast<void*>(ped), slot);
    }

    inline void SetTimeScale(float scale) {
        *reinterpret_cast<float*>(ADDR_TIME_SCALE) = scale;
    }

    inline bool IsMeleeOrUnarmed(uint32_t weaponType, int gtaSlot = -1) {
        if (weaponType > 46 && gtaSlot >= 0) {
            return gtaSlot == 0 || gtaSlot == 1 || gtaSlot == 10 || gtaSlot == 11 || gtaSlot == 12;
        }
        return weaponType <= 15 || weaponType == WEAPON_PARACHUTE ||
               weaponType == WEAPON_NIGHTVISION || weaponType == WEAPON_INFRARED ||
               weaponType == WEAPON_DETONATOR;
    }

    inline bool IsThrowable(uint32_t weaponType) {
        return weaponType == WEAPON_GRENADE ||
               weaponType == WEAPON_TEARGAS ||
               weaponType == WEAPON_MOLOTOV ||
               weaponType == WEAPON_SATCHEL_CHARGE;
    }

    inline bool IsSingleCountWeapon(uint32_t weaponType, int gtaSlot = -1) {
        if (weaponType > 46 && gtaSlot == 8) return true;
        return IsThrowable(weaponType) ||
               weaponType == WEAPON_RLAUNCHER ||
               weaponType == WEAPON_RLAUNCHER_HS ||
               weaponType == WEAPON_CAMERA;
    }

    // Call-chaining hook helper
    struct CallHookRecord {
        uintptr_t callAddr = 0;
        int32_t   origRel  = 0;
        bool      active   = false;
    };

    template <typename FnPtr>
    inline bool InterceptCall(FnPtr* outOriginal, FnPtr newFunc, uintptr_t callAddr, CallHookRecord& rec) {
        uint8_t* p = reinterpret_cast<uint8_t*>(callAddr);
        if (p[0] != 0xE8) return false;

        DWORD oldProtect = 0;
        if (!VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;

        int32_t origRel = *reinterpret_cast<int32_t*>(p + 1);
        uintptr_t prevTarget = (callAddr + 5) + static_cast<intptr_t>(origRel);
        if (outOriginal) {
            *outOriginal = reinterpret_cast<FnPtr>(prevTarget);
        }

        int32_t newRel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(newFunc) - (callAddr + 5));
        *reinterpret_cast<int32_t*>(p + 1) = newRel;
        VirtualProtect(p + 1, 4, oldProtect, &oldProtect);

        rec.callAddr = callAddr;
        rec.origRel  = origRel;
        rec.active   = true;
        return true;
    }

    inline void RestoreCall(CallHookRecord& rec) {
        if (!rec.active || !rec.callAddr) return;
        uint8_t* p = reinterpret_cast<uint8_t*>(rec.callAddr);
        DWORD oldProtect = 0;
        if (VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &oldProtect)) {
            *reinterpret_cast<int32_t*>(p + 1) = rec.origRel;
            VirtualProtect(p + 1, 4, oldProtect, &oldProtect);
        }
        rec.active = false;
    }
}
