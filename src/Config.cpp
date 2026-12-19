#include "Config.h"
#include <windows.h>
#include <fstream>
#include <cstdlib>
#include <algorithm>

static float ReadIniFloat(const wchar_t* section, const wchar_t* key, float defVal, const wchar_t* path) {
    wchar_t buf[64] = {};
    wchar_t defBuf[64] = {};
    swprintf_s(defBuf, L"%.3f", defVal);
    GetPrivateProfileStringW(section, key, defBuf, buf, 64, path);
    return static_cast<float>(_wtof(buf));
}

static std::wstring ReadIniString(const wchar_t* section, const wchar_t* key, const wchar_t* defVal, const wchar_t* path) {
    wchar_t buf[128] = {};
    GetPrivateProfileStringW(section, key, defVal, buf, 128, path);
    return std::wstring(buf);
}

static RgbColor ReadIniHexColor(const wchar_t* section, const wchar_t* key, RgbColor defVal, const wchar_t* path) {
    wchar_t defBuf[16] = {};
    swprintf_s(defBuf, L"%02X%02X%02X", defVal.r, defVal.g, defVal.b);
    wchar_t buf[32] = {};
    GetPrivateProfileStringW(section, key, defBuf, buf, 32, path);

    const wchar_t* s = buf;
    if (s[0] == L'#') ++s;
    if (s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) s += 2;

    wchar_t* endPtr = nullptr;
    unsigned long val = wcstoul(s, &endPtr, 16);
    if (endPtr == s) return defVal;

    RgbColor out;
    out.r = static_cast<uint8_t>((val >> 16) & 0xFF);
    out.g = static_cast<uint8_t>((val >> 8)  & 0xFF);
    out.b = static_cast<uint8_t>(val & 0xFF);
    return out;
}

void ModConfig::SaveDefault(const std::wstring& iniPath) {
    std::ofstream out(iniPath);
    if (!out.is_open()) return;
    out << "; RE4 Remake HUD & Weapon Cross for GTA San Andreas\n\n"
        << "[General]\n"
        << "; Hide vanilla GTA SA health, armor, weapon and ammo HUD (1 = on, 0 = off)\n"
        << "HideVanillaHUD=1\n"
        << "; Write startup and hook diagnostics to RE4R_HUD.log (1 = on, 0 = off)\n"
        << "EnableLog=0\n"
        << "; Overall HUD scale multiplier (default: 1.0)\n"
        << "HUDScale=1.0\n"
        << "; Font family used for HUD text (e.g. Bahnschrift, Segoe UI, Arial)\n"
        << "FontName=Bahnschrift\n\n"
        << "[WeaponCross]\n"
        << "; Enable the RE4R weapon cross (1 = on, 0 = off)\n"
        << "Enabled=1\n"
        << "; Virtual key code to hold the weapon cross open (9 = TAB, 81 = Q, 69 = E)\n"
        << "HoldKey=9\n"
        << "; Duration in seconds the cross stays visible after switching weapons\n"
        << "DisplaySeconds=2.4\n"
        << "; Enable number hotkeys (1-8 for page 1, 9/0/-/= for page 2)\n"
        << "EnableNumberKeys=1\n"
        << "; Show cross on mouse wheel scroll and enable middle-click arm toggle\n"
        << "EnableMouseWheel=1\n"
        << "; Enable slow motion while holding HoldKey (1 = on, 0 = off)\n"
        << "SlowMoWhenHeld=0\n"
        << "SlowMoScale=0.35\n"
        << "; Background opacity for unselected weapon slots (0.20 - 1.00)\n"
        << "SlotOpacity=0.80\n"
        << "; Position offset in pixels (1080p base)\n"
        << "OffsetX=0\n"
        << "OffsetY=0\n\n"
        << "[HealthHUD]\n"
        << "; Enable the bottom-right RE4R health and ammo circle (1 = on, 0 = off)\n"
        << "Enabled=1\n"
        << "; Move zone and vehicle names above the health circle (1 = on, 0 = off)\n"
        << "MoveZoneTextUp=1\n"
        << "; Vertical shift in pixels for zone and vehicle names (1080p base)\n"
        << "ZoneTextShiftY=155\n"
        << "; Show inner armor arc when wearing body armor (1 = on, 0 = off)\n"
        << "ShowArmorArc=1\n"
        << "; Position offset in pixels (1080p base)\n"
        << "OffsetX=0\n"
        << "OffsetY=0\n\n"
        << "[WantedHUD]\n"
        << "; Replace vanilla wanted stars with the RE4R style indicator (1 = on, 0 = off)\n"
        << "Enabled=1\n"
        << "; Label shown next to the stars (leave blank for stars only)\n"
        << "Label=WANTED\n"
        << "OffsetX=0\n"
        << "OffsetY=0\n\n"
        << "[Colors]\n"
        << "; Hex RGB format (RRGGBB)\n"
        << "HealthFine=86D68A\n"
        << "HealthCaution=EABC48\n"
        << "HealthDanger=E84242\n"
        << "HealthDamageTrail=EB584E\n"
        << "ArmorArc=76CEFA\n"
        << "AmmoClip=74E486\n"
        << "AmmoEmpty=F24848\n"
        << "AmmoReserve=BABEC6\n"
        << "SlotSelectedGlow=F0F4FA\n"
        << "WantedAccent=E83A3E\n\n"
        << "[SlotMapping]\n"
        << "; GTA SA weapon slot assigned to each cross slot (1-8)\n"
        << "; 1=Melee, 2=Handgun, 3=Shotgun, 4=SMG, 5=Assault, 6=Rifle, 7=Heavy, 8=Thrown\n"
        << "Slot1=1\n"
        << "Slot2=2\n"
        << "Slot3=3\n"
        << "Slot4=4\n"
        << "Slot5=5\n"
        << "Slot6=6\n"
        << "Slot7=7\n"
        << "Slot8=8\n";
}

