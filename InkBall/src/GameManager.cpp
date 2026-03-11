//
// GameManager.cpp - Game state machine: play, pause, level-complete gold animation
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "GameManager.h"
#include "BoardTile.h"
#include "Ball.h"
#include "BallManager.h"
#include "Ink.h"
#include "ScoreManager.h"
#include "TileManager.h"
#include "TimeManager.h"
#include "Registry.h"
#include "BitmapRects.h"

// External BoardManager functions (defined in Main.cpp)
extern void CBoardManager_LoadRandomBoardFromResources(BYTE* pOutData, int* pOutSize);
extern void CBoardManager_LoadRandomBonusBoardFromResources(BYTE* pOutData, int* pOutSize);

// ---------------------------------------------------------------------------
// CGameManager
// ---------------------------------------------------------------------------
CGameManager::CGameManager(HWND hWnd)
    : m_dwLastTickTime(0), m_bBoardActive(0), m_bIsPaused(0),
      m_nLevelNumber(1), m_nGameState(0)
{
    // Create the game board
    g_pCGameBoard = new CGameBoard(hWnd);
}

CGameManager::~CGameManager()
{
}

// ---------------------------------------------------------------------------
// BuildTileObject - create a CBoardTile subclass from raw tile data
// ---------------------------------------------------------------------------
CBoardTile* BuildTileObject(int tileData, int col, int row)
{
    int tileType = (tileData >> 12) & 0xF;
    int subData  = tileData & 0xFFF;

    CBoardTile* pTile = nullptr;

    switch (tileType) {
    case TILETYPE_FLOOR:
    default:
        pTile = new CBoardTile();
        pTile->m_nSubType = SUBTYPEID_FLOOR;
        pTile->m_nBitmapIndex = 0; // floor bitmap rect
        break;

    case TILETYPE_LAUNCHER:
        pTile = new CBoardTile();
        pTile->m_nSubType = SUBTYPEID_LAUNCHER;
        pTile->m_nBitmapIndex = 1;
        break;

    case TILETYPE_DRAIN: {
        int color  = subData & 0xF;
        int orient = (subData >> 4) & 0xF;
        CBoardTileDrain* pDrain = new CBoardTileDrain();
        pDrain->m_nSubType = SUBTYPEID_DRAIN_BASE + orient;
        pDrain->m_nColor = color;
        // Drain bitmap rects: [17..36] = 5 colors × 4 orientations (color-major)
        pDrain->m_nBitmapIndex = 17 + orient + 4 * color;
        pTile = pDrain;
        break;
    }

    case TILETYPE_WALL: {
        CBoardTileWall* pWall = new CBoardTileWall();
        pWall->m_nSubType = SUBTYPEID_WALL;
        int wallColor = subData & 0xF;
        pWall->m_nColor = wallColor;
        pWall->m_nBitmapIndex = 37 + wallColor;
        pTile = pWall;
        break;
    }

    case TILETYPE_BREAKWALL: {
        CBoardTileBreakWall* pBW = new CBoardTileBreakWall();
        pBW->m_nSubType = SUBTYPEID_BREAKWALL;
        int bwColor = subData & 0xF;
        pBW->m_nColor = bwColor;
        pBW->m_nBitmapIndex = 42 + bwColor;
        // m_pAltTile will be set by LoadBoard from the linked tile data
        pTile = pBW;
        break;
    }

    case TILETYPE_OWF: {
        int owfColor = subData & 0xF;
        int dir = (subData >> 4) & 0xF;
        CBoardTileOWF* pOWF = new CBoardTileOWF();
        pOWF->m_nSubType = SUBTYPEID_OWF;
        pOWF->m_nColor = owfColor;
        pOWF->m_nDirection = dir;
        pOWF->m_nBitmapIndex = 5 * dir + owfColor + 47;
        pTile = pOWF;
        break;
    }

    case TILETYPE_RLGRAY: {
        int initFrame  = subData & 0xF;
        int timerUpVal = (subData >> 8) & 0xF;
        int timerDnVal = (subData >> 4) & 0xF;
        int bmpIdx = 5 * initFrame + 77;
        BitmapRect* pRect = &g_CBitmapRects[bmpIdx];
        int timerUp = 1000 * (timerUpVal + 1) / 2;
        int timerDn = 1000 * (timerDnVal + 1) / 2;
        CBoardTileRLGray* pRL = new CBoardTileRLGray(col, row, pRect, initFrame, timerUp, timerDn);
        pRL->m_nBitmapIndex = bmpIdx;
        pTile = pRL;
        break;
    }

    case TILETYPE_RLCOLORED: {
        int rlColor   = subData & 0xF;
        int initFrame = (subData >> 4) & 0xF;
        int bmpIdx = 5 * initFrame + rlColor + 77;
        BitmapRect* pRect = &g_CBitmapRects[bmpIdx];
        CBoardTileRLColored* pRL = new CBoardTileRLColored(col, row, pRect, rlColor, initFrame);
        pRL->m_nBitmapIndex = bmpIdx;
        pTile = pRL;
        break;
    }

    case TILETYPE_CHEVRON: {
        int orient = (subData >> 4) & 0xF;
        CBoardTileChevron* pChev = new CBoardTileChevron();
        pChev->m_nOrientation = orient;
        pChev->m_nBitmapIndex = 102 + orient;
        pTile = pChev;
        break;
    }

    case TILETYPE_FLOORBALL:
        // Floor tile with a pre-placed ball
        pTile = new CBoardTile();
        pTile->m_nSubType = SUBTYPEID_FLOOR;
        pTile->m_nBitmapIndex = 0;
        // The ball color is in subData; ball gets added separately
        break;

    case TILETYPE_BUMPER: {
        int bmpColor = subData & 0xF;
        int bmpOrient = (subData >> 4) & 0xF;
        CBoardTileBumper* pBumper = new CBoardTileBumper();
        pBumper->m_nColor = bmpColor;
        pBumper->m_nOrientation = 2 * bmpOrient;
        pBumper->m_nBitmapIndex = 5 * bmpOrient + bmpColor + 67;
        pTile = pBumper;
        break;
    }
    }

    if (pTile) {
        pTile->m_nCol = col;
        pTile->m_nRow = row;
        pTile->m_posX = col * 32.0;
        pTile->m_posY = row * 32.0 + 42.0; // 42-pixel top bar offset
        pTile->m_width = 32;
        pTile->m_height = 32;
        pTile->m_scaleX = 1.0;
        pTile->m_scaleY = 1.0;
        if (pTile->m_nBitmapIndex >= 0 && pTile->m_nBitmapIndex < NUM_BITMAP_RECTS)
            pTile->m_pBitmapRect = &g_CBitmapRects[pTile->m_nBitmapIndex];
    }
    return pTile;
}

