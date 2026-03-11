//
// TimeManager.h - Manages countdown timer display
//
#pragma once
#include "stdafx.h"
#include "BoardTile.h"

class CTimeManager : public CGameObject {
public:
    // The vptr is implicit via CGameObject inheritance (offset 0, 8 bytes on x64)

    int     m_nSurfaceX;        // offset 8   (dword[2] = 486)
    int     m_nSurfaceY;        // offset 12  (dword[3] = 0)
    int     m_nSurfaceW;        // offset 16  (dword[4] = 58)
    int     m_nSurfaceH;        // offset 20  (dword[5] = 42)

    RECT    m_rcUpdate;         // offset 24  (dword[6..9] = {486,0,544,42})

    int     m_nRemainingTimeMs; // offset 40  (dword[10], -1 = unlimited)
    UINT    m_nFlashElapsed;    // offset 44  (dword[11])
    UINT    m_nSecondAccum;     // offset 48  (dword[12]) 
    int     m_bVisible;         // offset 52  (dword[13], toggled for flash)
    int     m_bExpired;         // offset 56  (dword[14])
    int     m_bRunning;         // offset 60  (dword[15]) 

    CTimeManager();

    HRESULT InitSurface();
    void    Restore();
    void    SetTime(int nTimeMs);
    void    DrawToSurface();
    void    UpdateObject(int nDeltaMs) override;
};

// Global tracking for last-drawn time (optimisation to skip redundant redraws)
extern int dword_464ADC;

// Time digit cache - the 3 digit slots that track which bitmap rect was last drawn
extern int g_timeDigitCache[3]; // g_unk_4DA718..4DA724
