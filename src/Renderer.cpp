#include "Renderer.h"
#include "GtaSA.h"
#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <vector>
#include <algorithm>

using namespace Gdiplus;

namespace {
    constexpr float PI = 3.14159265358979323846f;

    struct Vertex2D {
        float x, y, z, rhw;
        D3DCOLOR color;
    };
    constexpr DWORD FVF_2D = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;

    struct VertexTex2D {
        float x, y, z, rhw;
        D3DCOLOR color;
        float u, v;
    };
    constexpr DWORD FVF_TEX2D = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

    inline D3DCOLOR MakeColor(int a, int r, int g, int b) {
        a = (std::max)(0, (std::min)(255, a));
        r = (std::max)(0, (std::min)(255, r));
        g = (std::max)(0, (std::min)(255, g));
        b = (std::max)(0, (std::min)(255, b));
        return D3DCOLOR_ARGB(a, r, g, b);
    }

    bool UploadBitmapToTexture(IDirect3DDevice9* device, Bitmap& bmp, IDirect3DTexture9*& tex) {
        if (!device) return false;
        UINT w = bmp.GetWidth();
        UINT h = bmp.GetHeight();
        if (w == 0 || h == 0) return false;

        if (!tex) {
            HRESULT hr = device->CreateTexture(w, h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr);
            if (FAILED(hr) || !tex) {
                hr = device->CreateTexture(w, h, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex, nullptr);
            }
            if (FAILED(hr) || !tex) {
                return false;
            }
        }

        Rect lockRect(0, 0, static_cast<INT>(w), static_cast<INT>(h));
        BitmapData data;
        if (bmp.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok) {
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
        return true;
    }

    void AddRoundedRectPath(GraphicsPath& path, float x, float y, float w, float h, float r) {
        float d = r * 2.0f;
        path.AddArc(x, y, d, d, 180.0f, 90.0f);
        path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
        path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
    }
}

void Renderer::Initialize(IDirect3DDevice9* device, const std::wstring& iconsDir, const ModConfig& cfg) {
    m_device = device;
    m_fontName = cfg.fontName;
    m_icons.Initialize(device, iconsDir);
    BuildStaticTextures(cfg);
}

void Renderer::OnLostDevice() {
    Shutdown();
    m_lastRingKey = 0xFFFFFFFF;
}

void Renderer::OnResetDevice(IDirect3DDevice9* device) {
    m_device = device;
    m_lastRingKey = 0xFFFFFFFF;
}

void Renderer::Shutdown() {
    if (m_stateBlock) {
        m_stateBlock->Release();
        m_stateBlock = nullptr;
    }
    if (m_slotGlowTex)     { m_slotGlowTex->Release();     m_slotGlowTex = nullptr; }
    if (m_healthRingTex)   { m_healthRingTex->Release();   m_healthRingTex = nullptr; }
    if (m_starActiveTex)   { m_starActiveTex->Release();   m_starActiveTex = nullptr; }
    if (m_starInactiveTex) { m_starInactiveTex->Release(); m_starInactiveTex = nullptr; }
    for (int i = 0; i < 5; ++i) {
        if (m_mouseTex[i]) { m_mouseTex[i]->Release(); m_mouseTex[i] = nullptr; }
    }
    for (auto& kv : m_textCache) {
        if (kv.second.texture) {
            kv.second.texture->Release();
            kv.second.texture = nullptr;
        }
    }
    m_textCache.clear();
    m_icons.Shutdown();
    m_lastRingKey = 0xFFFFFFFF;
    m_device = nullptr;
}

void Renderer::BuildStaticTextures(const ModConfig& cfg) {
    if (!m_device) return;

    // Active slot glow texture
    {
        const int tw = 256, th = 160;
        const float padX = 36.0f, padY = 32.0f;
        const float rw = tw - padX * 2.0f;
        const float rh = th - padY * 2.0f;

        Bitmap bmp(tw, th, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeHighQuality);
        g.SetCompositingQuality(CompositingQualityHighQuality);
        g.Clear(Color(0, 0, 0, 0));

        // Soft outer bloom
        const int steps = 16;
        for (int i = steps; i >= 1; --i) {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float expand = t * 22.0f;
            float alphaF = powf(1.0f - t, 2.2f) * 34.0f;
            int a = (std::max)(1, (std::min)(255, static_cast<int>(alphaF)));
            GraphicsPath path;
            AddRoundedRectPath(path, padX - expand, padY - expand, rw + expand * 2.0f, rh + expand * 2.0f, 4.0f + expand * 0.45f);
            SolidBrush brush(Color(a, cfg.colSelectedGlow.r, cfg.colSelectedGlow.g, cfg.colSelectedGlow.b));
            g.FillPath(&brush, &path);
        }

        // Translucent dark inner gradient
        LinearGradientBrush innerBrush(
            PointF(padX, padY), PointF(padX, padY + rh),
            Color(135, 92, 96, 102),
            Color(185, 32, 34, 40));
        g.FillRectangle(&innerBrush, padX, padY, rw, rh);

        // Soft inner rim glow
        Pen innerGlow1(Color(75, cfg.colSelectedGlow.r, cfg.colSelectedGlow.g, cfg.colSelectedGlow.b), 5.0f);
        g.DrawRectangle(&innerGlow1, padX + 2.5f, padY + 2.5f, rw - 5.0f, rh - 5.0f);

        // Crisp bright 2px RE4R border
        Pen borderPen(Color(245, cfg.colSelectedGlow.r, cfg.colSelectedGlow.g, cfg.colSelectedGlow.b), 2.0f);
        g.DrawRectangle(&borderPen, padX, padY, rw, rh);

        UploadBitmapToTexture(m_device, bmp, m_slotGlowTex);
    }

    // Center mouse indicator textures (4 directional highlights + neutral)
    // dir: 0=top (1/5), 1=left (2/6), 2=bottom (3/7), 3=right (4/8), 4=neutral
    const float dirAngles[4] = { 270.0f, 180.0f, 90.0f, 0.0f };
    for (int dir = 0; dir < 5; ++dir) {
        const int sz = 128;
        Bitmap bmp(sz, sz, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeHighQuality);
        g.SetCompositingQuality(CompositingQualityHighQuality);
        g.Clear(Color(0, 0, 0, 0));

        float cx = sz * 0.5f;
        float cy = sz * 0.5f;
        float r  = 48.0f;

        // Soft dark circular radial fill
        GraphicsPath circlePath;
        circlePath.AddEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        PathGradientBrush pgb(&circlePath);
        pgb.SetCenterColor(Color(215, 10, 11, 14));
        Color surr[1] = { Color(185, 6, 7, 10) };
        int cnt = 1;
        pgb.SetSurroundColors(surr, &cnt);
        g.FillPath(&pgb, &circlePath);

        // Subtle outer dark-gray ring
        Pen baseRing(Color(85, 200, 204, 210), 2.2f);
        g.DrawEllipse(&baseRing, cx - r, cy - r, r * 2.0f, r * 2.0f);

        // Directional rim highlight
        if (dir < 4) {
            float centerDeg = dirAngles[dir];
            Pen glowArc1(Color(75, 255, 255, 255), 8.0f);
            glowArc1.SetStartCap(LineCapRound);
            glowArc1.SetEndCap(LineCapRound);
            g.DrawArc(&glowArc1, cx - r, cy - r, r * 2.0f, r * 2.0f, centerDeg - 38.0f, 76.0f);

            Pen glowArc2(Color(235, 255, 255, 255), 2.8f);
            glowArc2.SetStartCap(LineCapRound);
            glowArc2.SetEndCap(LineCapRound);
            g.DrawArc(&glowArc2, cx - r, cy - r, r * 2.0f, r * 2.0f, centerDeg - 32.0f, 64.0f);
        }

        // Mouse glyph
        float mw = 24.0f;
        float mh = 38.0f;
        GraphicsPath mousePath;
        AddRoundedRectPath(mousePath, cx - mw * 0.5f, cy - mh * 0.5f, mw, mh, 11.0f);
        Pen mousePen(Color(195, 225, 228, 234), 2.2f);
        g.DrawPath(&mousePen, &mousePath);

        // Button split line
        g.DrawLine(&mousePen, cx - mw * 0.5f + 1.0f, cy - 3.0f, cx + mw * 0.5f - 1.0f, cy - 3.0f);
        // Center vertical divider at top
        Pen divPen(Color(150, 225, 228, 234), 1.6f);
        g.DrawLine(&divPen, cx, cy - mh * 0.5f + 1.0f, cx, cy - 3.0f);

        // Bright white scroll wheel pill
        GraphicsPath wheelPath;
        AddRoundedRectPath(wheelPath, cx - 2.6f, cy - 13.5f, 5.2f, 10.5f, 2.4f);
        SolidBrush wheelBrush(Color(245, 255, 255, 255));
        g.FillPath(&wheelBrush, &wheelPath);

        UploadBitmapToTexture(m_device, bmp, m_mouseTex[dir]);
    }

    // Wanted star textures (active & inactive)
    auto buildStarPoints = [](float cx, float cy, float outerR, float innerR, PointF pts[10]) {
        for (int i = 0; i < 10; ++i) {
            float r = (i % 2 == 0) ? outerR : innerR;
            float ang = (-90.0f + i * 36.0f) * (PI / 180.0f);
            pts[i] = PointF(cx + cosf(ang) * r, cy + sinf(ang) * r);
        }
    };

    // Active Star: crisp silver-white metallic star with soft RE4R crimson danger bloom
    {
        const int sz = 64;
        Bitmap bmp(sz, sz, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeHighQuality);
        g.SetCompositingQuality(CompositingQualityHighQuality);
        g.Clear(Color(0, 0, 0, 0));

        float cx = sz * 0.5f, cy = sz * 0.5f;

        // Soft crimson/configurable outer danger glow
        GraphicsPath glowCircle;
        glowCircle.AddEllipse(cx - 28.0f, cy - 28.0f, 56.0f, 56.0f);
        PathGradientBrush pgb(&glowCircle);
        pgb.SetCenterColor(Color(150, cfg.colWantedAccent.r, cfg.colWantedAccent.g, cfg.colWantedAccent.b));
        Color surr[1] = { Color(0, cfg.colWantedAccent.r, cfg.colWantedAccent.g, cfg.colWantedAccent.b) };
        int cnt = 1;
        pgb.SetSurroundColors(surr, &cnt);
        g.FillPath(&pgb, &glowCircle);

        PointF pts[10];
        buildStarPoints(cx, cy, 17.5f, 7.6f, pts);

        // Subtle rim halo
        Pen rimGlow(Color(140, cfg.colWantedAccent.r, cfg.colWantedAccent.g, cfg.colWantedAccent.b), 3.2f);
        rimGlow.SetLineJoin(LineJoinRound);
        g.DrawPolygon(&rimGlow, pts, 10);

        // Crisp bright white-silver gradient star body
        LinearGradientBrush starFill(
            PointF(cx, cy - 18.0f), PointF(cx, cy + 18.0f),
            Color(255, 255, 255, 255),
            Color(255, 225, 210, 212));
        g.FillPolygon(&starFill, pts, 10);

        UploadBitmapToTexture(m_device, bmp, m_starActiveTex);
    }

    // Inactive Star: sleek subtle translucent outline
    {
        const int sz = 64;
        Bitmap bmp(sz, sz, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeHighQuality);
        g.SetCompositingQuality(CompositingQualityHighQuality);
        g.Clear(Color(0, 0, 0, 0));

        PointF pts[10];
        buildStarPoints(sz * 0.5f, sz * 0.5f, 16.5f, 7.2f, pts);

        SolidBrush dimFill(Color(35, 10, 12, 16));
        g.FillPolygon(&dimFill, pts, 10);

        Pen dimOutline(Color(75, 210, 214, 220), 1.6f);
        dimOutline.SetLineJoin(LineJoinRound);
        g.DrawPolygon(&dimOutline, pts, 10);

        UploadBitmapToTexture(m_device, bmp, m_starInactiveTex);
    }
}

void Renderer::UpdateHealthRingTexture(const HudState& state, const ModConfig& cfg) {
    if (!m_device) return;

    int hpQ    = static_cast<int>(roundf((std::max)(0.0f, (std::min)(1.0f, state.displayHealth)) * 180.0f));
    int trQ    = static_cast<int>(roundf((std::max)(0.0f, (std::min)(1.0f, state.damageTrail)) * 180.0f));
    int armQ   = static_cast<int>(roundf((std::max)(0.0f, (std::min)(1.0f, state.displayArmour)) * 100.0f));
    int pulseQ = (state.displayHealth <= 0.30f)
        ? static_cast<int>(roundf((0.5f + 0.5f * sinf(state.timeSec * 6.5f)) * 20.0f))
        : 0;

    uint32_t key = (static_cast<uint32_t>(hpQ) << 22) ^
                   (static_cast<uint32_t>(trQ) << 13) ^
                   (static_cast<uint32_t>(armQ) << 6) ^
                   static_cast<uint32_t>(pulseQ);

    if (m_healthRingTex && key == m_lastRingKey) return;
    m_lastRingKey = key;

    const int sz = 256;
    Bitmap bmp(sz, sz, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeHighQuality);
    g.SetCompositingQuality(CompositingQualityHighQuality);
    g.Clear(Color(0, 0, 0, 0));

    const float cx = sz * 0.5f;
    const float cy = sz * 0.5f;
    const float r  = 96.0f; // main ring radius

    // Subtle radial vignette behind weapon and ammo
    {
        float bgR = r + 6.0f;
        GraphicsPath bgPath;
        bgPath.AddEllipse(cx - bgR, cy - bgR, bgR * 2.0f, bgR * 2.0f);
        PathGradientBrush pgb(&bgPath);
        pgb.SetCenterColor(Color(110, 4, 6, 9));
        Color surr[1] = { Color(0, 4, 6, 9) };
        int cnt = 1;
        pgb.SetSurroundColors(surr, &cnt);
        g.FillPath(&pgb, &bgPath);
    }

    // 2. Thin delicate RE4R perimeter ring around the bottom & left (+62 deg clockwise to +215 deg)
    // GDI+ angles: 0=right, 90=bottom, 180=left, 270=-90=top, positive sweep = clockwise
    {
        Pen thinRing(Color(155, 215, 220, 226), 2.4f);
        g.DrawArc(&thinRing, cx - r, cy - r, r * 2.0f, r * 2.0f, 62.0f, 152.0f);
    }

    // 3. RE4 Remake Right-Side Health Arc:
    // Sweeps from top-right (-78 deg = 282 deg) clockwise down to bottom-right (+62 deg) => 140 deg span
    const float arcTopDeg    = -78.0f;
    const float arcBottomDeg =  62.0f;
    const float arcSpan      = arcBottomDeg - arcTopDeg; // 140 deg
    const float arcThick     = 11.5f;

    // Dark translucent background track for empty health
    {
        Pen trackPen(Color(65, 190, 205, 190), arcThick);
        g.DrawArc(&trackPen, cx - r, cy - r, r * 2.0f, r * 2.0f, arcTopDeg, arcSpan);
    }

    // Damage trail (lag bar when taking damage)
    float hpRatio    = static_cast<float>(hpQ) / 180.0f;
    float trailRatio = static_cast<float>(trQ) / 180.0f;
    if (trailRatio > hpRatio + 0.005f) {
        float trailStart = arcBottomDeg - arcSpan * trailRatio;
        float trailSweep = arcSpan * (trailRatio - hpRatio);
        Pen trailPen(Color(185, cfg.colDamageTrail.r, cfg.colDamageTrail.g, cfg.colDamageTrail.b), arcThick);
        g.DrawArc(&trailPen, cx - r, cy - r, r * 2.0f, r * 2.0f, trailStart, trailSweep);
    }

    // Active Health Arc (fills UPWARDS from bottom-right tick +62 deg toward top-right -78 deg)
    if (hpRatio > 0.005f) {
        Color hpCol;
        if (hpRatio > 0.60f) {
            hpCol = Color(235, cfg.colHealthFine.r, cfg.colHealthFine.g, cfg.colHealthFine.b);
        } else if (hpRatio > 0.30f) {
            hpCol = Color(238, cfg.colHealthCaution.r, cfg.colHealthCaution.g, cfg.colHealthCaution.b);
        } else {
            float p = 0.72f + 0.28f * (static_cast<float>(pulseQ) / 20.0f);
            hpCol = Color(static_cast<BYTE>(245 * p), cfg.colHealthDanger.r, cfg.colHealthDanger.g, cfg.colHealthDanger.b);
        }
        float fillStart = arcBottomDeg - arcSpan * hpRatio;
        float fillSweep = arcSpan * hpRatio;
        Pen hpPen(hpCol, arcThick);
        g.DrawArc(&hpPen, cx - r, cy - r, r * 2.0f, r * 2.0f, fillStart, fillSweep);
    }

    // Bottom-right tick mark
    {
        float rad = arcBottomDeg * (PI / 180.0f);
        float c = cosf(rad), s = sinf(rad);
        float rIn  = r - arcThick * 0.62f;
        float rOut = r + arcThick * 0.85f;
        Pen tickPen(Color(235, 245, 248, 252), 2.8f);
        g.DrawLine(&tickPen, cx + c * rIn, cy + s * rIn, cx + c * rOut, cy + s * rOut);
    }

    // Optional armor arc
    float armRatio = static_cast<float>(armQ) / 100.0f;
    if (cfg.showArmorArc && armRatio > 0.005f) {
        float armR = r - 9.0f;
        const float armStart = 120.0f;
        const float armSpan  = 86.0f;
        Pen armTrack(Color(55, cfg.colArmorArc.r, cfg.colArmorArc.g, cfg.colArmorArc.b), 4.5f);
        g.DrawArc(&armTrack, cx - armR, cy - armR, armR * 2.0f, armR * 2.0f, armStart, armSpan);

        Pen armFill(Color(225, cfg.colArmorArc.r, cfg.colArmorArc.g, cfg.colArmorArc.b), 4.5f);
        armFill.SetStartCap(LineCapRound);
        armFill.SetEndCap(LineCapRound);
        g.DrawArc(&armFill, cx - armR, cy - armR, armR * 2.0f, armR * 2.0f, armStart, armSpan * armRatio);
    }

    UploadBitmapToTexture(m_device, bmp, m_healthRingTex);
}

void Renderer::Begin2D(IDirect3DDevice9* device, int screenW, int screenH) {
    m_device = device;
    if (m_stateBlock) {
        if (FAILED(m_stateBlock->Capture())) {
            m_stateBlock->Release();
            m_stateBlock = nullptr;
        }
    }
    if (!m_stateBlock) {
        if (SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &m_stateBlock)) && m_stateBlock) {
            m_stateBlock->Capture();
        }
    }

    D3DVIEWPORT9 fullVp{};
    fullVp.X = 0;
    fullVp.Y = 0;
    fullVp.Width  = static_cast<DWORD>(screenW);
    fullVp.Height = static_cast<DWORD>(screenH);
    fullVp.MinZ   = 0.0f;
    fullVp.MaxZ   = 1.0f;
    device->SetViewport(&fullVp);

    device->SetVertexShader(nullptr);
    device->SetPixelShader(nullptr);

    device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    device->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    device->SetRenderState(D3DRS_LIGHTING, FALSE);
    device->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    device->SetRenderState(D3DRS_VERTEXBLEND, D3DVBF_DISABLE);
    device->SetRenderState(D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE);
    device->SetRenderState(D3DRS_POINTSPRITEENABLE, FALSE);
    device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
    device->SetRenderState(D3DRS_DEPTHBIAS, 0);
    device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
    device->SetRenderState(D3DRS_ZENABLE, FALSE);
    device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device->SetRenderState(D3DRS_FOGENABLE, FALSE);
    device->SetRenderState(D3DRS_CLIPPING, FALSE);
    device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
    device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    device->SetRenderState(D3DRS_COLORWRITEENABLE,
        D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
    device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
    device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

    device->SetTexture(1, nullptr);
    device->SetTexture(2, nullptr);
    device->SetTexture(3, nullptr);
    device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

    device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
    device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
    device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

void Renderer::End2D(IDirect3DDevice9* device) {
    if (m_stateBlock) {
        m_stateBlock->Apply();
    }
    (void)device;
}

void Renderer::DrawRect(float x, float y, float w, float h, D3DCOLOR color) {
    DrawRectGradientV(x, y, w, h, color, color);
}

void Renderer::DrawRectGradientV(float x, float y, float w, float h, D3DCOLOR topColor, D3DCOLOR bottomColor) {
    Vertex2D v[4] = {
        { x - 0.5f,     y - 0.5f,     0.0f, 1.0f, topColor },
        { x + w - 0.5f, y - 0.5f,     0.0f, 1.0f, topColor },
        { x - 0.5f,     y + h - 0.5f, 0.0f, 1.0f, bottomColor },
        { x + w - 0.5f, y + h - 0.5f, 0.0f, 1.0f, bottomColor }
    };
    m_device->SetTexture(0, nullptr);
    m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    m_device->SetFVF(FVF_2D);
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vertex2D));
}

