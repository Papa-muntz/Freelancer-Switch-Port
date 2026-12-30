// Freelancer Decomp: a reimplementation of the Freelancer (2003) game client and engine,
// faithful to the behaviour of the original game.
// This file was reconstructed by reverse engineering the binaries of Freelancer 1.1,
// developed by Digital Anvil.
// Author: Giperion.

#include "loading_screen.h"

#include "client_frame_tick.h"   // BeginClientRenderFrame / EndClientRenderScene / Present...
#include "globals.h"             // RenderMgrFrameReady (FUN_00424cb0)
#include "ids_strings.h"         // GetIdsStringWWithRawFallback (FUN_004347e0)
#include "image.h"
#include "nn_ui_pulse.h"         // NnUiPulseIdleArgb (DAT_00679bb0)
#include "win3d.h"
#include "win3d_immediate.h"     // Win3DSetPipelineClearColor (FUN_004214d0)
#include "win3d_render.h"        // ClearWin3DBuffers (FUN_004215e0)
#include "win3d_renderables.h"   // UiOverlayPrepPipeline (FUN_00417f10)

#include "common_ini.h"
#include "common_timing.h"       // Timing

#ifdef FL_PORT
#include "DALib.h"
#include "fl_bitmap_font.h"
#include "render/IRenderPipeline.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
#endif

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingProgressBar, Field32c) == 0x32c,
              "LoadingProgressBar +0x32c");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingProgressBar, Phase) == 0x330,
              "LoadingProgressBar +0x330");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingProgressBar, Text) == 0x33c,
              "LoadingProgressBar +0x33c");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingProgressBar, Caption) == 0x340,
              "LoadingProgressBar +0x340");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingProgressBar, Bar) == 0x380,
              "LoadingProgressBar +0x380");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingScreen, Screen) == 0x04, "LoadingScreen +0x04");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingScreen, ResetTicks) == 0x10,
              "LoadingScreen +0x10");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingScreen, LastUpdateTicks) == 0x18,
              "LoadingScreen +0x18");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingScreen, bBeginEnd) == 0x20,
              "LoadingScreen +0x20");
#endif
#ifndef FL_PORT
static_assert(sizeof(void*) != 4 || offsetof(LoadingScreen, bDisabled) == 0x23,
              "LoadingScreen +0x23");
#endif

unsigned char G_LoadingScreenStarted = 0; // DAT_0067c3e0
int G_LoadingScreenUpdateCount = 0;       // DAT_0067c3f4
int G_LoadingScreenSkipCount = 0;         // DAT_0067c3f8

namespace
{
    // DAT_0067c3b8.
    LoadingScreen G_LoadingScreen;

#ifdef FL_PORT
    char G_LoadingStageText[160] = "Инициализация...";
    float G_LoadingProgress = 0.0f;
    bool G_LoadingIndeterminate = false;
    float G_LoadingPulsePhase = 0.0f;

    struct FLoadingOverlayVert
    {
        float X;
        float Y;
        float Z;
        uint32_t Color; // D3DCOLOR 0xAARRGGBB
        float U;
        float V;
    };

    constexpr unsigned int kLoadingOverlayFvf = 0x142u; // XYZ | DIFFUSE | TEX1

    void AppendOverlayRect(std::vector<FLoadingOverlayVert>& Verts,
                           float X0, float Y0, float X1, float Y1,
                           uint32_t TopColor, uint32_t BottomColor)
    {
        if (X1 <= X0 || Y1 <= Y0)
            return;
        FLoadingOverlayVert const V0 = {X0, Y0, 0.0f, TopColor, 0.0f, 0.0f};
        FLoadingOverlayVert const V1 = {X1, Y0, 0.0f, TopColor, 1.0f, 0.0f};
        FLoadingOverlayVert const V2 = {X1, Y1, 0.0f, BottomColor, 1.0f, 1.0f};
        FLoadingOverlayVert const V3 = {X0, Y1, 0.0f, BottomColor, 0.0f, 1.0f};
        Verts.push_back(V0);
        Verts.push_back(V1);
        Verts.push_back(V2);
        Verts.push_back(V0);
        Verts.push_back(V2);
        Verts.push_back(V3);
    }

