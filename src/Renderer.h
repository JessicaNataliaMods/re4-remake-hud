#pragma once
#include <d3d9.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include "Config.h"
#include "IconManager.h"

struct HudSlotInfo {
    int      gtaSlot     = 0;
    uint32_t weaponId    = 0;
    uint32_t ammoInClip  = 0;
    uint32_t totalAmmo   = 0;
    bool     hasWeapon   = false;
    bool     isSelected  = false;
};

struct HudState {
    float       healthRatio    = 1.0f;
    float       displayHealth  = 1.0f;
    float       damageTrail    = 1.0f;
    float       armourRatio    = 0.0f;
    float       displayArmour  = 0.0f;
    float       healthHudAlpha = 1.0f;
    int         wantedLevel    = 0;
    float       wantedAlpha    = 0.0f;
    uint32_t    activeWeaponId = 0;
    int         activeGtaSlot  = 0;
    uint32_t    activeClip     = 0;
    uint32_t    activeTotal    = 0;
    uint32_t    activeState    = 0;
    int         selectedArm    = -1;   // -1=none, 0=top, 1=left, 2=bottom, 3=right
    int         currentPage    = 0;    // 0 = Page 1, 1 = Page 2
    int         totalPages     = 1;    // 1 or 2 (2 only when > 8 weapons owned)
    float       crossAlpha     = 0.0f;
    float       timeSec        = 0.0f;
    HudSlotInfo slots[8];
};

struct TextTexture {
    IDirect3DTexture9* texture = nullptr;
    int width  = 0;
    int height = 0;
};

class Renderer {
public:
    void Initialize(IDirect3DDevice9* device, const std::wstring& iconsDir, const ModConfig& cfg);
    void OnLostDevice();
    void OnResetDevice(IDirect3DDevice9* device);
    void Shutdown();

    void Render(IDirect3DDevice9* device, int screenW, int screenH, const ModConfig& cfg, const HudState& state);

private:
    void Begin2D(IDirect3DDevice9* device, int screenW, int screenH);
    void End2D(IDirect3DDevice9* device);

    void DrawRect(float x, float y, float w, float h, D3DCOLOR color);
    void DrawRectGradientV(float x, float y, float w, float h, D3DCOLOR topColor, D3DCOLOR bottomColor);
    void DrawRectOutline(float x, float y, float w, float h, float thickness, D3DCOLOR color);
    void DrawTexturedQuad(IDirect3DTexture9* tex, float x, float y, float w, float h, D3DCOLOR tint);
    void DrawIconFitted(const IconTexture* icon, float cx, float cy, float maxW, float maxH, D3DCOLOR tint);

    void BuildStaticTextures(const ModConfig& cfg);
    void UpdateHealthRingTexture(const HudState& state, const ModConfig& cfg);

    const TextTexture* GetTextTexture(const std::wstring& text, int fontSizePx, bool bold);
    void DrawTextString(const std::wstring& text, float x, float y, int fontSizePx, bool bold, D3DCOLOR color, int alignH = 0);

    void DrawWeaponCross(int screenW, int screenH, float scale, const ModConfig& cfg, const HudState& state);
    void DrawHealthHUD(int screenW, int screenH, float scale, const ModConfig& cfg, const HudState& state);
    void DrawWantedHUD(int screenW, int screenH, float scale, const ModConfig& cfg, const HudState& state);

    IDirect3DDevice9*     m_device        = nullptr;
    IDirect3DStateBlock9* m_stateBlock    = nullptr;
    IconManager           m_icons;
    std::wstring          m_fontName      = L"Bahnschrift";

    // Cached GDI+ textures
    IDirect3DTexture9*    m_slotGlowTex     = nullptr;
    IDirect3DTexture9*    m_mouseTex[5]     = {}; // 0=top, 1=left, 2=bottom, 3=right, 4=neutral
    IDirect3DTexture9*    m_healthRingTex   = nullptr;
    IDirect3DTexture9*    m_starActiveTex   = nullptr;
    IDirect3DTexture9*    m_starInactiveTex = nullptr;
    uint32_t              m_lastRingKey     = 0xFFFFFFFF;

    std::unordered_map<std::wstring, TextTexture> m_textCache;
};