// ---------------------------------------------------------------------------
// LoadBoard - Parse IKL board data and populate the game board
// ---------------------------------------------------------------------------
void CGameManager::LoadBoard(const BYTE* pData, int nSize)
{
    // nSize == -1 means "unbounded / self-describing" (normal path from IKL)
    if (!pData || !g_pCGameBoard)
        return;

    // Reset board state
    g_pCGameBoard->ResetBoard();

    m_nGameState = 0;
    m_dwLastTickTime = timeGetTime();

    const BYTE* p = pData;

    // Header: 2 bytes time limit (big-endian), 1 byte speed interval,
    // 2 bytes min speed (BE), 2 bytes max speed (BE), 1 byte randomize, 1 byte ball count
    int timeLimit = (p[0] << 8) | p[1]; p += 2;
    int speedInterval = *p++;
    int minSpeed = (p[0] << 8) | p[1]; p += 2;  // big-endian 16-bit
    int maxSpeed = (p[0] << 8) | p[1]; p += 2;  // big-endian 16-bit
    int randomize = *p++;
    int ballCount = *p++;
    if (ballCount > 64) ballCount = 64;

    // Set time
    if (g_pCGameBoard->m_pTimeManager) {
        if (timeLimit > 0 && timeLimit <= 998)
            g_pCGameBoard->m_pTimeManager->SetTime(timeLimit * 1000);
        else
            g_pCGameBoard->m_pTimeManager->SetTime(-1);

        // Timer must not run until the first ball spawns (BallManager sets this to 1)
        g_pCGameBoard->m_pTimeManager->m_bRunning = 0;

        // Add TimeManager to the update list so it gets UpdateObject calls
        g_pCGameBoard->AddGameObjectToUpdateList(g_pCGameBoard->m_pTimeManager);
    }

    // Read ball colors
    int ballColors[64] = {};
    for (int i = 0; i < ballCount; i++) {
        ballColors[i] = *p++;
    }

    // Set ball manager speed parameters  
    if (g_pCGameBoard->m_pBallManager) {
        CBallManager* bm = g_pCGameBoard->m_pBallManager;
        bm->m_nMinSpeed = minSpeed;
        bm->m_nMaxSpeed = maxSpeed;
        bm->m_nSpawnInterval = speedInterval * 1000;  // convert seconds to ms
        bm->m_nTotalBalls = ballCount;
        bm->m_nBallsSpawned = 0;
        bm->m_bDrawNeeded = 1;
        bm->m_nSpawnTimer = 4000;           // initial 4s delay
        bm->m_bHasSpawned = 0;

        // Add BallManager to the update list so it gets UpdateObject calls
        g_pCGameBoard->AddGameObjectToUpdateList(bm);
    }

    // Add queued balls to spawn list (before tiles, matching original order)
    for (int i = 0; i < ballCount; i++) {
        AddBallToBoard(ballColors[i]);
    }

    // Randomize ball order if flag set
    if (randomize) {
        g_pCGameBoard->RandomizeBallOrder();
    }

    // Reset generator list before parsing tiles (so old level launchers don't persist)
    if (g_pCGameBoard->m_pBallManager) {
        g_pCGameBoard->m_pBallManager->m_nNumGenerators = 0;
    }

    // Parse tile data row by row (17x17 grid including borders)
    for (int row = 0; row < MAX_BOARD_ROWS; row++) {
        for (int col = 0; col < MAX_BOARD_COLS; col++) {
            int tileType = (*p >> 4) & 0xF;  // high nibble of first byte = tile type

            if (tileType == TILETYPE_BREAKWALL) {
                // Breakwall: 4 bytes total (2 for breakwall + 2 for linked tile)
                int tileData = (p[0] << 8) | p[1]; p += 2;
                int altData  = (p[0] << 8) | p[1]; p += 2;

                CBoardTile* pTile = BuildTileObject(tileData, col, row);
                if (pTile) {
                    CBoardTile* pAlt = BuildTileObject(altData, col, row);
                    if (pAlt) {
                        // Store alt tile in breakwall's m_pAltTile (offset +96)
                        ((CBoardTileBreakWall*)pTile)->m_pAltTile = pAlt;
                    }
                    g_pCGameBoard->SetTile(pTile);
                }
            } else {
                // Normal tile: 2 bytes
                int tileData = (p[0] << 8) | p[1]; p += 2;

                CBoardTile* pTile = BuildTileObject(tileData, col, row);
                if (pTile) {
                    g_pCGameBoard->SetTile(pTile);

                    // If it's a launcher tile, register with ball manager
                    if (tileType == TILETYPE_LAUNCHER && g_pCGameBoard->m_pBallManager) {
                        CBallManager* bm = g_pCGameBoard->m_pBallManager;
                        if (bm->m_nNumGenerators < MAX_BALL_GENERATORS)
                            bm->m_aGenerators[bm->m_nNumGenerators++] = pTile;
                    }

                    // If there's a pre-placed ball on this tile
                    if (tileType == TILETYPE_FLOORBALL) {
                        int ballClr = tileData & 0xF;
                        int angleField = (tileData >> 4) & 0xFF;
                        double angle = (angleField == 0xFF) ? -1.0 : angleField * 11.25;
                        AddAliveBallToBoard(ballClr, pTile, angle);
                    }
                }
            }
        }
    }

    // Initial render sequence (matches original: BltBoardToInk → BltInk → TimeManager → PerformUpdate)
    HRESULT hr = g_pCGameBoard->BltBoardToInk(nullptr);
    if (hr == (HRESULT)DDERR_SURFACELOST)
        g_pCGameBoard->RestoreSurfaces();

    if (g_pDisplay) {
        hr = g_pDisplay->BltInk(nullptr);
        if (hr == (HRESULT)DDERR_SURFACELOST)
            g_pCGameBoard->RestoreSurfaces();
    }

    // Update time manager display
    if (g_pCGameBoard->m_pTimeManager)
        g_pCGameBoard->m_pTimeManager->DrawToSurface();

    // Full update + render pass
    g_pCGameBoard->PerformUpdate(0, 1);

    m_bBoardActive = 1;
}