    uint32_t DecodeUtf8Next(char const*& Ptr)
    {
        unsigned char const C0 = static_cast<unsigned char>(*Ptr);
        if (C0 == 0)
            return 0;
        ++Ptr;
        if (C0 < 0x80u)
            return C0;
        if ((C0 & 0xE0u) == 0xC0u && (*Ptr & 0xC0) == 0x80)
        {
            uint32_t const Cp = ((C0 & 0x1Fu) << 6) | (static_cast<unsigned char>(*Ptr) & 0x3Fu);
            ++Ptr;
            return Cp;
        }
        if ((C0 & 0xF0u) == 0xE0u && (Ptr[0] & 0xC0) == 0x80 && (Ptr[1] & 0xC0) == 0x80)
        {
            uint32_t const Cp = ((C0 & 0x0Fu) << 12) |
                                ((static_cast<unsigned char>(Ptr[0]) & 0x3Fu) << 6) |
                                (static_cast<unsigned char>(Ptr[1]) & 0x3Fu);
            Ptr += 2;
            return Cp;
        }
        return '?';
    }

    int CountUtf8Chars(char const* Text)
    {
        if (!Text)
            return 0;
        int Count = 0;
        char const* P = Text;
        while (*P != '\0')
        {
            DecodeUtf8Next(P);
            ++Count;
        }
        return Count;
    }

    void AppendOverlayText(std::vector<FLoadingOverlayVert>& Verts,
                           char const* Text, float X, float Y, float Scale,
                           uint32_t Color, float MaxRightX)
    {
        if (!Text || !*Text || Scale <= 0.0f)
            return;
        float CursorX = X;
        float const Advance = 8.0f * Scale + Scale;
        char const* P = Text;
        while (*P != '\0')
        {
            uint32_t const Cp = DecodeUtf8Next(P);
            if (Cp == 0)
                break;
            if (MaxRightX > 0.0f && CursorX + 8.0f * Scale > MaxRightX)
                break;
            uint8_t const* const Glyph = flfont::GetGlyph8x8(Cp);
            for (int Row = 0; Row < 8; ++Row)
            {
                uint8_t const Bits = Glyph[Row];
                if (Bits == 0)
                    continue;
                float const Py0 = Y + static_cast<float>(Row) * Scale;
                float const Py1 = Py0 + Scale;
                int Col = 0;
                while (Col < 8)
                {
                    if ((Bits & (0x80u >> Col)) == 0)
                    {
                        ++Col;
                        continue;
                    }
                    int RunEnd = Col + 1;
                    while (RunEnd < 8 && (Bits & (0x80u >> RunEnd)) != 0)
                        ++RunEnd;
                    AppendOverlayRect(Verts,
                                      CursorX + static_cast<float>(Col) * Scale, Py0,
                                      CursorX + static_cast<float>(RunEnd) * Scale, Py1,
                                      Color, Color);
                    Col = RunEnd;
                }
            }
            CursorX += Advance;
        }
    }

