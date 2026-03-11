//
// TileManager.h - Manages available wall-tile count display
//
#pragma once
#include "stdafx.h"

class CTileManager {
public:
    void*   m_vtable;           // offset 0  (vptr -> CTileManager::vftable)

    int     m_nSurfaceX;        // offset 8   (dword[2] = 445)
    int     m_nSurfaceY;        // offset 12  (dword[3] = 0)
    int     m_nSurfaceW;        // offset 16  (dword[4] = 42)
    int     m_nSurfaceH;        // offset 20  (dword[5] = 42)

    RECT    m_rcUpdate;         // offset 24  (dword[6..9] = {445,0,487,42})

    UINT    m_nTileCount;       // offset 40  (dword[10])
    UINT    m_nScoreAccum;      // offset 44  (dword[11])  accumulated score towards next bonus tile
    UINT    m_nBonusThreshold;  // offset 48  (dword[12] = 1600)

    CTileManager();

    HRESULT InitSurface();
    void    DrawToSurface();
    void    SetTiles(UINT nNewScore);
};