void Renderer::DrawRectOutline(float x, float y, float w, float h, float t, D3DCOLOR color) {
    DrawRect(x, y, w, t, color);
    DrawRect(x, y + h - t, w, t, color);
    DrawRect(x, y + t, t, h - 2.0f * t, color);
    DrawRect(x + w - t, y + t, t, h - 2.0f * t, color);
}

void Renderer::DrawTexturedQuad(IDirect3DTexture9* tex, float x, float y, float w, float h, D3DCOLOR tint) {
    if (!tex) return;
    VertexTex2D v[4] = {
        { x - 0.5f,     y - 0.5f,     0.0f, 1.0f, tint, 0.0f, 0.0f },
        { x + w - 0.5f, y - 0.5f,     0.0f, 1.0f, tint, 1.0f, 0.0f },
        { x - 0.5f,     y + h - 0.5f, 0.0f, 1.0f, tint, 0.0f, 1.0f },
        { x + w - 0.5f, y + h - 0.5f, 0.0f, 1.0f, tint, 1.0f, 1.0f }
    };
    m_device->SetTexture(0, tex);
    m_device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    m_device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    m_device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    m_device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    m_device->SetFVF(FVF_TEX2D);
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(VertexTex2D));
    m_device->SetTexture(0, nullptr);
}