    void DrawPortLoadingOverlay()
    {
        IRenderPipeline* const Pipe = DALib::Pipeline;
        if (Pipe == nullptr)
            return;

        float const ScreenW = static_cast<float>(G_RenderSurfaceWidth > 0 ? G_RenderSurfaceWidth : 1280u);
        float const ScreenH = static_cast<float>(G_RenderSurfaceHeight > 0 ? G_RenderSurfaceHeight : 720u);
        float const UiScale = (ScreenH >= 960.0f) ? 3.0f : 2.0f;

        float const PanelW = std::floor(ScreenW * 0.74f);
        float const PanelX0 = std::floor((ScreenW - PanelW) * 0.5f);
        float const PanelX1 = PanelX0 + PanelW;

        float const BarH = std::floor(10.0f * UiScale);
        float const Pad = std::floor(10.0f * UiScale);
        float const TextH = 8.0f * UiScale;
        float const PanelH = Pad + TextH + std::floor(7.0f * UiScale) + BarH + Pad;
        float const PanelY1 = std::floor(ScreenH * 0.91f);
        float const PanelY0 = PanelY1 - PanelH;

        std::vector<FLoadingOverlayVert> Verts;
        Verts.reserve(2048);

        // Panel shadow & translucent dark NeuroNet frame
        AppendOverlayRect(Verts, PanelX0 + 3.0f, PanelY0 + 3.0f, PanelX1 + 3.0f, PanelY1 + 3.0f,
                          0x88000000u, 0x88000000u);
        AppendOverlayRect(Verts, PanelX0, PanelY0, PanelX1, PanelY1,
                          0xE007111Fu, 0xEC040A14u);
        float const Border = (UiScale >= 3.0f) ? 2.0f : 1.5f;
        uint32_t const BorderCol = 0xCC3C8EC9u;
        AppendOverlayRect(Verts, PanelX0, PanelY0, PanelX1, PanelY0 + Border, BorderCol, BorderCol);
        AppendOverlayRect(Verts, PanelX0, PanelY1 - Border, PanelX1, PanelY1, BorderCol, BorderCol);
        AppendOverlayRect(Verts, PanelX0, PanelY0, PanelX0 + Border, PanelY1, BorderCol, BorderCol);
        AppendOverlayRect(Verts, PanelX1 - Border, PanelY0, PanelX1, PanelY1, BorderCol, BorderCol);

        // Progress bar coordinates
        float const BarX0 = PanelX0 + Pad;
        float const BarX1 = PanelX1 - Pad;
        float const BarY1 = PanelY1 - Pad;
        float const BarY0 = BarY1 - BarH;

        // Track border & background
        AppendOverlayRect(Verts, BarX0, BarY0, BarX1, BarY1, 0xFF285F8Au, 0xFF1D4668u);
        float const InnerX0 = BarX0 + Border;
        float const InnerY0 = BarY0 + Border;
        float const InnerX1 = BarX1 - Border;
        float const InnerY1 = BarY1 - Border;
        AppendOverlayRect(Verts, InnerX0, InnerY0, InnerX1, InnerY1, 0xFF0A1424u, 0xFF0D1A2Eu);

        float const InnerW = std::max(0.0f, InnerX1 - InnerX0);
        if (G_LoadingIndeterminate)
        {
            float const SegW = InnerW * 0.28f;
            float const Travel = InnerW - SegW;
            float const T = 0.5f - 0.5f * std::cos(G_LoadingPulsePhase * 3.14159265f * 2.0f);
            float const FillX0 = InnerX0 + Travel * T;
            float const FillX1 = FillX0 + SegW;
            float const MidY = (InnerY0 + InnerY1) * 0.5f;
            AppendOverlayRect(Verts, FillX0, InnerY0, FillX1, MidY, 0xFF9AE8FFu, 0xFF43B3F0u);
            AppendOverlayRect(Verts, FillX0, MidY, FillX1, InnerY1, 0xFF43B3F0u, 0xFF1D74B8u);
        }
        else
        {
            float const Clamped = std::max(0.0f, std::min(1.0f, G_LoadingProgress));
            float const FillW = std::floor(InnerW * Clamped + 0.5f);
            if (FillW > 0.0f)
            {
                float const FillX1 = std::min(InnerX1, InnerX0 + FillW);
                float const MidY = (InnerY0 + InnerY1) * 0.5f;
                AppendOverlayRect(Verts, InnerX0, InnerY0, FillX1, MidY, 0xFF9AE8FFu, 0xFF43B3F0u);
                AppendOverlayRect(Verts, InnerX0, MidY, FillX1, InnerY1, 0xFF43B3F0u, 0xFF1D74B8u);
            }
        }

        // Percentage text on the right & stage text on the left
        float const TextY = PanelY0 + Pad;
        float MaxLeftTextX = BarX1;
        if (!G_LoadingIndeterminate)
        {
            int const Pct = static_cast<int>(std::max(0.0f, std::min(1.0f, G_LoadingProgress)) * 100.0f + 0.5f);
            char PctBuf[16];
            std::snprintf(PctBuf, sizeof(PctBuf), "%d%%", Pct);
            int const PctChars = CountUtf8Chars(PctBuf);
            float const PctW = static_cast<float>(PctChars) * (9.0f * UiScale);
            float const PctX = BarX1 - PctW;
            AppendOverlayText(Verts, PctBuf, PctX + 1.0f, TextY + 1.0f, UiScale, 0xAA000000u, BarX1 + 4.0f);
            AppendOverlayText(Verts, PctBuf, PctX, TextY, UiScale, 0xFF6AE2FFu, BarX1 + 4.0f);
            MaxLeftTextX = PctX - 12.0f * UiScale;
        }

        char const* const Stage = (G_LoadingStageText[0] != '\0') ? G_LoadingStageText : "Загрузка...";
        AppendOverlayText(Verts, Stage, BarX0 + 1.0f, TextY + 1.0f, UiScale, 0xAA000000u, MaxLeftTextX);
        AppendOverlayText(Verts, Stage, BarX0, TextY, UiScale, 0xFFEAF6FFu, MaxLeftTextX);

        Win3DPushProjection();
        Win3DSetOrtho2D();

        int SavedZEnable = 1;
        int SavedZWrite = 1;
        int SavedLighting = 1;
        int SavedCullMode = 3;
        int SavedAlphaTest = 0;
        int SavedFog = 0;
        int SavedBlend = 0;
        int SavedSrcBlend = 5;
        int SavedDstBlend = 6;
        void* SavedTex0 = nullptr;
        int SavedColorOp0 = 4;
        int SavedTexXform0 = 0;

        Pipe->GetRenderState(D3DRS_ZENABLE, &SavedZEnable);
        Pipe->GetRenderState(D3DRS_ZWRITEENABLE, &SavedZWrite);
        Pipe->GetRenderState(D3DRS_LIGHTING, &SavedLighting);
        Pipe->GetRenderState(D3DRS_CULLMODE, &SavedCullMode);
        Pipe->GetRenderState(D3DRS_ALPHATESTENABLE, &SavedAlphaTest);
        Pipe->GetRenderState(D3DRS_FOGENABLE, &SavedFog);
        Pipe->GetRenderState(D3DRS_ALPHABLENDENABLE, &SavedBlend);
        Pipe->GetRenderState(D3DRS_SRCBLEND, &SavedSrcBlend);
        Pipe->GetRenderState(D3DRS_DESTBLEND, &SavedDstBlend);
        Pipe->GetTextureStageTexture(0, &SavedTex0);
        Pipe->GetTextureStageState(0, 1, &SavedColorOp0);
        Pipe->GetTextureStageState(0, 24, &SavedTexXform0);

        float const Identity12[12] = {1.0f, 0.0f, 0.0f, 0.0f,
                                      0.0f, 1.0f, 0.0f, 0.0f,
                                      0.0f, 0.0f, 1.0f, 0.0f};
        Pipe->SetWorld(Identity12);
        Pipe->SetView(Identity12);

        Pipe->SetRenderState(D3DRS_ZENABLE, 0);
        Pipe->SetRenderState(D3DRS_ZWRITEENABLE, 0);
        Pipe->SetRenderState(D3DRS_LIGHTING, 0);
        Pipe->SetRenderState(D3DRS_CULLMODE, 1); // D3DCULL_NONE
        Pipe->SetRenderState(D3DRS_ALPHATESTENABLE, 0);
        Pipe->SetRenderState(D3DRS_FOGENABLE, 0);
        Pipe->SetRenderState(D3DRS_ALPHABLENDENABLE, 1);
        Pipe->SetRenderState(D3DRS_SRCBLEND, 5);
        Pipe->SetRenderState(D3DRS_DESTBLEND, 6);
        Pipe->SetTextureStageTexture(0, nullptr);
        Pipe->SetTextureStageState(0, 1, 1);
        Pipe->SetTextureStageState(0, 24, 0);

        Pipe->DrawPrimitive(D3DPT_TRIANGLELIST, kLoadingOverlayFvf, Verts.data(),
                            static_cast<unsigned int>(Verts.size()), nullptr);

        Pipe->SetTextureStageTexture(0, SavedTex0);
        Pipe->SetTextureStageState(0, 1, SavedColorOp0);
        Pipe->SetTextureStageState(0, 24, SavedTexXform0);
        Pipe->SetRenderState(D3DRS_SRCBLEND, SavedSrcBlend);
        Pipe->SetRenderState(D3DRS_DESTBLEND, SavedDstBlend);
        Pipe->SetRenderState(D3DRS_ALPHABLENDENABLE, SavedBlend);
        Pipe->SetRenderState(D3DRS_FOGENABLE, SavedFog);
        Pipe->SetRenderState(D3DRS_ALPHATESTENABLE, SavedAlphaTest);
        Pipe->SetRenderState(D3DRS_CULLMODE, SavedCullMode);
        Pipe->SetRenderState(D3DRS_LIGHTING, SavedLighting);
        Pipe->SetRenderState(D3DRS_ZWRITEENABLE, SavedZWrite);
        Pipe->SetRenderState(D3DRS_ZENABLE, SavedZEnable);

        Win3DPopProjection();
    }
#endif
}

