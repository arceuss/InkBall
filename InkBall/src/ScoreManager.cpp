//
// ScoreManager.cpp - CScoreManager implementation
// Manages score display: current score and hi-score
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "ScoreManager.h"
#include "Registry.h"

// ---------------------------------------------------------------------------
// CScoreManager constructor
// ---------------------------------------------------------------------------
CScoreManager::CScoreManager()
{
    m_vtable = nullptr;
    m_nSurfaceX = 104;
    m_nSurfaceY = 0;
    m_nSurfaceW = 341;
    m_nSurfaceH = 42;
    m_rcUpdate = { 104, 0, 445, 42 };
    m_nScore = 0;

    // Create the ScoreManager DDraw surface
    InitSurface();

    // Read hi-score from registry, default 5000
    BYTE buf[4];
    if (ReadRegValueDWORD(HKEY_CURRENT_USER,
                          L"SOFTWARE\\Microsoft\\Inkball",
                          L"HiScore", buf))
    {
        m_nHiScore = *(DWORD*)buf;
    }
    else
    {
        m_nHiScore = 5000;
    }
}

// ---------------------------------------------------------------------------
// InitSurface - create DirectDraw surface for score bar
// ---------------------------------------------------------------------------
HRESULT CScoreManager::InitSurface()
{
    if (!g_pDisplay) return E_FAIL;
    return g_pDisplay->CreateSurface(&g_pScoreManagerSurface, m_nSurfaceW, m_nSurfaceH);
}

// ---------------------------------------------------------------------------
// DrawToSurface - render current score and hi-score as digit sprites
// Original layout (right-to-left within the 341-pixel wide surface):
//   1. Background at (0,0)
//   2. Hi-score separator at (surfW-12, 13) from rect 133
//   3. Hi-score digits right-to-left, rects 123+digit, stepping by -9
//   4. Score separator at (lastX-9, 13) from rect 132
//   5. 20px gap
//   6. Current score indicator from rect 131
//   7. Score digits right-to-left, rects 111+digit, stepping by -9
//   8. Score icon at (lastX-9, 13) from rect 109
// ---------------------------------------------------------------------------
void CScoreManager::DrawToSurface()
{
    if (!g_pScoreManagerSurface || !g_pGamePiecesSurface) return;

    IDirectDrawSurface7* pDest = g_pScoreManagerSurface->GetDDrawSurface();
    IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
    if (!pDest || !pSrc) return;

    // Clear with score panel background (rect 107)
    RECT rcBg = { g_CBitmapRects[107].left, g_CBitmapRects[107].top,
                  g_CBitmapRects[107].right, g_CBitmapRects[107].bottom };
    RECT rcFull = { 0, 0, m_nSurfaceW, m_nSurfaceH };
    pDest->Blt(&rcFull, pSrc, &rcBg, DDBLT_WAIT, nullptr);

    // --- Render hi-score (right side) ---
    int xPos = m_nSurfaceW - 12;

    // Hi-score suffix/indicator (rect 133 = hi-score extra glyph)
    {
        RECT rcSep = { g_CBitmapRects[133].left, g_CBitmapRects[133].top,
                       g_CBitmapRects[133].right, g_CBitmapRects[133].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcSep, DDBLTFAST_WAIT);
    }

    // Hi-score digits (rects 123-132: digit 0-9)
    UINT hiScore = m_nHiScore;
    do {
        int digit = hiScore % 10;
        hiScore /= 10;
        xPos -= (int)dwTimeDigitWidth;
        int rectIdx = 123 + digit;
        RECT rcDigit = { g_CBitmapRects[rectIdx].left, g_CBitmapRects[rectIdx].top,
                         g_CBitmapRects[rectIdx].right, g_CBitmapRects[rectIdx].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcDigit, DDBLTFAST_WAIT);
    } while (hiScore > 0);

    // Score separator (rect 122 = hi-score blank/separator glyph)
    xPos -= (int)dwTimeDigitWidth;
    {
        RECT rcSep = { g_CBitmapRects[122].left, g_CBitmapRects[122].top,
                       g_CBitmapRects[122].right, g_CBitmapRects[122].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcSep, DDBLTFAST_WAIT);
    }

    // --- Render current score (left side, 20px gap) ---
    xPos -= 20;

    // Current score suffix/indicator (rect 121 = score extra glyph)
    {
        RECT rcInd = { g_CBitmapRects[121].left, g_CBitmapRects[121].top,
                       g_CBitmapRects[121].right, g_CBitmapRects[121].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcInd, DDBLTFAST_WAIT);
    }

    // Current score digits (rects 111-120: digit 0-9)
    UINT score = m_nScore;
    do {
        int digit = score % 10;
        score /= 10;
        xPos -= (int)dwTimeDigitWidth;
        int rectIdx = 111 + digit;
        RECT rcDigit = { g_CBitmapRects[rectIdx].left, g_CBitmapRects[rectIdx].top,
                         g_CBitmapRects[rectIdx].right, g_CBitmapRects[rectIdx].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcDigit, DDBLTFAST_WAIT);
    } while (score > 0);

    // Score prefix icon (rect 110 = score blank/prefix glyph)
    xPos -= (int)dwTimeDigitWidth;
    {
        RECT rcIcon = { g_CBitmapRects[110].left, g_CBitmapRects[110].top,
                        g_CBitmapRects[110].right, g_CBitmapRects[110].bottom };
        pDest->BltFast(xPos, (DWORD)dwTopDrawLoc, pSrc, &rcIcon, DDBLTFAST_WAIT);
    }

    AddDisplayUpdateRect(&m_rcUpdate);
}

// ---------------------------------------------------------------------------
// IncrementScore - add points and update hi-score if exceeded
// ---------------------------------------------------------------------------
void CScoreManager::IncrementScore(int nPoints)
{
    m_nScore += nPoints;

    // Update hi-score if surpassed
    if (m_nScore > m_nHiScore) {
        m_nHiScore = m_nScore;
        g_CRegistryManager.WriteHiScore(m_nHiScore);
    }

    DrawToSurface();
}