void Renderer::DrawIconFitted(const IconTexture* icon, float cx, float cy, float maxW, float maxH, D3DCOLOR tint) {
    if (!icon || !icon->texture || icon->width <= 0 || icon->height <= 0) return;
    float scaleW = maxW / static_cast<float>(icon->width);
    float scaleH = maxH / static_cast<float>(icon->height);
    float sc = (std::min)(scaleW, scaleH);
    float dw = icon->width * sc;
    float dh = icon->height * sc;
    DrawTexturedQuad(icon->texture, cx - dw * 0.5f, cy - dh * 0.5f, dw, dh, tint);
}

const TextTexture* Renderer::GetTextTexture(const std::wstring& text, int fontSizePx, bool bold) {
    if (text.empty() || !m_device) return nullptr;

    std::wstring key = text + L"|" + std::to_wstring(fontSizePx) + L"|" + (bold ? L"B" : L"R");
    auto it = m_textCache.find(key);
    if (it != m_textCache.end()) {
        return &it->second;
    }

    if (m_textCache.size() > 360) {
        for (auto& kv : m_textCache) {
            if (kv.second.texture) kv.second.texture->Release();
        }
        m_textCache.clear();
    }

    // Configured HUD font (default Bahnschrift, fallback Segoe UI)
    FontFamily customFam(m_fontName.c_str());
    FontFamily segoe(L"Segoe UI");
    const FontFamily* activeFamily = (customFam.GetLastStatus() == Ok) ? &customFam : &segoe;
    FontStyle style = bold ? FontStyleBold : FontStyleRegular;
    Font font(activeFamily, static_cast<REAL>(fontSizePx), style, UnitPixel);

    Bitmap measureBmp(1, 1, PixelFormat32bppARGB);
    Graphics measureG(&measureBmp);
    measureG.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    RectF bounds;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsMeasureTrailingSpaces);
    measureG.MeasureString(text.c_str(), -1, &font, PointF(0, 0), &fmt, &bounds);

    int w = static_cast<int>(ceilf(bounds.Width)) + 8;
    int h = static_cast<int>(ceilf(bounds.Height)) + 6;
    if (w < 4) w = 4;
    if (h < 4) h = 4;

    Bitmap bmp(w, h, PixelFormat32bppARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0, 0, 0, 0));

    // Subtle soft drop shadow for clean legibility over bright sand/sky
    SolidBrush shadowBrush(Color(185, 0, 0, 0));
    g.DrawString(text.c_str(), -1, &font, PointF(3.5f, 3.0f), &fmt, &shadowBrush);

    SolidBrush whiteBrush(Color(255, 255, 255, 255));
    g.DrawString(text.c_str(), -1, &font, PointF(2.5f, 2.0f), &fmt, &whiteBrush);

    IDirect3DTexture9* tex = nullptr;
    if (!UploadBitmapToTexture(m_device, bmp, tex)) return nullptr;

    TextTexture tt{ tex, w, h };
    auto res = m_textCache.emplace(key, tt);
    return &res.first->second;
}