// ---------------------------------------------------------------------------------------
// LoadingProgressBar
// ---------------------------------------------------------------------------------------

LoadingProgressBar::LoadingProgressBar()
{
    // 0x00578d9b..0x00578dd3 (after FUN_0059f860).
    Period = 3.0f;
    Bar = nullptr;
    Text = nullptr;
    G_LoadingScreenStarted = 0;
    Flags = static_cast<unsigned char>(Flags & 0xfe);
    Field32c = 0;
    Fraction = 0.0f;
}

LoadingProgressBar::~LoadingProgressBar()
{
    // FUN_00578e70: nothing of its own before WinControl's dtor.
}

bool LoadingProgressBar::Create(Win3D* NewParent, void* Data)
{
    // FUN_00578b70 (RET 8).
    float TextPosition[3] = {-0.095f, 0.0192f, 0.0f}; // 0xbdc28f5c, 0x3c9d4952, 0
    Text = CreateTextControl("LoadingProgressText", "PageHeader", TextPosition, nullptr, 0.2f,
                             0.04f, 2.0f, 0, 1, 0, 1); // FUN_005a0e30

    float BarPosition[3] = {0.0f, 0.0f, -1.0f};
    float BarHalfExtents[3] = {0.0f, 0.0f, 0.0f};
    float BarVector338[3] = {0.0f, 0.0f, 0.0f};
    Bar = CreateStaticControl("LoadingProgressBar", "Interface\\Intro\\objects\\FRONT_loadingbar.cmp",
                              BarPosition, nullptr, BarHalfExtents, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0,
                              BarVector338); // FUN_005a0db0

    SetOffset(0.0f, 0.0f, -1.0f); // slot 31

    // 0x00578c7e..0x00578c90: FUN_004347e0(DAT_0067eca8, 0x7c, +0x340, 0x20).
    GetIdsStringWWithRawFallback(0x7c, Caption, 0x20);
    if (Text != nullptr)
        Text->SetProperty(0x1d, reinterpret_cast<uintptr_t>(Caption), 0); // slot 42

    // FUN_004b5060, SETNZ on its bool.
    return Win3D::Create(NewParent, Data);
}

