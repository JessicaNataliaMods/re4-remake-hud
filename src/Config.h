#pragma once
#include <string>
#include <cstdint>

struct RgbColor {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
};

struct ModConfig {
    // [General]
    bool         hideVanillaHUD = true;
    bool         enableLog      = false;
    float        hudScale       = 1.0f;
    std::wstring fontName       = L"Bahnschrift";

    // [WeaponCross]
    bool  enableWeaponCross   = true;
    int   crossHoldKey        = 0x09; // VK_TAB
    float crossDisplaySeconds = 2.4f;
    bool  enableNumberKeys    = true;
    bool  enableMouseWheel    = true;
    bool  slowMoWhenHeld      = false;
    float slowMoScale         = 0.35f;
    float slotOpacity         = 0.80f;
    float crossOffsetX        = 0.0f;
    float crossOffsetY        = 0.0f;

    // [HealthHUD]
    bool  enableHealthHUD = true;
    bool  moveZoneTextUp  = true;
    float zoneTextShiftY = 155.0f;
    bool  showArmorArc   = true;
    float healthOffsetX  = 0.0f;
    float healthOffsetY  = 0.0f;

    // [WantedHUD]
    bool         showWantedStars = true;
    std::wstring wantedLabel     = L"WANTED";
    float        wantedOffsetX   = 0.0f;
    float        wantedOffsetY   = 0.0f;

    // [Colors] (Hex RRGGBB in INI)
    RgbColor colHealthFine    = { 134, 214, 138 }; // #86D68A
    RgbColor colHealthCaution = { 234, 188,  72 }; // #EABC48
    RgbColor colHealthDanger  = { 232,  66,  66 }; // #E84242
    RgbColor colDamageTrail   = { 235,  88,  78 }; // #EB584E
    RgbColor colArmorArc      = { 118, 206, 250 }; // #76CEFA
    RgbColor colAmmoClip      = { 116, 228, 134 }; // #74E486
    RgbColor colAmmoEmpty     = { 242,  72,  72 }; // #F24848
    RgbColor colAmmoReserve   = { 186, 190, 198 }; // #BABEC6
    RgbColor colSelectedGlow  = { 240, 244, 250 }; // #F0F4FA
    RgbColor colWantedAccent  = { 232,  58,  62 }; // #E83A3E

    // [SlotMapping] Sequential GTA SA native scroll order (1..8)
    int quickSlotToGtaSlot[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

    std::wstring asiDirectory;

    void Load(const std::wstring& moduleDir);
    void SaveDefault(const std::wstring& iniPath);
};