void Renderer::DrawTextString(const std::wstring& text, float x, float y, int fontSizePx, bool bold, D3DCOLOR color, int alignH) {
    const TextTexture* tt = GetTextTexture(text, fontSizePx, bold);
    if (!tt || !tt->texture) return;
    float drawX = x;
    if (alignH == 1) drawX -= tt->width * 0.5f;
    else if (alignH == 2) drawX -= static_cast<float>(tt->width);
    DrawTexturedQuad(tt->texture, drawX, y, static_cast<float>(tt->width), static_cast<float>(tt->height), color);
}

void Renderer::DrawWeaponCross(int screenW, int screenH, float s, const ModConfig& cfg, const HudState& state) {
    if (state.crossAlpha <= 0.01f) return;
    float alpha = state.crossAlpha;

    // Position matching RE4 Remake (center-right)
    float cx = screenW * 0.72f + cfg.crossOffsetX * s;
    float cy = screenH * 0.54f + cfg.crossOffsetY * s;

    // Wider, sleeker RE4 Remake slot proportions (~2.06:1)
    float slotW      = 132.0f * s;
    float slotH      = 64.0f * s;
    float gap        = 8.0f * s;
    float centerSize = 62.0f * s; // 128px texture drawn at 62px (ring radius ~23.2px)
    float innerDistX = centerSize * 0.45f + gap + slotW * 0.5f;
    float innerDistY = centerSize * 0.45f + gap + slotH * 0.5f;

    struct Pos { float x, y; };
    Pos slotCenters[8] = {
        { cx,                                  cy - innerDistY },                   // 1: Top-Inner
        { cx - innerDistX,                     cy },                                // 2: Left-Inner
        { cx,                                  cy + innerDistY },                   // 3: Bottom-Inner
        { cx + innerDistX,                     cy },                                // 4: Right-Inner
        { cx,                                  cy - innerDistY - slotH - gap },     // 5: Top-Outer
        { cx - innerDistX - slotW - gap,       cy },                                // 6: Left-Outer
        { cx,                                  cy + innerDistY + slotH + gap },     // 7: Bottom-Outer
        { cx + innerDistX + slotW + gap,       cy }                                 // 8: Right-Outer
    };

    // Draw anti-aliased RE4R Center Mouse Circle with directional highlight
    int mouseDir = (state.selectedArm >= 0 && state.selectedArm < 4) ? state.selectedArm : 4;
    if (m_mouseTex[mouseDir]) {
        DrawTexturedQuad(m_mouseTex[mouseDir],
            cx - centerSize * 0.5f, cy - centerSize * 0.5f,
            centerSize, centerSize,
            MakeColor(static_cast<int>(255 * alpha), 255, 255, 255));
    }

    // Page indicator dots when carrying more than 8 weapons
    if (state.totalPages > 1) {
        float dotW = 5.0f * s;
        float dotGap = 6.0f * s;
        float dotsTotalW = dotW * 2.0f + dotGap;
        float dotStartX = cx - dotsTotalW * 0.5f;
        float dotY = cy + centerSize * 0.34f;
        for (int p = 0; p < 2; ++p) {
            bool activeP = (p == state.currentPage);
            D3DCOLOR dotCol = activeP
                ? MakeColor(static_cast<int>(240 * alpha), cfg.colSelectedGlow.r, cfg.colSelectedGlow.g, cfg.colSelectedGlow.b)
                : MakeColor(static_cast<int>(85 * alpha), 195, 200, 210);
            DrawRect(dotStartX + p * (dotW + dotGap), dotY, dotW, dotW, dotCol);
        }
    }

    // Pass 0: Unselected slots | Pass 1: Selected slot on top (so soft bloom overlaps cleanly)
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 8; ++i) {
            const HudSlotInfo& slot = state.slots[i];
            bool isSel = slot.isSelected;
            if ((pass == 0 && isSel) || (pass == 1 && !isSel)) continue;

            float sx = slotCenters[i].x - slotW * 0.5f;
            float sy = slotCenters[i].y - slotH * 0.5f;

            if (isSel && m_slotGlowTex) {
                // Draw pre-rendered GDI+ soft bloom + dark smoky interior + crisp white border
                // Texture is 256x160 with inner rect at (36, 32) size (184x96)
                float scaleX = slotW / 184.0f;
                float scaleY = slotH / 96.0f;
                float drawW  = 256.0f * scaleX;
                float drawH  = 160.0f * scaleY;
                float drawX  = sx - 36.0f * scaleX;
                float drawY  = sy - 32.0f * scaleY;
                DrawTexturedQuad(m_slotGlowTex, drawX, drawY, drawW, drawH,
                    MakeColor(static_cast<int>(255 * alpha), 255, 255, 255));
            } else {
                // Deep dark translucent RE4R glass box (configurable opacity!)
                int topA = static_cast<int>(245.0f * cfg.slotOpacity * alpha);
                int botA = static_cast<int>(255.0f * cfg.slotOpacity * alpha);
                DrawRectGradientV(sx, sy, slotW, slotH,
                    MakeColor(topA, 8, 9, 12),
                    MakeColor(botA, 4, 5, 8));
                // Razor-thin subtle gray border
                DrawRectOutline(sx, sy, slotW, slotH, 1.0f,
                    MakeColor(static_cast<int>(58 * alpha), 220, 224, 230));
            }

            // Top-left key number badge:
            // Page 1 shows 1..8 | Page 2 shows 9, 0, -, = on the 4 inner slots (no duplicate 1..8!)
            std::wstring badgeLabel;
            if (state.currentPage == 0) {
                badgeLabel = std::to_wstring(i + 1);
            } else if (i < 4) {
                static const wchar_t* p2Labels[4] = { L"9", L"0", L"-", L"=" };
                badgeLabel = p2Labels[i];
            }

            if (!badgeLabel.empty()) {
                float badgeSize = 15.0f * s;
                float bx = sx + 3.0f * s;
                float by = sy + 3.0f * s;
                DrawRect(bx, by, badgeSize, badgeSize, MakeColor(static_cast<int>(175 * alpha), 6, 7, 10));
                DrawRectOutline(bx, by, badgeSize, badgeSize, 1.0f,
                    MakeColor(static_cast<int>((isSel ? 185 : 80) * alpha), 215, 220, 226));
                DrawTextString(badgeLabel, bx + badgeSize * 0.5f, by - 1.5f * s,
                    (std::max)(10, static_cast<int>(11.5f * s)), false,
                    MakeColor(static_cast<int>((isSel ? 245 : 165) * alpha), 232, 236, 240), 1);
            }

            // Weapon icon & ammo
            if (slot.hasWeapon) {
                const IconTexture* icon = m_icons.GetWeaponIcon(slot.weaponId, slot.gtaSlot);
                int iconAlpha = static_cast<int>((isSel ? 250 : 145) * alpha);
                D3DCOLOR iconTint = isSel
                    ? MakeColor(iconAlpha, 255, 255, 255)
                    : MakeColor(iconAlpha, 195, 200, 208);

                DrawIconFitted(icon, slotCenters[i].x, slotCenters[i].y - 3.0f * s,
                    slotW * 0.66f, slotH * 0.60f, iconTint);

                // Ammo readout in bottom-right corner
                if (!GtaSA::IsMeleeOrUnarmed(slot.weaponId, slot.gtaSlot)) {
                    int ammoFont = (std::max)(11, static_cast<int>(14.5f * s));
                    float ay = sy + slotH - ammoFont - 6.0f * s;
                    float ax = sx + slotW - 6.0f * s;

                    if (GtaSA::IsSingleCountWeapon(slot.weaponId, slot.gtaSlot)) {
                        std::wstring cnt = std::to_wstring(slot.totalAmmo);
                        D3DCOLOR col = (slot.totalAmmo == 0)
                            ? MakeColor(static_cast<int>(240 * alpha), cfg.colAmmoEmpty.r, cfg.colAmmoEmpty.g, cfg.colAmmoEmpty.b)
                            : MakeColor(static_cast<int>((isSel ? 235 : 165) * alpha), cfg.colAmmoReserve.r, cfg.colAmmoReserve.g, cfg.colAmmoReserve.b);
                        DrawTextString(cnt, ax, ay, ammoFont, isSel, col, 2);
                    } else {
                        uint32_t reserve = (slot.totalAmmo >= slot.ammoInClip)
                            ? (slot.totalAmmo - slot.ammoInClip) : 0;
                        std::wstring resStr  = L"/" + std::to_wstring(reserve);
                        std::wstring clipStr = std::to_wstring(slot.ammoInClip);

                        const TextTexture* resTex = GetTextTexture(resStr, ammoFont, false);
                        float resW = resTex ? static_cast<float>(resTex->width) : 20.0f * s;

                        D3DCOLOR resCol = MakeColor(static_cast<int>((isSel ? 210 : 145) * alpha),
                            cfg.colAmmoReserve.r, cfg.colAmmoReserve.g, cfg.colAmmoReserve.b);
                        DrawTextString(resStr, ax, ay, ammoFont, false, resCol, 2);

                        D3DCOLOR clipCol;
                        if (slot.ammoInClip == 0) {
                            clipCol = MakeColor(static_cast<int>(245 * alpha), cfg.colAmmoEmpty.r, cfg.colAmmoEmpty.g, cfg.colAmmoEmpty.b);
                        } else if (isSel) {
                            clipCol = MakeColor(static_cast<int>(250 * alpha), cfg.colAmmoClip.r, cfg.colAmmoClip.g, cfg.colAmmoClip.b);
                        } else {
                            clipCol = MakeColor(static_cast<int>(165 * alpha), cfg.colAmmoClip.r, cfg.colAmmoClip.g, cfg.colAmmoClip.b);
                        }
                        DrawTextString(clipStr, ax - resW + 4.0f * s, ay, ammoFont, true, clipCol, 2);
                    }
                }
            }
        }
    }
}