void LoadingProgressBar::Update()
{
    // LAB_00578cd0: shown (and active) only while the bar runs, then JMP FUN_005a17b0.
    if (G_LoadingScreenStarted != 0)
    {
        SetHiddenWithChildren(false); // FUN_005a0c30(0)
        Flags = static_cast<unsigned char>(Flags | 1);
    }
    else
    {
        SetHiddenWithChildren(true); // FUN_005a0c30(1)
        Flags = static_cast<unsigned char>(Flags & 0xfe);
    }
    Win3D::Update();
}

void LoadingProgressBar::UpdateInactive()
{
    // LAB_00578d10: re-activate once the bar runs, then slot 12 on every inactive child (the
    // next sibling read after the call) -- LAB_004682f0's loop, inlined.
    if (G_LoadingScreenStarted != 0)
    {
        SetHiddenWithChildren(false);
        Flags = static_cast<unsigned char>(Flags | 1);
    }
    Win3D::UpdateInactive();
}

void LoadingProgressBar::Draw()
{
    // FUN_00401e90: RET.
}

// ---------------------------------------------------------------------------------------
// LoadingScreen
// ---------------------------------------------------------------------------------------

LoadingScreen::LoadingScreen()
{
    // LAB_00579110.
    Screen = nullptr;
    bBeginEnd = 1;
    G_LoadingScreenStarted = 0;
    bClear = 1;
    bShowBar = 1;
    bDisabled = 0;
    ProgressBar = nullptr;
}

