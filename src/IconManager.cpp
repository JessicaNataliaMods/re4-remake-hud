#include "IconManager.h"
#include "GtaSA.h"
#include <windows.h>
#include <gdiplus.h>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

void IconManager::Initialize(IDirect3DDevice9* device, const std::wstring& iconsDir) {
    m_device = device;
    m_iconsDir = iconsDir;
    if (!m_gdiplusToken) {
        GdiplusStartupInput input;
        GdiplusStartup(&m_gdiplusToken, &input, nullptr);
    }
}

void IconManager::Shutdown() {
    for (auto& kv : m_cache) {
        if (kv.second.texture) {
            kv.second.texture->Release();
            kv.second.texture = nullptr;
        }
    }
    m_cache.clear();
    m_device = nullptr;
}

uint32_t IconManager::GetCategoryFallbackId(uint32_t weaponId, int gtaSlot) const {
    using namespace GtaSA;
    if (weaponId > 46 && gtaSlot >= 0) {
        switch (gtaSlot) {
            case 0:  return WEAPON_UNARMED;
            case 1:  return WEAPON_KNIFE;
            case 2:  return WEAPON_PISTOL;
            case 3:  return WEAPON_SHOTGUN;
            case 4:  return WEAPON_MP5;
            case 5:  return WEAPON_M4;
            case 6:  return WEAPON_SNIPERRIFLE;
            case 7:  return WEAPON_RLAUNCHER;
            case 8:  return WEAPON_GRENADE;
            case 9:  return WEAPON_CAMERA;
            case 10: return WEAPON_FLOWERS;
            case 11: return WEAPON_PARACHUTE;
            case 12: return WEAPON_DETONATOR;
            default: return WEAPON_PISTOL;
        }
    }
    switch (weaponId) {
        case WEAPON_UNARMED:
        case WEAPON_BRASSKNUCKLE:
            return WEAPON_UNARMED;
        case WEAPON_GOLFCLUB:
        case WEAPON_NIGHTSTICK:
        case WEAPON_BASEBALLBAT:
        case WEAPON_SHOVEL:
        case WEAPON_POOLCUE:
        case WEAPON_CANE:
            return WEAPON_BASEBALLBAT;
        case WEAPON_KATANA:
        case WEAPON_CHAINSAW:
            return WEAPON_KATANA;
        case WEAPON_KNIFE:
            return WEAPON_KNIFE;
        case WEAPON_PISTOL:
            return WEAPON_PISTOL;
        case WEAPON_PISTOL_SILENCED:
            return WEAPON_PISTOL_SILENCED;
        case WEAPON_DESERT_EAGLE:
            return WEAPON_DESERT_EAGLE;
        case WEAPON_SHOTGUN:
            return WEAPON_SHOTGUN;
        case WEAPON_SAWNOFF:
            return WEAPON_SAWNOFF;
        case WEAPON_SPAS12:
            return WEAPON_SPAS12;
        case WEAPON_MICRO_UZI:
        case WEAPON_TEC9:
            return WEAPON_MICRO_UZI;
        case WEAPON_MP5:
            return WEAPON_MP5;
        case WEAPON_AK47:
            return WEAPON_AK47;
        case WEAPON_M4:
            return WEAPON_M4;
        case WEAPON_COUNTRYRIFLE:
        case WEAPON_SNIPERRIFLE:
            return WEAPON_SNIPERRIFLE;
        case WEAPON_MOLOTOV:
            return WEAPON_MOLOTOV;
        case WEAPON_GRENADE:
        case WEAPON_TEARGAS:
        case WEAPON_SATCHEL_CHARGE:
            return WEAPON_GRENADE;
        case WEAPON_MINIGUN:
        case WEAPON_FLAMETHROWER:
            return WEAPON_MINIGUN;
        case WEAPON_RLAUNCHER:
        case WEAPON_RLAUNCHER_HS:
            return WEAPON_RLAUNCHER;
        default:
            return WEAPON_KNIFE;
    }
}