// ---------------------------------------------------------------------------
// AddBallToBoard / AddAliveBallToBoard
// ---------------------------------------------------------------------------
int AddBallToBoard(int color)
{
    if (!g_pCGameBoard) return 0;

    BitmapRect* pBR = g_pCGameBoard->GetBitmapRect(color + 2);
    int ballSize = g_pCGameBoard->m_nBallSize;

    CBall* pBall = new CBall(pBR, color, 1, ballSize);
    if (!pBall) return -1;

    pBall->m_nRefCount++;
    pBall->m_width = ballSize;
    pBall->m_height = ballSize;
    pBall->m_bActive = 0;   // not yet on board, waiting in spawn queue
    pBall->m_bAlive = 0;

    g_pCGameBoard->AddBall(pBall);
    return 0;
}

int AddAliveBallToBoard(int color, CBoardTile* pLauncherTile, double angle)
{
    if (!g_pCGameBoard || !pLauncherTile) return 0;

    if (g_pCGameBoard->m_nBallCount >= MAX_BALLS) {
        DisplayBoardLoadMsg();
        return -1;
    }

    POINT ptCenter;
    pLauncherTile->GetCenterPoint(&ptCenter);

    BitmapRect* pBR = g_pCGameBoard->GetBitmapRect(color + 2);
    int ballSize = g_pCGameBoard->m_nBallSize;

    CBall* pBall = new CBall(pBR, color, 1, ballSize);
    if (!pBall) return -1;

    pBall->m_nRefCount++;
    pBall->m_width = ballSize;
    pBall->m_height = ballSize;

    // Position ball at center of launcher tile
    int halfSize = ballSize / 2;
    pBall->m_posX = (double)(ptCenter.x - halfSize);
    pBall->m_posY = (double)(ptCenter.y - halfSize);

    // Set velocity based on angle
    if (g_pCGameBoard->m_pBallManager)
        g_pCGameBoard->m_pBallManager->SetBallSpeed(pBall, angle);

    pBall->m_bActive = 1;
    pBall->m_bAlive = 1;

    g_pCGameBoard->AddBall(pBall);
    return 0;
}