LoadingScreen::~LoadingScreen()
{
    // LAB_00579150: the screen's deleting dtor (slot 0 with 1); the pointer is not cleared.
    if (Screen != nullptr)
        delete Screen;
}

void LoadingScreen::Refresh()
{
    // FUN_00578e90.
    if (bDisabled != 0)
        return;

    long long const Now = Timing::read_ticks();
    if (G_LoadingScreenStarted == 0)
    {
        // 0x00578eb7..0x00578ee6: FCOMP 2.0 / TEST AH,0x41 / JNZ -- only more than two
        // seconds since the reset (unordered stays) starts the bar through slot 1.
        long long const SinceReset = Now - ResetTicks;
        if (Timing::seconds(SinceReset) > 2.0)
            Slot01();
        return;
    }

    // 0x00578eee..0x00578f38: the time since the last update, stored as a float for Update but
    // compared unrounded: FABS, FLD 0.05f (DAT_00615108), FCOMPP, TEST AH,5 / JP -- the update
    // runs only when 0.05 < |dt| (an unordered dt counts as skipped).
    long long const SinceUpdate = Now - LastUpdateTicks;
    double const Seconds = Timing::seconds(SinceUpdate);
    float const DeltaSeconds = static_cast<float>(Seconds);
    if (static_cast<double>(0.05f) < fabs(Seconds))
    {
        Update(DeltaSeconds);
        ++G_LoadingScreenUpdateCount;
    }
    else
    {
        ++G_LoadingScreenSkipCount;
    }
}

void LoadingScreen::Slot01()
{
    // LAB_00578f50.
    G_LoadingScreenStarted = 1;
    Update(-1.0f);
}

