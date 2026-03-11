//
// TileManager.cpp - CTileManager implementation
// Manages and displays the available-tiles count in the top bar
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "TileManager.h"

// ---------------------------------------------------------------------------
// CTileManager constructor
// ---------------------------------------------------------------------------
CTileManager::CTileManager()
{
    m_vtable = nullptr;
    m_nSurfaceX = 445;
    m_nSurfaceY = 0;
    m_nSurfaceW = 42;
    m_nSurfaceH = 42;
    m_rcUpdate = { 445, 0, 487, 42 };
    m_nTileCount = 0;
    m_nScoreAccum = 0;
    m_nBonusThreshold = TILE_BONUS_SCORE;

    // Create the TileManager DDraw surface
    InitSurface();
}

// ---------------------------------------------------------------------------
// InitSurface - create DirectDraw surface for tile counter
// ---------------------------------------------------------------------------
HRESULT CTileManager::InitSurface()
{
    if (!g_pDisplay) return E_FAIL;
    return g_pDisplay->CreateSurface(&g_pTileManagerSurface, m_nSurfaceW, m_nSurfaceH);
}

// ---------------------------------------------------------------------------
// DrawToSurface - render tile count as digits
// Digit rects: indices 134-143 (0-9), overflow symbol at 144
// ---------------------------------------------------------------------------
void CTileManager::DrawToSurface()
{
    if (!g_pTileManagerSurface || !g_pGamePiecesSurface) return;

    IDirectDrawSurface7* pDest = g_pTileManagerSurface->GetDDrawSurface();
    IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
    if (!pDest || !pSrc) return;

    // Clear with tile panel background (rect 108)
    RECT rcBg = { g_CBitmapRects[108].left, g_CBitmapRects[108].top,
                  g_CBitmapRects[108].right, g_CBitmapRects[108].bottom };
    pDest->Blt(nullptr, pSrc, &rcBg, 0, nullptr);

    UINT count = m_nTileCount;

    if (count > 99) {
        // Overflow: show special symbol (rect index 144) at (14, 18)
        int rectIdx = 144;
        RECT rcSym = { g_CBitmapRects[rectIdx].left, g_CBitmapRects[rectIdx].top,
                       g_CBitmapRects[rectIdx].right, g_CBitmapRects[rectIdx].bottom };
        pDest->BltFast(14, 18, pSrc, &rcSym, 0);
    } else {
        // Render digits right-to-left starting at x=14, y=18 (from decompiled)
        int xPos = 14;
        UINT val = count;
        do {
            int digit = val % 10;
            val /= 10;
            int rectIdx = 134 + digit;
            RECT rcDigit = { g_CBitmapRects[rectIdx].left, g_CBitmapRects[rectIdx].top,
                             g_CBitmapRects[rectIdx].right, g_CBitmapRects[rectIdx].bottom };
            pDest->BltFast(xPos, 18, pSrc, &rcDigit, 0);
            xPos -= 9;
        } while (val);
    }

    AddDisplayUpdateRect(&m_rcUpdate);
}

// ---------------------------------------------------------------------------
// SetTiles - accumulate score and award bonus tiles when threshold reached
// ---------------------------------------------------------------------------
void CTileManager::SetTiles(UINT nCurrentScore)
{
    // nCurrentScore = the player's current total score
    // m_nScoreAccum tracks how much score has been "processed" for tile awards
    // Original decompiled algorithm from CTileManager::SetTiles
    if (nCurrentScore == 0) {
        m_nScoreAccum = 0;
        return;
    }

    UINT delta = nCurrentScore - m_nScoreAccum;
    if (delta >= m_nBonusThreshold) {
        m_nTileCount += delta / m_nBonusThreshold;
        m_nScoreAccum = m_nBonusThreshold * (nCurrentScore / m_nBonusThreshold);
        DrawToSurface();
    }
}