// ---------------------------------------------------------------------------
// GetGoldVersionOfTile - used in level-complete gold sweep animation
// Decoded from assembly: 30-case switch on (bitmapIdx - 17)
//   Drains [17-36]: gold drain = 33 + ((idx-17) % 4)
//   Walls  [37-41]: gold wall  = 41
//   Breaks [42-46]: gold break = 46
//   Default:        gold wall  = 41
// ---------------------------------------------------------------------------
int GetGoldVersionOfTile(int bitmapIdx)
{
    int idx = bitmapIdx - 17;
    if (idx < 0 || idx > 29)
        return 41; // default: gold wall

    // Indirect table from assembly (byte_40E9A0)
    // Indices 0-19 (drains): pattern 0,1,2,3 repeating
    // Indices 20-24 (walls): value 5 -> default
    // Indices 25-29 (breakwalls): value 4 -> gold breakwall
    static const int jumpTable[] = {
        0, 1, 2, 3,   // input 17-20
        0, 1, 2, 3,   // input 21-24
        0, 1, 2, 3,   // input 25-28
        0, 1, 2, 3,   // input 29-32
        0, 1, 2, 3,   // input 33-36
        5, 5, 5, 5, 5, // input 37-41
        4, 4, 4, 4, 4  // input 42-46
    };

    switch (jumpTable[idx]) {
    case 0: return 33; // 0x21 - gold drain orient 0
    case 1: return 34; // 0x22 - gold drain orient 1
    case 2: return 35; // 0x23 - gold drain orient 2
    case 3: return 36; // 0x24 - gold drain orient 3
    case 4: return 46; // 0x2E - gold breakwall
    default: return 41; // 0x29 - gold wall
    }
}