void Renderer::DrawHealthHUD(int screenW, int screenH, float s, const ModConfig& cfg, const HudState& state) {
    if (state.healthHudAlpha <= 0.01f) return;
    float alpha = state.healthHudAlpha;

    UpdateHealthRingTexture(state, cfg);

    // Bottom-right aligned with GTA SA radar height
    float cx = screenW - 104.0f * s + cfg.healthOffsetX * s;
    float cy = screenH - 96.0f * s + cfg.healthOffsetY * s;

    // Health ring & arcs
    float ringDrawSize = 156.0f * s;
    if (m_healthRingTex) {
        DrawTexturedQuad(m_healthRingTex,
            cx - ringDrawSize * 0.5f, cy - ringDrawSize * 0.5f,
            ringDrawSize, ringDrawSize,
            MakeColor(static_cast<int>(255 * alpha), 255, 255, 255));
    }

    // Center Equipped Weapon Icon
    const IconTexture* activeIcon = m_icons.GetWeaponIcon(state.activeWeaponId, state.activeGtaSlot);
    DrawIconFitted(activeIcon, cx - 2.0f * s, cy - 12.0f * s, 68.0f * s, 34.0f * s,
        MakeColor(static_cast<int>(248 * alpha), 255, 255, 255));

    // Center Ammo Display (matching RE4R's large mint-green clip + smaller gray /reserve)
    if (!GtaSA::IsMeleeOrUnarmed(state.activeWeaponId, state.activeGtaSlot)) {
        int bigFont   = (std::max)(16, static_cast<int>(25.0f * s));
        int smallFont = (std::max)(11, static_cast<int>(15.0f * s));
        float ammoY   = cy + 12.0f * s;

        if (GtaSA::IsSingleCountWeapon(state.activeWeaponId, state.activeGtaSlot)) {
            std::wstring cnt = std::to_wstring(state.activeTotal);
            D3DCOLOR col = (state.activeTotal == 0)
                ? MakeColor(static_cast<int>(245 * alpha), cfg.colAmmoEmpty.r, cfg.colAmmoEmpty.g, cfg.colAmmoEmpty.b)
                : MakeColor(static_cast<int>(248 * alpha), cfg.colAmmoClip.r, cfg.colAmmoClip.g, cfg.colAmmoClip.b);
            DrawTextString(cnt, cx - 2.0f * s, ammoY, bigFont, true, col, 1);
        } else {
            uint32_t reserve = (state.activeTotal >= state.activeClip)
                ? (state.activeTotal - state.activeClip) : 0;
            std::wstring clipStr = std::to_wstring(state.activeClip);
            std::wstring resStr  = L"/" + std::to_wstring(reserve);

            const TextTexture* clipTex = GetTextTexture(clipStr, bigFont, true);
            const TextTexture* resTex  = GetTextTexture(resStr, smallFont, false);
            float clipW  = clipTex ? static_cast<float>(clipTex->width) : 22.0f * s;
            float resW   = resTex  ? static_cast<float>(resTex->width)  : 24.0f * s;
            float totalW = clipW + resW - 4.0f * s;
            float startX = cx - totalW * 0.5f;

            D3DCOLOR clipCol = (state.activeClip == 0)
                ? MakeColor(static_cast<int>(245 * alpha), cfg.colAmmoEmpty.r, cfg.colAmmoEmpty.g, cfg.colAmmoEmpty.b)
                : MakeColor(static_cast<int>(250 * alpha), cfg.colAmmoClip.r, cfg.colAmmoClip.g, cfg.colAmmoClip.b);

            DrawTextString(clipStr, startX, ammoY, bigFont, true, clipCol, 0);
            DrawTextString(resStr, startX + clipW - 4.0f * s, ammoY + (bigFont - smallFont) * 0.58f,
                smallFont, false, MakeColor(static_cast<int>(215 * alpha), cfg.colAmmoReserve.r, cfg.colAmmoReserve.g, cfg.colAmmoReserve.b), 0);

            if (state.activeState == 2) {
                int subFont = (std::max)(9, static_cast<int>(10.5f * s));
                DrawTextString(L"RELOAD", cx, ammoY + bigFont + 1.0f * s, subFont, false,
                    MakeColor(static_cast<int>(210 * alpha), 235, 210, 130), 1);
            }
        }
    }
}

