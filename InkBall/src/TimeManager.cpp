//
// TimeManager.cpp - CTimeManager implementation
// Countdown timer display with flash/blink near expiry
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "TimeManager.h"

// ---------------------------------------------------------------------------
// CTimeManager constructor
// ---------------------------------------------------------------------------
CTimeManager::CTimeManager()
{
    m_nSurfaceX = 486;
    m_nSurfaceY = 0;
    m_nSurfaceW = 58;
    m_nSurfaceH = 42;
    m_rcUpdate = { 486, 0, 544, 42 };
    m_nRemainingTimeMs = -1;  // unlimited by default
    m_nFlashElapsed = 0;
    m_nSecondAccum = 0;
    m_bVisible = 1;
    m_bExpired = 0;
    m_bRunning = 0;

    // Create the TimeManager DDraw surface
    InitSurface();

    // Draw background panel (rect 109) onto surface at (0,0)
    // Original constructor does BltFast(0, 0, gamePieces, rect109, 0)
    if (g_pTimeManagerSurface && g_pGamePiecesSurface) {
        IDirectDrawSurface7* pDest = g_pTimeManagerSurface->GetDDrawSurface();
        IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
        if (pDest && pSrc) {
            RECT rcBg = { g_CBitmapRects[109].left, g_CBitmapRects[109].top,
                          g_CBitmapRects[109].right, g_CBitmapRects[109].bottom };
            pDest->BltFast(0, 0, pSrc, &rcBg, DDBLTFAST_WAIT);
        }
    }
}

// ---------------------------------------------------------------------------
// InitSurface - create DirectDraw surface for timer
// ---------------------------------------------------------------------------
HRESULT CTimeManager::InitSurface()
{
    if (!g_pDisplay) return E_FAIL;
    return g_pDisplay->CreateSurface(&g_pTimeManagerSurface, m_nSurfaceW, m_nSurfaceH);
}

// ---------------------------------------------------------------------------
// Restore - reset the timer display state
// Clears entire surface with background, then redraws all glyphs
// ---------------------------------------------------------------------------
void CTimeManager::Restore()
{
    m_nFlashElapsed = 0;
    m_nSecondAccum = 0;
    m_bVisible = 1;
    m_bExpired = 0;
    m_bRunning = 0;

    // Reset digit cache
    dword_464ADC = 0;
    g_timeDigitCache[0] = -1;
    g_timeDigitCache[1] = -1;
    g_timeDigitCache[2] = -1;

    // Clear entire surface with background panel (rect 109 = 58x42 panel bg)
    if (g_pTimeManagerSurface && g_pGamePiecesSurface) {
        IDirectDrawSurface7* pDest = g_pTimeManagerSurface->GetDDrawSurface();
        IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
        if (pDest && pSrc) {
            RECT rcBg = { g_CBitmapRects[109].left, g_CBitmapRects[109].top,
                          g_CBitmapRects[109].right, g_CBitmapRects[109].bottom };
            RECT rcFull = { 0, 0, m_nSurfaceW, m_nSurfaceH };
            pDest->Blt(&rcFull, pSrc, &rcBg, DDBLT_WAIT, nullptr);
        }
    }

    DrawToSurface();
}

// ---------------------------------------------------------------------------
// SetTime - set the countdown timer (in milliseconds)
// ---------------------------------------------------------------------------
void CTimeManager::SetTime(int nTimeMs)
{
    m_nRemainingTimeMs = nTimeMs;
    m_bExpired = 0;
    m_bVisible = 1;
    m_nFlashElapsed = 0;
    m_nSecondAccum = 0;
    dword_464ADC = 0;
    g_timeDigitCache[0] = -1;
    g_timeDigitCache[1] = -1;
    g_timeDigitCache[2] = -1;
    DrawToSurface();
}

