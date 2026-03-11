//
// ScoreManager.h - Manages score display bar
//
#pragma once
#include "stdafx.h"

class CScoreManager {
public:
    void*   m_vtable;       // offset 0  (vptr -> CScoreManager::vftable)

    // Surface position: where the score bar lives on-screen
    int     m_nSurfaceX;    // offset 8   (dword[2] = 104)
    int     m_nSurfaceY;    // offset 12  (dword[3] = 0)
    int     m_nSurfaceW;    // offset 16  (dword[4] = 341)
    int     m_nSurfaceH;    // offset 20  (dword[5] = 42)

    // Bounding rect for display update
    RECT    m_rcUpdate;     // offset 24  (dword[6..9] = {104,0,445,42})

    // Scores
    UINT    m_nHiScore;     // offset 40  (dword[10])
    UINT    m_nScore;       // offset 44  (dword[11])

    CScoreManager();

    HRESULT InitSurface();
    void    DrawToSurface();
    void    IncrementScore(int nPoints);
};
