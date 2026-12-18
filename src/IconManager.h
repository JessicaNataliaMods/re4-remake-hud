#pragma once
#include <d3d9.h>
#include <string>
#include <unordered_map>
#include <cstdint>

struct IconTexture {
    IDirect3DTexture9* texture = nullptr;
    int width  = 0;
    int height = 0;
};

class IconManager {
public:
    void Initialize(IDirect3DDevice9* device, const std::wstring& iconsDir);
    void Shutdown();

    // Returns texture for a GTA SA weapon ID (supports added IDs > 46 via exact <id>.png or gtaSlot fallback)
    const IconTexture* GetWeaponIcon(uint32_t weaponId, int gtaSlot = -1);

private:
    bool LoadPngToTexture(const std::wstring& path, IconTexture& outTex);
    bool CreateFallbackTexture(uint32_t weaponId, IconTexture& outTex);
    uint32_t GetCategoryFallbackId(uint32_t weaponId, int gtaSlot) const;

    IDirect3DDevice9* m_device = nullptr;
    std::wstring m_iconsDir;
    ULONG_PTR m_gdiplusToken = 0;
    std::unordered_map<uint32_t, IconTexture> m_cache;
};