// ---------------------------------------------------------------------------
// DrawToSurface - render time glyphs onto the timer surface (right to left)
// Original layout: right cap (rect 158), 3 digits, left cap (rect 145)
// Digit rects: 146-155 (visible 0-9), 157 (blank for flash), 156 (hourglass for unlimited)
// Drawing position starts at m_nSurfaceW - dwLeftDrawDif - 9 and moves left
// ---------------------------------------------------------------------------
void CTimeManager::DrawToSurface()
{
    if (!g_pTimeManagerSurface || !g_pGamePiecesSurface) return;

    IDirectDrawSurface7* pDest = g_pTimeManagerSurface->GetDDrawSurface();
    IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
    if (!pDest || !pSrc) return;

    // Starting X position (rightmost glyph), Y from global layout constant
    int xPos = m_nSurfaceW - (int)dwLeftDrawDif - 9;  // 58 - 3 - 9 = 46
    int yPos = (int)dwTopDrawLoc;                       // 13

    // 1) Draw right-side cap glyph (rect 158) at rightmost position
    {
        RECT rcCap = { g_CBitmapRects[158].left, g_CBitmapRects[158].top,
                       g_CBitmapRects[158].right, g_CBitmapRects[158].bottom };
        pDest->BltFast(xPos, yPos, pSrc, &rcCap, DDBLTFAST_WAIT);
    }

    // Convert ms to seconds
    int seconds = (m_nRemainingTimeMs >= 0) ? ((int)((unsigned int)m_nRemainingTimeMs / 1000u)) : 9999;

    if (seconds > 999) {
        // Unlimited/overflow: draw 3 hourglass symbols (rect 156) right to left
        for (int i = 0; i < 3; i++) {
            xPos -= 9;
            if (g_timeDigitCache[i] != 156) {
                RECT rcHourglass = { g_CBitmapRects[156].left, g_CBitmapRects[156].top,
                                     g_CBitmapRects[156].right, g_CBitmapRects[156].bottom };
                pDest->BltFast(xPos, yPos, pSrc, &rcHourglass, DDBLTFAST_WAIT);
                g_timeDigitCache[i] = 156;
            }
        }
    } else {
        // Normal countdown: draw 3 digits right to left (ones, tens, hundreds)
        int remaining = seconds;
        for (int i = 0; i < 3; i++) {
            int digit = remaining % 10;
            remaining /= 10;
            xPos -= (int)dwTimeDigitWidth;

            int rectIdx;
            if (m_bVisible) {
                rectIdx = 146 + digit;  // visible digit
            } else {
                rectIdx = 157;          // blank (flash off)
            }

            if (g_timeDigitCache[i] != rectIdx) {
                RECT rcDigit = { g_CBitmapRects[rectIdx].left, g_CBitmapRects[rectIdx].top,
                                 g_CBitmapRects[rectIdx].right, g_CBitmapRects[rectIdx].bottom };
                pDest->BltFast(xPos, yPos, pSrc, &rcDigit, DDBLTFAST_WAIT);
                g_timeDigitCache[i] = rectIdx;
            }
        }
    }

    // 3) Draw left-side cap (rect 145) at final position minus 9
    {
        RECT rcLeftCap = { g_CBitmapRects[145].left, g_CBitmapRects[145].top,
                           g_CBitmapRects[145].right, g_CBitmapRects[145].bottom };
        pDest->BltFast(xPos - 9, yPos, pSrc, &rcLeftCap, DDBLTFAST_WAIT);
    }

    AddDisplayUpdateRect(&m_rcUpdate);
}

// ---------------------------------------------------------------------------
// UpdateObject - per-frame countdown and flash/blink logic
// Rewritten to exactly match decompiled original logic
// ---------------------------------------------------------------------------
void CTimeManager::UpdateObject(int nDeltaMs)
{
    if (!m_bRunning) return;

    int bFlashToggled = 0;

    if (m_bExpired) {
        KillPlayer(0);
    }
    else {
        unsigned int remaining = (unsigned int)m_nRemainingTimeMs;
        if (remaining != (unsigned int)-1) {
            if (remaining > (unsigned int)nDeltaMs) {
                // Decrement timer
                remaining -= nDeltaMs;
                m_nRemainingTimeMs = (int)remaining;

                // Flash/blink zone: under 11 seconds (0x2AF8)
                if (remaining < 0x2AF8) {
                    m_nFlashElapsed += (UINT)nDeltaMs;
                    m_nSecondAccum += (UINT)nDeltaMs;

                    if (m_nFlashElapsed >= 0x14Du) {
                        m_nFlashElapsed = 0;
                        bFlashToggled = 1;
                        m_bVisible = (m_bVisible == 0) ? 1 : 0;
                    }
                    if (m_nSecondAccum >= 0x3E8u) {
                        m_nSecondAccum = 0;
                    }
                }
            }
            else {
                // Timer expired this frame
                m_nRemainingTimeMs = 0;
                m_bVisible = 1;
                remaining = 0;
            }
        }
    }

    // Redraw decision
    if ((unsigned int)m_nRemainingTimeMs >= 0x3E8u || m_bExpired) {
        m_bExpired = 0;
        if (bFlashToggled != 1 &&
            (unsigned int)m_nRemainingTimeMs / 0x3E8u == (unsigned int)dword_464ADC / 0x3E8u) {
            goto skip_draw;
        }
    }
    else {
        // Under 1 second: mark visible and expired
        m_bVisible = 1;
        m_bExpired = 1;
    }

    // Call DrawToSurface (virtual call in original)
    DrawToSurface();

skip_draw:
    dword_464ADC = m_nRemainingTimeMs;
}