void ModConfig::Load(const std::wstring& moduleDir) {
    asiDirectory = moduleDir;
    std::wstring iniPath = moduleDir + L"\\RE4R_HUD.ini";

    DWORD attrs = GetFileAttributesW(iniPath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        SaveDefault(iniPath);
    }

    const wchar_t* p = iniPath.c_str();
    hideVanillaHUD      = GetPrivateProfileIntW(L"General", L"HideVanillaHUD", 1, p) != 0;
    enableLog           = GetPrivateProfileIntW(L"General", L"EnableLog", 0, p) != 0;
    hudScale            = (std::max)(0.4f, (std::min)(2.5f, ReadIniFloat(L"General", L"HUDScale", 1.0f, p)));
    fontName            = ReadIniString(L"General", L"FontName", L"Bahnschrift", p);
    if (fontName.empty()) fontName = L"Bahnschrift";

    enableWeaponCross   = GetPrivateProfileIntW(L"WeaponCross", L"Enabled", 1, p) != 0;
    crossHoldKey        = GetPrivateProfileIntW(L"WeaponCross", L"HoldKey", 0x09, p);
    crossDisplaySeconds = ReadIniFloat(L"WeaponCross", L"DisplaySeconds", 2.4f, p);
    enableNumberKeys    = GetPrivateProfileIntW(L"WeaponCross", L"EnableNumberKeys", 1, p) != 0;
    enableMouseWheel    = GetPrivateProfileIntW(L"WeaponCross", L"EnableMouseWheel", 1, p) != 0;
    slowMoWhenHeld      = GetPrivateProfileIntW(L"WeaponCross", L"SlowMoWhenHeld", 0, p) != 0;
    slowMoScale         = ReadIniFloat(L"WeaponCross", L"SlowMoScale", 0.35f, p);
    slotOpacity         = (std::max)(0.20f, (std::min)(1.0f, ReadIniFloat(L"WeaponCross", L"SlotOpacity", 0.80f, p)));
    crossOffsetX        = ReadIniFloat(L"WeaponCross", L"OffsetX", 0.0f, p);
    crossOffsetY        = ReadIniFloat(L"WeaponCross", L"OffsetY", 0.0f, p);

    enableHealthHUD     = GetPrivateProfileIntW(L"HealthHUD", L"Enabled", 1, p) != 0;
    moveZoneTextUp      = GetPrivateProfileIntW(L"HealthHUD", L"MoveZoneTextUp", 1, p) != 0;
    zoneTextShiftY      = ReadIniFloat(L"HealthHUD", L"ZoneTextShiftY", 155.0f, p);
    showArmorArc        = GetPrivateProfileIntW(L"HealthHUD", L"ShowArmorArc", 1, p) != 0;
    healthOffsetX       = ReadIniFloat(L"HealthHUD", L"OffsetX", 0.0f, p);
    healthOffsetY       = ReadIniFloat(L"HealthHUD", L"OffsetY", 0.0f, p);

    showWantedStars     = GetPrivateProfileIntW(L"WantedHUD", L"Enabled", 1, p) != 0;
    wantedLabel         = ReadIniString(L"WantedHUD", L"Label", L"WANTED", p);
    wantedOffsetX       = ReadIniFloat(L"WantedHUD", L"OffsetX", 0.0f, p);
    wantedOffsetY       = ReadIniFloat(L"WantedHUD", L"OffsetY", 0.0f, p);

    colHealthFine       = ReadIniHexColor(L"Colors", L"HealthFine",        { 134, 214, 138 }, p);
    colHealthCaution    = ReadIniHexColor(L"Colors", L"HealthCaution",     { 234, 188,  72 }, p);
    colHealthDanger     = ReadIniHexColor(L"Colors", L"HealthDanger",      { 232,  66,  66 }, p);
    colDamageTrail      = ReadIniHexColor(L"Colors", L"HealthDamageTrail", { 235,  88,  78 }, p);
    colArmorArc         = ReadIniHexColor(L"Colors", L"ArmorArc",          { 118, 206, 250 }, p);
    colAmmoClip         = ReadIniHexColor(L"Colors", L"AmmoClip",          { 116, 228, 134 }, p);
    colAmmoEmpty        = ReadIniHexColor(L"Colors", L"AmmoEmpty",         { 242,  72,  72 }, p);
    colAmmoReserve      = ReadIniHexColor(L"Colors", L"AmmoReserve",       { 186, 190, 198 }, p);
    colSelectedGlow     = ReadIniHexColor(L"Colors", L"SlotSelectedGlow",  { 240, 244, 250 }, p);
    colWantedAccent     = ReadIniHexColor(L"Colors", L"WantedAccent",      { 232,  58,  62 }, p);

    const int defaults[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    for (int i = 0; i < 8; ++i) {
        wchar_t key[16];
        swprintf_s(key, L"Slot%d", i + 1);
        int val = GetPrivateProfileIntW(L"SlotMapping", key, defaults[i], p);
        if (val < 0 || val > 12) val = defaults[i];
        quickSlotToGtaSlot[i] = val;
    }
}