void Renderer::DrawWantedHUD(int screenW, int screenH, float s, const ModConfig& cfg, const HudState& state) {
    (void)screenH;
    if (state.wantedAlpha <= 0.01f) return;
    float alpha = state.wantedAlpha;

    // Top-right sleek RE4 Remake threat bar (never collides with radar, cross, or health HUD)
    bool hasLabel     = !cfg.wantedLabel.empty();
    int  lblFont      = (std::max)(10, static_cast<int>(12.5f * s));
    float starSize    = 34.0f * s;
    float starStep    = 28.0f * s;
    float totalStarsW = starStep * 5.0f + starSize;
    float padX        = 14.0f * s;
    float labelW      = 0.0f;
    if (hasLabel) {
        const TextTexture* lblTex = GetTextTexture(cfg.wantedLabel, lblFont, true);
        labelW = (lblTex ? static_cast<float>(lblTex->width) : 54.0f * s) + 20.0f * s;
    }
    float panelW      = labelW + totalStarsW + padX * 2.0f;
    float panelH      = 38.0f * s;

    float rightX = screenW - 32.0f * s + cfg.wantedOffsetX * s;
    float topY   = 32.0f * s + cfg.wantedOffsetY * s;
    float leftX  = rightX - panelW;

    // Sleek dark translucent horizontal plate
    DrawRectGradientV(leftX, topY, panelW, panelH,
        MakeColor(static_cast<int>(165 * alpha), 12, 10, 14),
        MakeColor(static_cast<int>(195 * alpha), 6, 6, 9));

    // Subtle configurable accent line + thin top border
    float pulse = 0.65f + 0.35f * sinf(state.timeSec * 5.0f);
    DrawRect(leftX, topY, panelW, 1.0f, MakeColor(static_cast<int>(55 * alpha), 235, 225, 225));
    DrawRect(leftX, topY + panelH - (std::max)(1.5f, 2.0f * s), panelW, (std::max)(1.5f, 2.0f * s),
        MakeColor(static_cast<int>((145 + 75 * pulse) * alpha),
            cfg.colWantedAccent.r, cfg.colWantedAccent.g, cfg.colWantedAccent.b));

    // Left pulsing alert dot + optional custom label
    if (hasLabel) {
        float dotSize = 6.0f * s;
        float dotX = leftX + 12.0f * s;
        float dotY = topY + (panelH - dotSize) * 0.5f;
        DrawRect(dotX, dotY, dotSize, dotSize,
            MakeColor(static_cast<int>((160 + 95 * pulse) * alpha),
                cfg.colWantedAccent.r, cfg.colWantedAccent.g, cfg.colWantedAccent.b));

        DrawTextString(cfg.wantedLabel, dotX + dotSize + 7.0f * s, topY + (panelH - lblFont) * 0.5f - 2.0f * s,
            lblFont, true, MakeColor(static_cast<int>(215 * alpha), 232, 228, 232), 0);
    }

    // 6 Anti-Aliased Stars (left to right)
    float startStarX = leftX + padX + labelW;
    float starY      = topY + (panelH - starSize) * 0.5f;
    for (int i = 0; i < 6; ++i) {
        bool active = (i < state.wantedLevel);
        IDirect3DTexture9* tex = active ? m_starActiveTex : m_starInactiveTex;
        if (!tex) continue;

        float sx = startStarX + i * starStep;
        float aMult = active ? (0.86f + 0.14f * pulse) : 0.90f;
        DrawTexturedQuad(tex, sx, starY, starSize, starSize,
            MakeColor(static_cast<int>(255 * alpha * aMult), 255, 255, 255));
    }
}

void Renderer::Render(IDirect3DDevice9* device, int screenW, int screenH, const ModConfig& cfg, const HudState& state) {
    if (!device || screenW <= 0 || screenH <= 0) return;
    if (device->TestCooperativeLevel() != D3D_OK) return;

    if (!m_slotGlowTex || !m_mouseTex[4]) {
        BuildStaticTextures(cfg);
    }

    float baseScale = (static_cast<float>(screenH) / 1080.0f) * cfg.hudScale;
    if (!std::isfinite(baseScale) || baseScale < 0.45f) baseScale = 0.45f;

    Begin2D(device, screenW, screenH);
    if (cfg.enableHealthHUD)   DrawHealthHUD(screenW, screenH, baseScale, cfg, state);
    if (cfg.enableWeaponCross) DrawWeaponCross(screenW, screenH, baseScale, cfg, state);
    if (cfg.showWantedStars)   DrawWantedHUD(screenW, screenH, baseScale, cfg, state);
    End2D(device);
}