void LoadingScreen::Update(float DeltaSeconds)
{
    // FUN_00578f70 (RET 4).
    if (bDisabled != 0)
        return;
    LastUpdateTicks = Timing::read_ticks();
#ifdef FL_PORT
    if (bBeginEnd != 0)
    {
        if (!ClientAppIsActive() || !G_bRenderPostCreate)
            return;
        if (!BeginClientRenderFrame()) // FUN_00424f30
            return;
    }
    else if (!RenderMgrFrameReady()) // FUN_00424cb0
    {
        return;
    }
#else
    if (!RenderMgrFrameReady()) // FUN_00424cb0
        return;
    if (bBeginEnd != 0 && !BeginClientRenderFrame()) // FUN_00424f30
        return;
#endif

    if (Screen != nullptr)
    {
#ifdef FL_PORT
        // Clear first in case Screen failed to load or does not cover widescreen edges
        Win3DSetPipelineClearColor(0.02f, 0.04f, 0.08f, 1.0f);
        ClearWin3DBuffers(0x4100);
#endif
        Screen->Draw(); // slot 2
    }
#ifdef FL_PORT
    else if (bBeginEnd != 0 || bClear != 0)
    {
        Win3DSetPipelineClearColor(0.02f, 0.04f, 0.08f, 1.0f); // FUN_004214d0
        ClearWin3DBuffers(0x4100);                             // FUN_004215e0
    }
#else
    else if (bClear != 0)
    {
        Win3DSetPipelineClearColor(0.0f, 0.0f, 0.0f, 0.0f); // FUN_004214d0
        ClearWin3DBuffers(0x4100);                          // FUN_004215e0
    }
#endif

    if (ProgressBar != nullptr && bShowBar != 0 && G_LoadingScreenStarted != 0)
    {
        Win3DBeginDraw(); // FUN_0059e500
        LoadingProgressBar* const Bar = ProgressBar;
        // 0x00579003..0x00579015: FCOMP 0.0 / TEST AH,5 / JP -- a negative dt resets; zero,
        // positive and unordered advance.
        if (DeltaSeconds < 0.0f)
        {
            Bar->Phase = 0.0f;
            Bar->Fraction = 0.0f;
        }
        else
        {
            // 0x0057902d..0x00579069: the sum stays on the FPU stack; it is stored once, and
            // again after Period is subtracted while it is still above Period (TEST AH,0x41 /
            // JNZ leaves at <= or unordered).
            double const Period = static_cast<double>(Bar->Period);
            double Phase = static_cast<double>(DeltaSeconds) + static_cast<double>(Bar->Phase);
            Bar->Phase = static_cast<float>(Phase);
            if (Phase > Period)
            {
                do
                {
                    Phase -= Period;
                } while (Phase > Period);
                Bar->Phase = static_cast<float>(Phase);
            }
            // 0x00579073..0x00579090: FCOMP 1.0 / TEST AH,5 / JP -- dt when below 1.0, else
            // (and unordered) 1.0.
            Bar->Fraction = (DeltaSeconds < 1.0f) ? DeltaSeconds : 1.0f;
        }

        if (Bar->Bar != nullptr)
        {
            TickMaterialAnimationPlayback(Bar->Fraction); // FUN_0041b2e0
            Bar->Bar->Draw();                             // slot 13
        }
        if (Bar->Text != nullptr)
        {
            // 0x005790c8..0x005790ea: property 0x33 with a copy of DAT_00679bb0, then Draw.
            unsigned long Color = NnUiPulseIdleArgb();
            Bar->Text->SetProperty(0x33, reinterpret_cast<uintptr_t>(&Color), 1);
            Bar->Text->Draw();
        }
        Win3DEndDraw(); // FUN_0059e5a0
    }

#ifdef FL_PORT
    if (bShowBar != 0 && G_LoadingScreenStarted != 0)
    {
        if (DeltaSeconds > 0.0f)
        {
            G_LoadingPulsePhase += DeltaSeconds * 0.75f;
            if (G_LoadingPulsePhase > 1.0f)
                G_LoadingPulsePhase -= std::floor(G_LoadingPulsePhase);
        }
        DrawPortLoadingOverlay();
    }
#endif

    if (bBeginEnd != 0)
    {
        UiOverlayPrepPipeline();    // FUN_00417f10
        EndClientRenderScene();     // FUN_00425080
        PresentClientRenderFrame(); // FUN_00425140
    }
}

void LoadingScreen::CreateProgressBar()
{
    // FUN_00578d50: only once. operator new(0x384) + the inlined ctor (no failure path: a null
    // result is dereferenced at 0x00578de1).
    if (ProgressBar != nullptr)
        return;
    LoadingProgressBar* const Bar = new LoadingProgressBar();
    ProgressBar = Bar;
    Bar->Create(nullptr, nullptr); // slot 9
    // 0x00578df2..0x00578e2f: the inline name copy (<= 31 chars), then +0x10 = the same string.
    Bar->SetName("LoadingProgressBar");
    Bar->ClassName = "LoadingProgressBar";
}

LoadingScreen& GetLoadingScreen()
{
    return G_LoadingScreen;
}