// ---------------------------------------------------------------------------
// DropWallTile - place a wall tile at mouse position (right-click)
// ---------------------------------------------------------------------------
void CGameManager::DropWallTile(unsigned int x, unsigned int y)
{
    if (!g_pCGameBoard || m_bIsPaused || m_nGameState != 0) return;

    // Convert screen coords to tile grid coords
    int col = (int)(x / 32);
    int row = (int)((y - 42) / 32);  // subtract 42-pixel top bar

    if (col < 0 || col >= MAX_BOARD_COLS || row < 0 || row >= MAX_BOARD_ROWS)
        return;

    // Only place on floor tiles
    CBoardTile* pExisting = g_pCGameBoard->GetTile(col, row);
    if (!pExisting || pExisting->m_nSubType != SUBTYPEID_FLOOR) return;

    // Check if player has tiles available
    CTileManager* pTM = g_pCGameBoard->m_pTileManager;
    if (!pTM || pTM->m_nTileCount == 0) return;

    // Create new wall tile
    CBoardTileWall* pWall = new CBoardTileWall();
    pWall->m_nSubType = SUBTYPEID_WALL;
    pWall->m_nCol = col;
    pWall->m_nRow = row;
    pWall->m_posX = col * 32.0;
    pWall->m_posY = row * 32.0 + 42.0;
    pWall->m_width = 32;
    pWall->m_height = 32;
    pWall->m_scaleX = 1.0;
    pWall->m_scaleY = 1.0;
    pWall->m_nColor = BALLCOLOR_GRAY;
    pWall->m_nBitmapIndex = 37;
    pWall->m_pBitmapRect = &g_CBitmapRects[37];

    // Check no ball occupies this tile
    if (g_pCGameBoard->BallOnTile(pWall)) {
        delete pWall;
        return;
    }

    // Remove old floor tile and place wall
    delete pExisting;
    g_pCGameBoard->SetTile(pWall);
    g_pCGameBoard->ShadowizeTile(pWall);

    pTM->m_nTileCount--;
    pTM->DrawToSurface();
}

