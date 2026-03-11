//
// Globals.h - Global variables and forward declarations for InkBall
//
#pragma once

#include "stdafx.h"
#include "resource.h"

typedef unsigned __int64 QWORD;

// Forward declarations
class CDisplay;
class CSurface;
class CGameBoard;
class CGameManager;
class CBall;
class CBallManager;
class CBoardTile;
class CInk;
class CScoreManager;
class CTileManager;
class CTimeManager;
struct CBitmapRects;

//
// BitmapRect: a RECT identifying a sprite region within the game pieces bitmap
//
struct BitmapRect {
    int left, top, right, bottom;
};

//
// BallPoint: used for collision detection around ball perimeter
//
struct BallPoint {
    int x, y;
};

//
// BoardCollection: indices into the flat IKL board data blob.
// Each board in the blob is prefixed with a 2-byte big-endian size.
// The offsets here point to the start of each board's 2-byte size prefix.
//
struct BoardCollection {
    int* pOffsets;   // array of byte offsets into g_BoardDataResource
    int  nCount;     // number of boards in this collection
};

//
// BOARDHIST: history entry for tracking previously-seen boards
//
struct BOARDHIST {
    int nBoardIndex;
};

// ---- Global variables ----
extern WCHAR           g_szAppName[];
extern double          dSizeFactor;
extern HINSTANCE       g_hInst;
extern HWND            g_hWnd;
extern CDisplay*       g_pDisplay;
extern CGameBoard*     g_pCGameBoard;
extern CGameManager*   g_pCGameManager;
extern CSurface*       g_pGamePiecesSurface;
extern CSurface*       g_pBallManagerSurface;
extern CSurface*       g_pScoreManagerSurface;
extern CSurface*       g_pTileManagerSurface;
extern CSurface*       g_pTimeManagerSurface;
extern BitmapRect      g_CBitmapRects[NUM_BITMAP_RECTS];
extern UINT            iLastChecked;
extern int             g_fMouseInside;
extern int             g_fLastPauseFromMenu;
extern BYTE            BoardData[];
extern int             iBoardSizeBytes;
extern unsigned int    dwLeftDrawDif;
extern unsigned int    dwTopDrawLoc;
extern unsigned int    dwTimeDigitWidth;
extern int             dword_464AD8;

// Global board/level management data
#define BOARD_DATA_MAX_SIZE  335876
extern BYTE            g_BoardDataResource[];
extern BYTE            g_pLastLoadedLevel[];
extern int             g_nLastLoadedLevelSize;

// Board collection arrays  
extern BoardCollection g_aBeginnerBoards;
extern BoardCollection g_aBeginnerBonusBoards;
extern BoardCollection g_aNoviceBoards;
extern BoardCollection g_aNoviceBonusBoards;
extern BoardCollection g_aIntermediateBoards;
extern BoardCollection g_aIntermediateBonusBoards;
extern BoardCollection g_aAdvancedBoards;
extern BoardCollection g_aAdvancedBonusBoards;
extern BoardCollection g_aExpertBoards;
extern BoardCollection g_aExpertBonusBoards;
extern BoardCollection* pBoardCollections[];
extern BoardCollection* paBoardList;
extern BoardCollection* paBonusBoardList;
extern int             iBoardListCount;
extern int             iBonusBoardListCount;

// Difficulty level storage
extern int             g_nDifficulty;

// Gold animation state (in PerformGameUpdate)
extern int             dword_4DA6F8;    // goldAnimTimer
extern void*           qword_4DA700;    // goldTile1
extern void*           qword_4DA708;    // goldTile2
extern int             dword_4DA710;    // goldAnimRow
extern int             dword_4DA714;    // goldAnimPhase
extern RECT            stru_4DA728;     // goldAnimRect (temp)
extern RECT            stru_4DB740;     // goldTile2Rect
extern RECT            stru_4DB750;     // goldTile1Rect

// Board history
extern BOARDHIST       g_bhPrevBoards[];
extern BOARDHIST       g_bhPrevBonusBoards[];
#define MAX_BOARD_HISTORY 16

// ---- Free functions (game logic helpers) ----
void            NormalizeRect(RECT* r);
BOOL            PointInRect(LONG x, LONG y, RECT* r);
double          sind(double angleDeg);
double          cosd(double angleDeg);
int             GetRandomNumber(int maxVal);
__int64         Round(double val);
__int64         CalcUnsqrtDistance(POINT* a, POINT* b);
CBoardTile*     CheckForBallCollisionWithTile(CBall* ball);
CBoardTile*     CheckForBallCollisionWithNonDeflectingTile(CBall* ball);
int             CheckForBallCollisionWithInk(CBall* ball);
int             InkHitTest(const RECT* r);
void            GetInkBufferHDC(HDC* phdc);
void            ReleaseInkBufferHDC(HDC hdc);
int             BltBoardToInk(RECT* r);
void            PerformStandardWallDeflection(CBoardTile* tile, CBall* ball);
void            ConvertTileToFloor(CBoardTile* breakWall);
void            ShadowizeTile(CBoardTile* tile);
HWND            GetMainWindowHwnd();
void            ScoreBall(CBall* ball, int scorable);
void            KillPlayer(int cause);
void            ToggleRLWalls(int colorParam);
int             BallOnTile(CBoardTile* tile);
int             PointIntersectsWithTileDeflect(const POINT* pt, const CBall* ball);
BitmapRect*     GetBitmapRect(int idx);
void            AddDisplayUpdateRect(RECT* r);
int             UpdateBoardTile(CBoardTile* tile);
int             AcceptInkInput();
CBoardTile*     BuildTileObject(int tileData, int col, int row);
int             AddBallToBoard(int color);
int             AddAliveBallToBoard(int color, CBoardTile* launcherTile, double angle);
int             GetGoldVersionOfTile(int bitmapIdx);
void            DisplayBoardLoadMsg();
void            DispError(HWND hWnd, int captionId, UINT textId);