bool IconManager::LoadPngToTexture(const std::wstring& path, IconTexture& outTex) {
    if (!m_device) return false;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

    Bitmap bmp(path.c_str());
    if (bmp.GetLastStatus() != Ok) return false;

    UINT w = bmp.GetWidth();
    UINT h = bmp.GetHeight();
    if (w == 0 || h == 0) return false;

    Rect rect(0, 0, static_cast<INT>(w), static_cast<INT>(h));
    BitmapData data;
    if (bmp.LockBits(&rect, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok) {
        return false;
    }

    IDirect3DTexture9* tex = nullptr;
    HRESULT hr = m_device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr);
    if (FAILED(hr) || !tex) {
        hr = m_device->CreateTexture(w, h, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr);
    }
    if (FAILED(hr) || !tex) {
        bmp.UnlockBits(&data);
        return false;
    }

    D3DLOCKED_RECT lr;
    if (SUCCEEDED(tex->LockRect(0, &lr, nullptr, 0))) {
        const uint8_t* src = reinterpret_cast<const uint8_t*>(data.Scan0);
        uint8_t* dst = reinterpret_cast<uint8_t*>(lr.pBits);
        for (UINT y = 0; y < h; ++y) {
            memcpy(dst + y * lr.Pitch, src + y * data.Stride, w * 4);
        }
        tex->UnlockRect(0);
    }

    bmp.UnlockBits(&data);
    outTex.texture = tex;
    outTex.width = static_cast<int>(w);
    outTex.height = static_cast<int>(h);
    return true;
}

bool IconManager::CreateFallbackTexture(uint32_t weaponId, IconTexture& outTex) {
    if (!m_device) return false;
    const int w = 160;
    const int h = 80;
    Bitmap bmp(w, h, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));

    SolidBrush brush(Color(235, 235, 240, 245));
    Pen pen(Color(255, 255, 255, 255), 2.5f);

    if (weaponId == GtaSA::WEAPON_UNARMED) {
        // Simple clean fist emblem
        g.FillEllipse(&brush, 58, 22, 44, 36);
    } else if (GtaSA::IsThrowable(weaponId)) {
        g.FillEllipse(&brush, 62, 22, 36, 42);
        g.FillRectangle(&brush, 73, 12, 14, 12);
    } else if (GtaSA::IsMeleeOrUnarmed(weaponId)) {
        Point pts[4] = { Point(40, 62), Point(118, 16), Point(124, 24), Point(48, 66) };
        g.FillPolygon(&brush, pts, 4);
    } else {
        // Clean generic firearm silhouette
        g.FillRectangle(&brush, 28, 26, 98, 16);
        g.FillRectangle(&brush, 42, 40, 18, 26);
        g.FillRectangle(&brush, 72, 40, 12, 16);
    }

    Rect rect(0, 0, w, h);
    BitmapData data;
    if (bmp.LockBits(&rect, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok) return false;

    IDirect3DTexture9* tex = nullptr;
    HRESULT hr = m_device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr);
    if (FAILED(hr) || !tex) {
        hr = m_device->CreateTexture(w, h, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr);
    }
    if (FAILED(hr) || !tex) {
        bmp.UnlockBits(&data);
        return false;
    }

    D3DLOCKED_RECT lr;
    if (SUCCEEDED(tex->LockRect(0, &lr, nullptr, 0))) {
        const uint8_t* src = reinterpret_cast<const uint8_t*>(data.Scan0);
        uint8_t* dst = reinterpret_cast<uint8_t*>(lr.pBits);
        for (int y = 0; y < h; ++y) {
            memcpy(dst + y * lr.Pitch, src + y * data.Stride, w * 4);
        }
        tex->UnlockRect(0);
    }
    bmp.UnlockBits(&data);

    outTex.texture = tex;
    outTex.width = w;
    outTex.height = h;
    return true;
}

const IconTexture* IconManager::GetWeaponIcon(uint32_t weaponId, int gtaSlot) {
    uint32_t cacheKey = (weaponId <= 46) ? weaponId : (weaponId * 16 + static_cast<uint32_t>(gtaSlot >= 0 ? gtaSlot : 15));
    auto it = m_cache.find(cacheKey);
    if (it != m_cache.end()) {
        return it->second.texture ? &it->second : nullptr;
    }

    IconTexture tex;
    std::wstring exactPath = m_iconsDir + L"\\" + std::to_wstring(weaponId) + L".png";
    if (!LoadPngToTexture(exactPath, tex)) {
        uint32_t fallbackId = GetCategoryFallbackId(weaponId, gtaSlot);
        std::wstring fallbackPath = m_iconsDir + L"\\" + std::to_wstring(fallbackId) + L".png";
        if (!LoadPngToTexture(fallbackPath, tex)) {
            CreateFallbackTexture(weaponId, tex);
        }
    }

    auto res = m_cache.emplace(cacheKey, tex);
    return res.first->second.texture ? &res.first->second : nullptr;
}
