//
// GameBoard.h - CGameBoard manages the entire playing field
//
#pragma once
#include "stdafx.h"
#include "Display.h"
#include "BoardTile.h"
#include "Ball.h"
#include "BallManager.h"

// Forward declarations
class CScoreManager;
class CTileManager;
class CTimeManager;
class CInk;

//
// CGameBoard - The main game board (0x3B30 = 15152 bytes)
// Layout reconstructed from decompiled struct offset patterns
//
class CGameBoard {
public:
    // Update list for game objects
    int           m_nUpdateListCount;                         // offset 0
    int           m_pad4;
    CGameObject*  m_aUpdateList[MAX_UPDATE_OBJECTS];          // offset +8 (qword array)

    // Moving object list
    int           m_nMovingObjectCount;                       // offset +2408 (dword 602)
    int           m_pad2412;
    CMovingObject* m_aMovingObjects[MAX_MOVING_OBJECTS];      // offset +2416

    // Ball list
    CBall*        m_aBalls[MAX_BALLS];                        // offset +2928 ish (qword array at ~657)
    int           m_nBallCount;                               // offset +5248 (dword 1312)
    int           m_pad5252;

    // Tile grid
    CBoardTile*   m_aTiles[MAX_TILES];                        // offset +5768 (qword 721)

    // RL wall tracking list (used by ToggleRLWalls)
    CBoardTile*   m_aRLWalls[MAX_TILES];
    int           m_nRLWallCount;

    // Manager objects
    CBallManager*  m_pBallManager;                            // offset (qword 1888)
    CScoreManager* m_pScoreManager;                           // offset (qword 1889)
    CTileManager*  m_pTileManager;                            // offset (qword 1890)
    CTimeManager*  m_pTimeManager;                            // offset (qword 1891)
    HWND           m_hWnd;                                    // offset (qword 1892)
    CInk*          m_pInk;                                    // offset (qword 1893)

    // Display update dirty rects
    int            m_nDisplayUpdateRectCount;                  // offset (dword 2028)
    RECT           m_aDisplayUpdateRects[MAX_UPDATE_RECTS];

    // Board properties
    int            m_nBoardRight;                              // offset (dword 3764)
    int            m_nBoardBottom;                             // offset (dword 3765)
    int            m_nBoardLeft;                               // offset (dword 3766)
    int            m_nBoardTop;                                // offset (dword 3767)
    int            m_nNumCols;                                 // offset (dword 3768)
    int            m_nNumRows;                                 // offset (dword 3769)
    int            m_nBallSize;                                // offset (dword 3770)
    int            m_nTileSize;                                // offset (dword 3771)
    int            m_nActiveBallCount;                         // offset (dword 3772)
    int            m_pad3773;
    int            m_nRenderMode;                              // offset (dword 3774)
    int            m_nForceRedraw;                             // offset (dword 3185 - somewhere in update area)
    int            m_nBoardPixelWidth;                         // total pixel width of board
    int            m_nBoardPixelHeight;                        // total pixel height of board

    CGameBoard(HWND hWnd);
    ~CGameBoard();

    void     ResetBoard();
    void     AddDisplayUpdateRect(RECT* rc);
    void     AddGameObjectToUpdateList(CGameObject* obj);
    void     SetTile(CBoardTile* tile);
    CBoardTile* GetTile(int x, int y);
    CBoardTile* GetTileByIndices(int col, int row);
    HRESULT  BltBall(CBall* ball, IDirectDrawSurface7* surface);
    HRESULT  ShadowizeTile(CBoardTile* tile);
    void     AddBall(CBall* ball);
    void     RandomizeBallOrder();
    CBall*   GetBall(int index);
    BitmapRect* GetBitmapRect(int index);
    int      BallOnTile(CBoardTile* tile);
    BOOL     PointIntersectsWithTile(const POINT* pt, const CBall* ball);
    HRESULT  DisplayFrame(int fullRedraw, int forceActive);
    HRESULT  RestoreSurfaces();
    HRESULT  InitDirectDraw();
    HRESULT  BltBoardToInk(RECT* rc);
    HRESULT  CreateNewSurfaces();
    HRESULT  PerformUpdate(unsigned int deltaMs, int fullRedraw);
    void     Paint();
    void     QueryNewPallete();
    HRESULT  RedrawBoardBuffer();
};