// ---------------------------------------------------------------------------
// PerformGameUpdate - called each timer tick from the game loop
// ---------------------------------------------------------------------------
void CGameManager::PerformGameUpdate()
{
    if (!g_pCGameBoard) return;

    if (!m_bBoardActive) {
        m_dwLastTickTime = timeGetTime();
        return;
    }

    DWORD dwNow = timeGetTime();
    DWORD dwDelta = (dwNow - m_dwLastTickTime) % 0x42;  // cap at 66ms (original uses modulo)

    if (dwDelta == 0) return;

    if (m_nGameState == 0) {
        // Normal play - update the game board
        g_pCGameBoard->PerformUpdate(dwDelta, 0);
    }
    else if (m_nGameState == 2) {
        // Level complete - gold sweep animation (20ms tick threshold)
        dword_4DA6F8 += (int)dwDelta;
        if ((unsigned int)dword_4DA6F8 > 0x14) {
            // Get remaining time
            CTimeManager* pTimeMgr = g_pCGameBoard->m_pTimeManager;
            unsigned int timeRemain = pTimeMgr ? (unsigned int)pTimeMgr->m_nRemainingTimeMs : 0;

            if (!timeRemain || timeRemain == (unsigned int)-1) {
                // Time is done - transition to next level
                qword_4DA700 = nullptr;
                qword_4DA708 = nullptr;
                dword_4DA710 = 0;
                dword_4DA714 = 0;
                m_nLevelNumber++;
                Sleep(1500);
                m_dwLastTickTime = timeGetTime();

                // Load next board (every 5th level is bonus)
                BYTE* pOut = BoardData;
                int* pSize = &iBoardSizeBytes;
                if (m_nLevelNumber == 5 * (m_nLevelNumber / 5))
                    CBoardManager_LoadRandomBonusBoardFromResources(pOut, pSize);
                else
                    CBoardManager_LoadRandomBoardFromResources(pOut, pSize);
                LoadBoard(pOut, *pSize);
                m_nGameState = 0;
            }
            else {
                // Count down 1 second per tick
                if (timeRemain <= 1000)
                    pTimeMgr->SetTime(0);
                else
                    pTimeMgr->SetTime(timeRemain - 1000);

                // Blt+Present time manager
                g_pDisplay->Blt(pTimeMgr->m_nSurfaceX, pTimeMgr->m_nSurfaceY,
                    g_pTimeManagerSurface, nullptr);
                stru_4DA728 = pTimeMgr->m_rcUpdate;
                if (g_pDisplay->Present(&stru_4DA728) == (HRESULT)DDERR_SURFACELOST)
                    g_pCGameBoard->RestoreSurfaces();

                // Increment score by 1 per tick
                CScoreManager* pScoreMgr = g_pCGameBoard->m_pScoreManager;
                pScoreMgr->IncrementScore(1);

                // Blt+Present score manager
                g_pDisplay->Blt(pScoreMgr->m_nSurfaceX, pScoreMgr->m_nSurfaceY,
                    g_pScoreManagerSurface, nullptr);
                stru_4DA728 = pScoreMgr->m_rcUpdate;
                if (g_pDisplay->Present(&stru_4DA728) == (HRESULT)DDERR_SURFACELOST)
                    g_pCGameBoard->RestoreSurfaces();

                // Update tile count from score
                CTileManager* pTileMgr = g_pCGameBoard->m_pTileManager;
                pTileMgr->SetTiles(pScoreMgr->m_nScore);

                // Blt+Present tile manager
                g_pDisplay->Blt(pTileMgr->m_nSurfaceX, pTileMgr->m_nSurfaceY,
                    g_pTileManagerSurface, nullptr);
                stru_4DA728 = pTileMgr->m_rcUpdate;
                if (g_pDisplay->Present(&stru_4DA728) == (HRESULT)DDERR_SURFACELOST)
                    g_pCGameBoard->RestoreSurfaces();

                // Restore previous gold tile positions from ink buffer
                if (qword_4DA700) {
                    g_pDisplay->BltInk(&stru_4DB750);
                    if (g_pDisplay->Present(&stru_4DB750) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();
                }
                if (qword_4DA708) {
                    g_pDisplay->BltInk(&stru_4DB740);
                    if (g_pDisplay->Present(&stru_4DB740) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();
                }

                // Gold sweep - two phases sweeping edges
                int numCols = g_pCGameBoard->m_nNumCols;
                int numRows = g_pCGameBoard->m_nNumRows;

                if (dword_4DA714 == 0) {
                    // Phase 0: top row L→R, bottom row R→L
                    CBoardTile* tile1 = g_pCGameBoard->GetTileByIndices(dword_4DA710, 0);
                    CBoardTile* tile2 = g_pCGameBoard->GetTileByIndices(
                        numCols - dword_4DA710 - 1, numRows - 1);

                    qword_4DA700 = tile1;
                    qword_4DA708 = tile2;
                    tile1->GetBoundingRect(&stru_4DB750);
                    tile2->GetBoundingRect(&stru_4DB740);

                    int goldIdx1 = GetGoldVersionOfTile(tile1->m_nBitmapIndex);
                    BitmapRect* pBR1 = GetBitmapRect(goldIdx1);
                    g_pDisplay->Blt((int)tile1->m_posX, (int)tile1->m_posY,
                        g_pGamePiecesSurface, (RECT*)pBR1);
                    if (g_pDisplay->Present(&stru_4DB750) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();

                    int goldIdx2 = GetGoldVersionOfTile(tile2->m_nBitmapIndex);
                    BitmapRect* pBR2 = GetBitmapRect(goldIdx2);
                    g_pDisplay->Blt((int)tile2->m_posX, (int)tile2->m_posY,
                        g_pGamePiecesSurface, (RECT*)pBR2);
                    if (g_pDisplay->Present(&stru_4DB740) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();

                    if (++dword_4DA710 >= numCols) {
                        dword_4DA710 = 0;
                        dword_4DA714 = 1;
                    }
                }
                else if (dword_4DA714 == 1) {
                    // Phase 1: right col T→B, left col B→T
                    CBoardTile* tile1 = g_pCGameBoard->GetTileByIndices(
                        numCols - 1, dword_4DA710);
                    CBoardTile* tile2 = g_pCGameBoard->GetTileByIndices(
                        0, numRows - dword_4DA710 - 1);

                    qword_4DA700 = tile1;
                    qword_4DA708 = tile2;
                    tile1->GetBoundingRect(&stru_4DB750);
                    tile2->GetBoundingRect(&stru_4DB740);

                    int goldIdx1 = GetGoldVersionOfTile(tile1->m_nBitmapIndex);
                    BitmapRect* pBR1 = GetBitmapRect(goldIdx1);
                    g_pDisplay->Blt((int)tile1->m_posX, (int)tile1->m_posY,
                        g_pGamePiecesSurface, (RECT*)pBR1);
                    if (g_pDisplay->Present(&stru_4DB750) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();

                    int goldIdx2 = GetGoldVersionOfTile(tile2->m_nBitmapIndex);
                    BitmapRect* pBR2 = GetBitmapRect(goldIdx2);
                    g_pDisplay->Blt((int)tile2->m_posX, (int)tile2->m_posY,
                        g_pGamePiecesSurface, (RECT*)pBR2);
                    if (g_pDisplay->Present(&stru_4DB740) == (HRESULT)DDERR_SURFACELOST)
                        g_pCGameBoard->RestoreSurfaces();

                    if (++dword_4DA710 >= numRows) {
                        dword_4DA710 = 0;
                        dword_4DA714 = 0;
                    }
                }
            }

            dword_4DA6F8 = 0;
        }
    }

    m_dwLastTickTime = dwNow;
}

// ---------------------------------------------------------------------------
// Helper functions referenced by other modules
// ---------------------------------------------------------------------------
void DisplayBoardLoadMsg()
{
    DispError(g_hWnd, IDS_BOARDLOADERROR, IDS_BOARDLOADERROR);
}

void ScoreBall(CBall* /*pBall*/, int nPoints);
void KillPlayer(int cause);
void ToggleRLWalls(int colorParam);
HWND GetMainWindowHwnd();
int AcceptInkInput();
