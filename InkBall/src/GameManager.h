//
// GameManager.h - CGameManager controls game state
//
#pragma once
#include "stdafx.h"

class CGameManager {
public:
    DWORD m_dwLastTickTime;  // offset 0  (dword 0)
    int   m_bBoardActive;    // offset 4  (dword 1)
    int   m_bIsPaused;       // offset 8  (dword 2)
    int   m_nLevelNumber;    // offset 12 (dword 3)
    int   m_nGameState;      // offset 16 (dword 4) 0=playing, 2=level-complete

    CGameManager(HWND hWnd);
    ~CGameManager();

    void LoadBoard(const BYTE* pBoardData, int nSize);
    void PerformGameUpdate();
    void DropWallTile(unsigned int x, unsigned int y);
};