void LoadingScreenCreateProgressBar()
{
    // FUN_00579170: JMP FUN_00578d50 on DAT_0067c3b8.
    G_LoadingScreen.CreateProgressBar();
}

void LoadingScreenRegister()
{
    // FUN_00579180.
    RegisterLoadingScreen(&G_LoadingScreen);
}

void LoadingScreenReset()
{
    // FUN_00579190.
    G_LoadingScreen.ResetTicks = Timing::read_ticks();
    G_LoadingScreenStarted = 0;
    G_LoadingScreen.bClear = 0;
    G_LoadingScreen.bShowBar = 1;
}

void LoadingScreenShutdown()
{
    // FUN_005791c0.
    if (G_LoadingScreen.Screen != nullptr)
        delete G_LoadingScreen.Screen; // slot 0 with 1
    G_LoadingScreen.Screen = nullptr;

    LoadingProgressBar* const Bar = G_LoadingScreen.ProgressBar;
    if (Bar != nullptr)
    {
        // FUN_0043d2a0 on every child (the next sibling read first), slot 10 Destroy, the
        // scalar deleting dtor. DAT_0067c3c0 keeps the dead pointer (not cleared).
        Win3D* Child = Bar->GetChildHead();
        while (Child != nullptr)
        {
            Win3D* const Next = Child->GetNextSibling();
            Win3DDeleteTree(Child);
            Child = Next;
        }
        Bar->Destroy();
        delete Bar;
    }
    G_LoadingScreen.bDisabled = 1;
}

bool LoadingScreenSetImage(char const* Path)
{
    // FUN_00579220 (cdecl).
    if (G_LoadingScreen.Screen != nullptr)
    {
        delete G_LoadingScreen.Screen;
        G_LoadingScreen.Screen = nullptr;
    }
    G_LoadingScreen.Screen = CreateImage(); // FUN_00565d90
    if (G_LoadingScreen.Screen != nullptr)
        return G_LoadingScreen.Screen->Load(Path); // slot 1
    return false;
}

void LoadingScreenReleaseImage()
{
    // FUN_00579260.
    if (G_LoadingScreen.Screen != nullptr)
    {
        delete G_LoadingScreen.Screen;
        G_LoadingScreen.Screen = nullptr;
    }
}

void LoadingScreenSetClear(unsigned char bValue)
{
    // FUN_00579280.
    G_LoadingScreen.bClear = bValue;
}

void LoadingScreenStart()
{
    // FUN_00579290: FUN_00578f70 called directly, not through slot 1.
    G_LoadingScreenStarted = 1;
    G_LoadingScreen.Update(-1.0f);
}

#ifdef FL_PORT
void LoadingScreenSetStatus(char const* StageText, float Progress01, bool bForcePresent)
{
    if (StageText != nullptr && StageText[0] != '\0')
    {
        std::strncpy(G_LoadingStageText, StageText, sizeof(G_LoadingStageText) - 1);
        G_LoadingStageText[sizeof(G_LoadingStageText) - 1] = '\0';
        for (char& Ch : G_LoadingStageText)
        {
            if (Ch == '\\')
                Ch = '/';
        }
    }

    if (Progress01 < 0.0f)
    {
        G_LoadingIndeterminate = true;
    }
    else
    {
        G_LoadingIndeterminate = false;
        G_LoadingProgress = std::max(0.0f, std::min(1.0f, Progress01));
    }

    if (G_LoadingScreen.bDisabled != 0)
        return;

    G_LoadingScreenStarted = 1;
    long long const Now = Timing::read_ticks();
    double const Elapsed = Timing::seconds(Now - G_LoadingScreen.LastUpdateTicks);
    if (bForcePresent || Elapsed >= 0.030 || Elapsed < 0.0)
    {
        float const Dt = (Elapsed > 0.0 && Elapsed < 0.5) ? static_cast<float>(Elapsed) : 0.033f;
        G_LoadingScreen.Update(Dt);
    }
}
#endif
