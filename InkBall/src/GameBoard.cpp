//
// GameBoard.cpp - CGameBoard implementation
// Manages the entire playing field: tiles, balls, dirty rects, rendering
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
#include "BitmapRects.h"

// ---------------------------------------------------------------------------
// CBoardObject helpers
// ---------------------------------------------------------------------------
void CBoardObject::GetCenterPoint(POINT* pt)
{
    pt->x = (int)m_posX + m_width / 2;
    pt->y = (int)m_posY + m_height / 2;
}

void CBoardObject::GetBoundingRect(RECT* rc)
{
    rc->left   = (int)m_posX;
    rc->top    = (int)m_posY;
    rc->right  = (int)((double)m_width + m_posX);
    rc->bottom = (int)((double)m_height + m_posY);
}

// ---------------------------------------------------------------------------
// CMovingObject helpers
// ---------------------------------------------------------------------------
void CMovingObject::GetMovementRect(RECT* rc)
{
    int w = m_saveWidth;
    if (m_width > w) w = m_width;
    w += 2;

    int h = m_saveHeight;
    if (m_height > h) h = m_height;
    h += 2;

    if (m_prevPosX <= m_posX) {
        rc->left = (int)m_prevPosX;
        rc->right = w + (int)m_posX;
    } else {
        rc->left = (int)m_posX;
        rc->right = w + (int)m_prevPosX;
    }

    if (m_prevPosY <= m_posY) {
        rc->top = (int)m_prevPosY;
        rc->bottom = h + (int)m_posY;
    } else {
        rc->top = (int)m_posY;
        rc->bottom = h + (int)m_prevPosY;
    }
}

void CMovingObject::PrepareToMove()
{
    m_prevPosX   = m_posX;
    m_prevPosY   = m_posY;
    m_saveWidth  = m_width;
    m_saveHeight = m_height;
    m_savePosX   = m_posX;
    m_savePosY   = m_posY;
}

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------
CGameBoard::CGameBoard(HWND hWnd)
{
    memset(this, 0, sizeof(*this));

    m_hWnd = hWnd;
    m_nNumCols = MAX_BOARD_COLS;
    m_nNumRows = MAX_BOARD_ROWS;
    m_nTileSize = 32;
    m_nBallSize = 24;  // original: offset 15080 = 24
    m_nBoardLeft = 0;
    m_nBoardTop = 42;
    m_nBoardRight = m_nBoardLeft + m_nNumCols * m_nTileSize;   // 544
    m_nBoardBottom = m_nBoardTop + m_nNumRows * m_nTileSize;   // 586
    m_nBoardPixelWidth = m_nBoardRight;   // 544 (used by WM_GETMINMAXINFO)
    m_nBoardPixelHeight = m_nBoardBottom; // 586
    m_nRenderMode = 0;

    // Seed RNG (original: srand(time(NULL)) before InitDirectDraw)
    srand((unsigned int)time(nullptr));

    // Initialize DirectDraw first (original order: InitDirectDraw, then managers)
    InitDirectDraw();

    // Create CInk first (original creates it before managers, at offset +15144)
    m_pInk = new CInk();

    // Allocate manager objects
    m_pBallManager  = new CBallManager();
    m_pScoreManager = new CScoreManager();
    m_pTileManager  = new CTileManager();
    m_pTimeManager  = new CTimeManager();
}

CGameBoard::~CGameBoard()
{
    ResetBoard();

    delete m_pBallManager;
    delete m_pScoreManager;
    delete m_pTileManager;
    delete m_pTimeManager;

    if (g_pBallManagerSurface) {
        delete g_pBallManagerSurface;
        g_pBallManagerSurface = nullptr;
    }
    if (g_pScoreManagerSurface) {
        delete g_pScoreManagerSurface;
        g_pScoreManagerSurface = nullptr;
    }
    if (g_pTileManagerSurface) {
        delete g_pTileManagerSurface;
        g_pTileManagerSurface = nullptr;
    }
    if (g_pTimeManagerSurface) {
        delete g_pTimeManagerSurface;
        g_pTimeManagerSurface = nullptr;
    }

    if (g_pDisplay) {
        g_pDisplay->DestroyObjects();
        delete g_pDisplay;
        g_pDisplay = nullptr;
    }

    if (m_pInk) {
        delete m_pInk;
        m_pInk = nullptr;
    }
}

// ---------------------------------------------------------------------------
// ResetBoard - Clear all dynamic state for a new board load
// ---------------------------------------------------------------------------
void CGameBoard::ResetBoard()
{
    m_nUpdateListCount = 0;
    m_nMovingObjectCount = 0;
    m_nDisplayUpdateRectCount = 0;
    m_nRLWallCount = 0;

    // Release all balls
    for (int i = 0; i < m_nBallCount; i++) {
        if (m_aBalls[i]) {
            m_aBalls[i]->Release();
            m_aBalls[i] = nullptr;
        }
    }
    m_nBallCount = 0;
    m_nActiveBallCount = 0;

    // Release all tiles
    for (int i = 0; i < MAX_TILES; i++) {
        if (m_aTiles[i]) {
            delete m_aTiles[i];
            m_aTiles[i] = nullptr;
        }
    }

    // Clear ink
    if (m_pInk) {
        m_pInk->ClearInk();
    }

    m_nForceRedraw = 0;

    // Re-enable one-time surface init for next board load
    dword_464AD8 = 1;
}

// ---------------------------------------------------------------------------
// AddDisplayUpdateRect - Queue a dirty rect for the next Present pass
// ---------------------------------------------------------------------------
void CGameBoard::AddDisplayUpdateRect(RECT* rc)
{
    if (m_nDisplayUpdateRectCount < MAX_UPDATE_RECTS) {
        m_aDisplayUpdateRects[m_nDisplayUpdateRectCount] = *rc;
        m_nDisplayUpdateRectCount++;
    }
}

// ---------------------------------------------------------------------------
// AddGameObjectToUpdateList - Add an object to the per-frame update list
// ---------------------------------------------------------------------------
void CGameBoard::AddGameObjectToUpdateList(CGameObject* obj)
{
    if (m_nUpdateListCount < MAX_UPDATE_OBJECTS) {
        m_aUpdateList[m_nUpdateListCount] = obj;
        m_nUpdateListCount++;
    }
}

// ---------------------------------------------------------------------------
// SetTile - Place a tile in the grid, using its position to determine indices
// ---------------------------------------------------------------------------
void CGameBoard::SetTile(CBoardTile* tile)
{
    if (!tile) return;
    int col = tile->m_nCol;
    int row = tile->m_nRow;
    if (col >= 0 && col < m_nNumCols && row >= 0 && row < m_nNumRows) {
        m_aTiles[col + row * m_nNumCols] = tile;
    }

    // Blit tile to board buffer
    if (m_nRenderMode == 1) {
        // Direct blt to board surface
        if (tile->m_pBitmapRect) {
            g_pDisplay->BltToBoard(
                (int)tile->m_posX, (int)tile->m_posY,
                g_pGamePiecesSurface, (RECT*)tile->m_pBitmapRect);
        }
    }
}

// ---------------------------------------------------------------------------
// GetTile - Get the tile at pixel coordinates (x, y)
// ---------------------------------------------------------------------------
CBoardTile* CGameBoard::GetTile(int x, int y)
{
    int col = (x - m_nBoardLeft) / m_nTileSize;
    int row = (y - m_nBoardTop) / m_nTileSize;

    if (col < 0) col = 0;
    if (col >= m_nNumCols) col = m_nNumCols - 1;
    if (row < 0) row = 0;
    if (row >= m_nNumRows) row = m_nNumRows - 1;

    return m_aTiles[col + row * m_nNumCols];
}

// ---------------------------------------------------------------------------
// GetTileByIndices - Get tile by grid column/row
// ---------------------------------------------------------------------------
CBoardTile* CGameBoard::GetTileByIndices(int col, int row)
{
    if (col < 0 || col >= m_nNumCols || row < 0 || row >= m_nNumRows)
        return nullptr;
    return m_aTiles[col + row * m_nNumCols];
}

// ---------------------------------------------------------------------------
// BltBall - Blit a ball to a surface using color key
// ---------------------------------------------------------------------------
HRESULT CGameBoard::BltBall(CBall* ball, IDirectDrawSurface7* destSurface)
{
    if (!ball || !destSurface) return E_FAIL;

    RECT rcSrc;
    if (ball->m_pBitmapRect) {
        rcSrc = *(RECT*)ball->m_pBitmapRect;
    } else {
        return E_FAIL;
    }

    RECT rcDst;
    ball->GetBoundingRect(&rcDst);

    // DDBLT_KEYSRC = 0x8000 - blit from game pieces surface with color key
    IDirectDrawSurface7* pSrcSurf = g_pGamePiecesSurface ? g_pGamePiecesSurface->GetDDrawSurface() : nullptr;
    if (!pSrcSurf) return E_FAIL;
    return destSurface->Blt(&rcDst, pSrcSurf, &rcSrc, DDBLT_KEYSRC, nullptr);
}

// ---------------------------------------------------------------------------
// ShadowizeTile - Update the ink buffer and queue dirty rect for a tile
// ---------------------------------------------------------------------------
HRESULT CGameBoard::ShadowizeTile(CBoardTile* tile)
{
    if (!tile) return E_FAIL;

    RECT rc;
    tile->GetBoundingRect(&rc);

    // Copy board buffer region to ink buffer
    BltBoardToInk(&rc);

    // Queue the dirty rect
    AddDisplayUpdateRect(&rc);

    // Mark ink for redraw
    if (m_pInk) {
        m_pInk->m_bInkRedraw = 1;
    }

    return S_OK;
}

// ---------------------------------------------------------------------------
// AddBall - Add a ball to the ball array
// ---------------------------------------------------------------------------
void CGameBoard::AddBall(CBall* ball)
{
    if (m_nBallCount < MAX_BALLS) {
        ball->m_nBallIndex = m_nBallCount;
        m_aBalls[m_nBallCount] = ball;
        m_nBallCount++;
        m_nActiveBallCount++;  // tracks total balls needing drain (decremented in ScoreBall)
    }
}

// ---------------------------------------------------------------------------
// RandomizeBallOrder - Fisher-Yates shuffle of the ball array
// ---------------------------------------------------------------------------
void CGameBoard::RandomizeBallOrder()
{
    for (int i = m_nBallCount - 1; i > 0; i--) {
        int j = GetRandomNumber(i + 1);
        CBall* temp = m_aBalls[i];
        m_aBalls[i] = m_aBalls[j];
        m_aBalls[j] = temp;
    }
    // Reindex
    for (int i = 0; i < m_nBallCount; i++) {
        if (m_aBalls[i])
            m_aBalls[i]->m_nBallIndex = i;
    }
}

// ---------------------------------------------------------------------------
// GetBall - Get ball by index
// ---------------------------------------------------------------------------
CBall* CGameBoard::GetBall(int index)
{
    if (index < 0 || index >= m_nBallCount)
        return nullptr;
    return m_aBalls[index];
}

// ---------------------------------------------------------------------------
// GetBitmapRect - Get pointer to a bitmap rect by index
// ---------------------------------------------------------------------------
BitmapRect* CGameBoard::GetBitmapRect(int index)
{
    if (index < 0 || index >= NUM_BITMAP_RECTS)
        return nullptr;
    return &g_CBitmapRects[index];
}

// ---------------------------------------------------------------------------
// BallOnTile - Check if any ball overlaps the given tile
// ---------------------------------------------------------------------------
int CGameBoard::BallOnTile(CBoardTile* tile)
{
    if (!tile) return 0;

    RECT rcTile;
    tile->GetBoundingRect(&rcTile);

    for (int i = 0; i < m_nBallCount; i++) {
        CBall* ball = m_aBalls[i];
        if (!ball || !ball->m_bActive) continue;

        RECT rcBall;
        ball->GetBoundingRect(&rcBall);

        RECT rcIntersect;
        if (IntersectRect(&rcIntersect, &rcTile, &rcBall))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// PointIntersectsWithTile - Check if a point falls within a tile that cares
// about collisions, and the tile is deflectable
// ---------------------------------------------------------------------------
BOOL CGameBoard::PointIntersectsWithTile(const POINT* pt, const CBall* ball)
{
    CBoardTile* tile = GetTile(pt->x, pt->y);
    if (!tile) return FALSE;

    // Virtual call: CareAboutCollisions with ball and point
    // Original passes (ball, pt) and returns TRUE only if result == 2 (DEFLECT)
    int result = tile->CareAboutCollisions((CBall*)ball, (POINT*)pt);
    if (result)
        return result != 1;  // TRUE only when result == COLLISION_DEFLECT (2)
    return FALSE;
}

// ---------------------------------------------------------------------------
// DisplayFrame - Render the complete frame
// Blits manager surfaces, ink, balls, then presents
// Original: checks BoardIsActive || forceActive before rendering.
// Manager surfaces are already drawn by PerformUpdate; here we just blit them.
// ---------------------------------------------------------------------------
HRESULT CGameBoard::DisplayFrame(int fullRedraw, int forceActive)
{
    if (!g_pDisplay) return E_FAIL;

    HRESULT hr;

    // Board active guard: original checks g_pCGameManager->m_bBoardActive || forceActive
    int boardActive = 0;
    if (g_pCGameManager)
        boardActive = g_pCGameManager->m_bBoardActive;
    if (!boardActive && !forceActive) {
        return S_OK;
    }

    // Blit all four manager surfaces to the back buffer (nullptr = entire surface)
    if (m_pBallManager && g_pBallManagerSurface) {
        g_pDisplay->Blt(m_pBallManager->m_nPosX, m_pBallManager->m_nPosY,
                        g_pBallManagerSurface, nullptr);
    }
    if (m_pScoreManager && g_pScoreManagerSurface) {
        g_pDisplay->Blt(m_pScoreManager->m_nSurfaceX, m_pScoreManager->m_nSurfaceY,
                        g_pScoreManagerSurface, nullptr);
    }
    if (m_pTileManager && g_pTileManagerSurface) {
        g_pDisplay->Blt(m_pTileManager->m_nSurfaceX, m_pTileManager->m_nSurfaceY,
                        g_pTileManagerSurface, nullptr);
    }
    if (m_pTimeManager && g_pTimeManagerSurface) {
        g_pDisplay->Blt(m_pTimeManager->m_nSurfaceX, m_pTimeManager->m_nSurfaceY,
                        g_pTimeManagerSurface, nullptr);
    }

    // Get ink update rect and queue it for present
    if (m_pInk) {
        RECT rcInkUpdate;
        if (m_pInk->GetInkUpdateRect(&rcInkUpdate)) {
            AddDisplayUpdateRect(&rcInkUpdate);
        }
    }

    // Blit ink buffer to back buffer for the playing area
    // Original uses the stored playing-area rect at CGameBoard offset +8080..+8092
    RECT rcPlayArea;
    rcPlayArea.left   = m_nBoardLeft;
    rcPlayArea.top    = m_nBoardTop;
    rcPlayArea.right  = m_nBoardRight;
    rcPlayArea.bottom = m_nBoardBottom;
    hr = g_pDisplay->BltInk(&rcPlayArea);
    if (FAILED(hr)) return hr;

    // Blit all balls to back buffer
    IDirectDrawSurface7* pBackSurface = g_pDisplay->GetBackBuffer();
    for (int i = 0; i < m_nBallCount; i++) {
        CBall* ball = m_aBalls[i];
        if (!ball) continue;

        if (ball->m_bActive) {
            // Active ball: render via BltBall (uses GetBoundingRect for drain shrink)
            if (pBackSurface) {
                hr = BltBall(ball, pBackSurface);
                if (FAILED(hr)) return hr;
            }

            if (!fullRedraw) {
                RECT rcMove;
                ball->GetMovementRect(&rcMove);
                AddDisplayUpdateRect(&rcMove);
            }
        }
        else if (ball->m_bAlive) {
            // Ball just became inactive (drained) — clear its last position
            // by adding its movement rect as dirty, then clear m_bAlive
            RECT rcMove;
            ball->GetMovementRect(&rcMove);
            ball->m_bAlive = 0;
            AddDisplayUpdateRect(&rcMove);
        }
    }

    // Present to front buffer
    if (fullRedraw) {
        hr = g_pDisplay->Present(nullptr);
    } else {
        // Present only dirty rects
        hr = S_OK;
        for (int i = 0; i < m_nDisplayUpdateRectCount; i++) {
            HRESULT hrr = g_pDisplay->Present(&m_aDisplayUpdateRects[i]);
            if (FAILED(hrr)) {
                hr = hrr;
                break;
            }
        }
    }

    return hr;
}

// ---------------------------------------------------------------------------
// RestoreSurfaces - Handle DDERR_SURFACELOST
// ---------------------------------------------------------------------------
HRESULT CGameBoard::RestoreSurfaces()
{
    HRESULT hr;

    // Restore game pieces surface
    if (g_pGamePiecesSurface) {
        IDirectDrawSurface7* pSurf = *(IDirectDrawSurface7**)g_pGamePiecesSurface;
        if (pSurf) {
            hr = pSurf->Restore();
            if (FAILED(hr)) return hr;
        }
    }

    // Reload the bitmap into the surface
    // (The original reloads from resource; simplified here)
    if (g_pDisplay && g_pGamePiecesSurface) {
        HMODULE hMod = GetModuleHandleW(nullptr);
        HBITMAP hBmp = (HBITMAP)LoadImageW(hMod, MAKEINTRESOURCEW(IDB_GAMEPIECES),
                                           IMAGE_BITMAP, 381, 400, LR_CREATEDIBSECTION);
        if (hBmp) {
            g_pGamePiecesSurface->DrawBitmap((HDC)hBmp);
            DeleteObject(hBmp);
        }
    }

    // Restore other surfaces
    auto RestoreSurf = [](CSurface* pSurf) {
        if (pSurf) {
            IDirectDrawSurface7* p = *(IDirectDrawSurface7**)pSurf;
            if (p) p->Restore();
        }
    };
    RestoreSurf(g_pBallManagerSurface);
    RestoreSurf(g_pScoreManagerSurface);
    RestoreSurf(g_pTileManagerSurface);
    RestoreSurf(g_pTimeManagerSurface);

    // Redraw everything
    RedrawBoardBuffer();

    return S_OK;
}

// ---------------------------------------------------------------------------
// InitDirectDraw - Create CDisplay and set up DirectDraw surfaces
// ---------------------------------------------------------------------------
HRESULT CGameBoard::InitDirectDraw()
{
    HRESULT hr;

    g_pDisplay = new CDisplay();
    hr = g_pDisplay->CreateWindowedDisplay(m_hWnd, DEFAULT_BOARD_WIDTH, DEFAULT_BOARD_HEIGHT);
    if (FAILED(hr)) return hr;

    // Create game pieces surface from bitmap resource
    hr = g_pDisplay->CreateSurfaceFromBitmap(&g_pGamePiecesSurface,
            MAKEINTRESOURCEW(IDB_GAMEPIECES), 381, 400);
    if (FAILED(hr)) return hr;

    // Set color key (magenta = 0xFF00FF)
    g_pGamePiecesSurface->SetColorKey();

    // Set ink buffer color key (for ink transparency)
    IDirectDrawSurface7* pInkSurf = g_pDisplay->GetInkBuffer();
    if (pInkSurf) {
        DDCOLORKEY ck;
        ck.dwColorSpaceLowValue  = 0x10101;
        ck.dwColorSpaceHighValue = 0xFFFFFF;
        pInkSurf->SetColorKey(DDCKEY_SRCBLT, &ck);
    }

    m_nRenderMode = 1;

    return S_OK;
}

// ---------------------------------------------------------------------------
// BltBoardToInk - Copy board buffer region to ink buffer
// ---------------------------------------------------------------------------
HRESULT CGameBoard::BltBoardToInk(RECT* rc)
{
    if (!g_pDisplay) return E_FAIL;

    return g_pDisplay->ClearInk(rc);
}

// ---------------------------------------------------------------------------
// CreateNewSurfaces - Recreate display + all 4 manager surfaces
// ---------------------------------------------------------------------------
HRESULT CGameBoard::CreateNewSurfaces()
{
    if (g_pDisplay) {
        g_pDisplay->DestroyObjects();
        delete g_pDisplay;
        g_pDisplay = nullptr;
    }

    HRESULT hr = InitDirectDraw();
    if (FAILED(hr)) return hr;

    // Recreate manager surfaces
    if (m_pBallManager) m_pBallManager->InitSurface();
    if (m_pScoreManager) m_pScoreManager->InitSurface();
    if (m_pTileManager) m_pTileManager->InitSurface();
    if (m_pTimeManager) m_pTimeManager->InitSurface();

    // Full redraw
    RedrawBoardBuffer();

    return S_OK;
}

// ---------------------------------------------------------------------------
// PerformUpdate - Main per-frame update
// Calls UpdateObject on all objects, physics substep, render
// ---------------------------------------------------------------------------
HRESULT CGameBoard::PerformUpdate(unsigned int deltaMs, int fullRedraw)
{
    // Phase 0: One-time manager surface init
    if (dword_464AD8) {
        if (m_pScoreManager) m_pScoreManager->DrawToSurface();
        if (m_pTileManager)  m_pTileManager->DrawToSurface();
        if (m_pTimeManager)  m_pTimeManager->DrawToSurface();
        dword_464AD8 = 0;
    }

    // Phase 1: Update all objects in the update list (full delta, not substeps)
    for (int i = 0; i < m_nUpdateListCount; i++) {
        if (m_aUpdateList[i])
            m_aUpdateList[i]->UpdateObject(deltaMs);
    }

    // Phase 2: Prepare all moving objects (save previous positions)
    for (int i = 0; i < m_nMovingObjectCount; i++) {
        if (m_aMovingObjects[i])
            m_aMovingObjects[i]->PrepareToMove();
    }

    // Phase 3: Physics substep loop (4ms per step)
    unsigned int remaining = deltaMs;
    while (remaining > 0) {
        unsigned int step = (remaining > PHYSICS_SUBSTEP_MS) ? PHYSICS_SUBSTEP_MS : remaining;

        for (int i = 0; i < m_nMovingObjectCount; i++) {
            CMovingObject* obj = m_aMovingObjects[i];
            if (obj)
                obj->UpdateObject(step);
        }

        if (remaining <= PHYSICS_SUBSTEP_MS)
            remaining = 0;
        else
            remaining -= PHYSICS_SUBSTEP_MS;
    }

    // Phase 4: Update tile manager with current score
    if (m_pTileManager && m_pScoreManager) {
        m_pTileManager->SetTiles(m_pScoreManager->m_nScore);
    }

    // Phase 5: Test DDraw cooperative level and render
    IDirectDraw7* pDD = nullptr;
    if (g_pDisplay) {
        pDD = g_pDisplay->GetDirectDraw();
    }
    if (!pDD)
        return E_FAIL;

    HRESULT hr = pDD->TestCooperativeLevel();
    if (hr >= 0) {
        // Cooperative level OK - render frame
        HRESULT result = DisplayFrame(fullRedraw, 0);
        if (result < 0) {
            if (result != DDERR_SURFACELOST)
                return result;
            RestoreSurfaces();
            DisplayFrame(1, 1);
        }
        m_nDisplayUpdateRectCount = 0;
        m_nForceRedraw = 0;
        return 0;
    }

    if (hr == DDERR_WRONGMODE) {
        return CreateNewSurfaces();
    }

    // Other cooperative level errors (e.g., NOEXCLUSIVEMODE)
    Sleep(10);
    return 0;
}

// ---------------------------------------------------------------------------
// Paint - Handle WM_PAINT
// ---------------------------------------------------------------------------
void CGameBoard::Paint()
{
    m_nForceRedraw = 1;
    DisplayFrame(1, 1);
}

// ---------------------------------------------------------------------------
// QueryNewPallete - Handle palette change events
// ---------------------------------------------------------------------------
void CGameBoard::QueryNewPallete()
{
    // No-op for 32-bit color modes
}

// ---------------------------------------------------------------------------
// RedrawBoardBuffer - Rebuild the entire board from tiles
// ---------------------------------------------------------------------------
HRESULT CGameBoard::RedrawBoardBuffer()
{
    // Iterate all tiles and re-blit them to the board buffer
    for (int row = 0; row < m_nNumRows; row++) {
        for (int col = 0; col < m_nNumCols; col++) {
            CBoardTile* tile = m_aTiles[col + row * m_nNumCols];
            if (tile) {
                SetTile(tile);
                ShadowizeTile(tile);
            }
        }
    }

    // Redraw ink over board
    RECT rcBoard;
    rcBoard.left   = m_nBoardLeft;
    rcBoard.top    = m_nBoardTop;
    rcBoard.right  = m_nBoardRight;
    rcBoard.bottom = m_nBoardBottom;

    BltBoardToInk(&rcBoard);

    if (m_pInk) {
        m_pInk->DrawInkToSurface(&rcBoard);
    }

    g_pDisplay->BltInk(&rcBoard);

    return S_OK;
}

// ---------------------------------------------------------------------------
// Free function wrappers that call through to g_pCGameBoard
// ---------------------------------------------------------------------------
int BltBoardToInk(RECT* rc)
{
    if (!g_pCGameBoard) return E_FAIL;
    HRESULT hr = g_pCGameBoard->BltBoardToInk(rc);
    if (hr == DDERR_SURFACELOST) {
        g_pCGameBoard->RestoreSurfaces();
    }
    return hr;
}

void AddDisplayUpdateRect(RECT* r)
{
    if (g_pCGameBoard)
        g_pCGameBoard->AddDisplayUpdateRect(r);
}

int BallOnTile(CBoardTile* tile)
{
    if (!g_pCGameBoard) return 0;
    return g_pCGameBoard->BallOnTile(tile);
}

int PointIntersectsWithTileDeflect(const POINT* pt, const CBall* ball)
{
    if (!g_pCGameBoard) return 0;
    return g_pCGameBoard->PointIntersectsWithTile(pt, ball);
}

BitmapRect* GetBitmapRect(int idx)
{
    if (!g_pCGameBoard) return nullptr;
    return g_pCGameBoard->GetBitmapRect(idx);
}

HWND GetMainWindowHwnd()
{
    if (!g_pCGameBoard) return nullptr;
    return g_pCGameBoard->m_hWnd;
}

int AcceptInkInput()
{
    if (!g_pCGameBoard || !g_pCGameBoard->m_pInk) return 0;
    return g_pCGameBoard->m_pInk->m_bInkEnabled;
}

void ShadowizeTile(CBoardTile* tile)
{
    if (g_pCGameBoard)
        g_pCGameBoard->ShadowizeTile(tile);
}

int UpdateBoardTile(CBoardTile* tile)
{
    if (!tile || !g_pCGameBoard) return E_FAIL;

    RECT rc;
    tile->GetBoundingRect(&rc);

    if (g_pCGameBoard->m_nRenderMode == 1) {
        // Blt tile sprite to board buffer
        HRESULT hr = g_pDisplay->BltToBoard(
            (int)tile->m_posX, (int)tile->m_posY,
            g_pGamePiecesSurface, (RECT*)tile->m_pBitmapRect);
        if (FAILED(hr)) return hr;
    }

    // Copy to ink buffer
    HRESULT hr = ::BltBoardToInk(&rc);
    if (FAILED(hr)) return hr;

    // Blt ink to back buffer
    hr = g_pDisplay->BltInk(&rc);
    return hr;
}

// ---------------------------------------------------------------------------
// Collision-related free functions
// ---------------------------------------------------------------------------
CBoardTile* CheckForBallCollisionWithTile(CBall* ball)
{
    if (!ball || !g_pCGameBoard) return nullptr;

    double closestDist = 1e300;
    int closestIdx = -1;
    POINT ptCenter;
    ball->GetCenterPoint(&ptCenter);

    RECT rcBall;
    ball->GetBoundingRect(&rcBall);

    // Check tiles at the 4 corners of the ball's bounding rect
    CBoardTile* tiles[4];
    POINT corners[4];
    corners[0] = { rcBall.left,  rcBall.top };
    corners[1] = { rcBall.right, rcBall.top };
    corners[2] = { rcBall.left,  rcBall.bottom };
    corners[3] = { rcBall.right, rcBall.bottom };

    tiles[0] = g_pCGameBoard->GetTile(rcBall.left,  rcBall.top);
    tiles[1] = g_pCGameBoard->GetTile(rcBall.right, rcBall.top);
    tiles[2] = g_pCGameBoard->GetTile(rcBall.left,  rcBall.bottom);
    tiles[3] = g_pCGameBoard->GetTile(rcBall.right, rcBall.bottom);

    POINT hitPoints[4];

    for (int i = 0; i < 4; i++) {
        if (!tiles[i]) continue;
        int result = tiles[i]->CareAboutCollisions(ball, &corners[i]);
        if (result == COLLISION_DEFLECT) {
            RECT rcTile;
            tiles[i]->GetBoundingRect(&rcTile);
            if (ball->VerifyCollision(&rcTile, &hitPoints[i])) {
                POINT ptTileCenter;
                tiles[i]->GetCenterPoint(&ptTileCenter);
                double dx = (double)(ptTileCenter.x - ptCenter.x);
                double dy = (double)(ptTileCenter.y - ptCenter.y);
                double dist = sqrt(dx * dx + dy * dy);
                if (closestDist > dist) {
                    closestDist = dist;
                    closestIdx = i;
                }
            }
        }
    }

    if (closestIdx != -1) {
        tiles[closestIdx]->SetClosestSide(&hitPoints[closestIdx]);
        tiles[closestIdx]->DeflectBall(ball);
        return tiles[closestIdx];
    }

    return nullptr;
}

CBoardTile* CheckForBallCollisionWithNonDeflectingTile(CBall* ball)
{
    if (!ball || !g_pCGameBoard) return nullptr;

    double closestDist = 1e300;
    int closestIdx = -1;
    POINT ptCenter;
    ball->GetCenterPoint(&ptCenter);

    RECT rcBall;
    ball->GetBoundingRect(&rcBall);

    CBoardTile* tiles[4];
    tiles[0] = g_pCGameBoard->GetTile(rcBall.left,  rcBall.top);
    tiles[1] = g_pCGameBoard->GetTile(rcBall.right, rcBall.top);
    tiles[2] = g_pCGameBoard->GetTile(rcBall.left,  rcBall.bottom);
    tiles[3] = g_pCGameBoard->GetTile(rcBall.right, rcBall.bottom);

    POINT hitPoints[4];

    for (int i = 0; i < 4; i++) {
        if (!tiles[i]) continue;
        int result = tiles[i]->CareAboutCollisions(ball, nullptr);
        if (result == COLLISION_NONDEFLECT) {
            RECT rcTile;
            tiles[i]->GetBoundingRect(&rcTile);
            if (ball->VerifyCollision(&rcTile, &hitPoints[i])) {
                POINT ptTileCenter;
                tiles[i]->GetCenterPoint(&ptTileCenter);
                double dx = (double)(ptTileCenter.x - ptCenter.x);
                double dy = (double)(ptTileCenter.y - ptCenter.y);
                double dist = sqrt(dx * dx + dy * dy);
                if (closestDist > dist) {
                    closestDist = dist;
                    closestIdx = i;
                }
            }
        }
    }

    if (closestIdx != -1) {
        tiles[closestIdx]->SetClosestSide(&hitPoints[closestIdx]);
        tiles[closestIdx]->DeflectBall(ball);
        return tiles[closestIdx];
    }

    return nullptr;
}

int CheckForBallCollisionWithInk(CBall* ball)
{
    if (!ball || !g_pCGameBoard) return 0;

    CInk* pInk = g_pCGameBoard->m_pInk;
    if (!pInk) return 0;

    POINT ptCenter;
    ball->GetCenterPoint(&ptCenter);
    int radius = ball->m_width / 2;

    if (pInk->HitCircleTest(&ptCenter, radius, 0) &&
        ball->Collide(InkHitTest))
    {
        pInk->HitCircleTest(&ptCenter, radius, 1);
        g_pDisplay->BltInk(nullptr);

        RECT rcPlayArea;
        rcPlayArea.left   = g_pCGameBoard->m_nBoardLeft;
        rcPlayArea.top    = g_pCGameBoard->m_nBoardTop;
        rcPlayArea.right  = g_pCGameBoard->m_nBoardRight;
        rcPlayArea.bottom = g_pCGameBoard->m_nBoardBottom;
        AddDisplayUpdateRect(&rcPlayArea);
        return 1;
    }
    return 0;
}

int InkHitTest(const RECT* r)
{
    if (!g_pCGameBoard || !g_pCGameBoard->m_pInk) return 0;

    int radius = (r->right - r->left) / 2;
    POINT center;
    center.x = r->left + radius;
    center.y = r->top + (r->bottom - r->top) / 2;
    if (radius == 0) radius = 1;

    return g_pCGameBoard->m_pInk->HitCircleTest(&center, radius, 0) ? 1 : 0;
}

void GetInkBufferHDC(HDC* phdc)
{
    *phdc = nullptr;
    if (!g_pDisplay) return;

    IDirectDrawSurface7* pSurf = g_pDisplay->GetInkBuffer();
    if (pSurf)
        pSurf->GetDC(phdc);
}

void ReleaseInkBufferHDC(HDC hdc)
{
    if (!g_pDisplay) return;
    IDirectDrawSurface7* pSurf = g_pDisplay->GetInkBuffer();
    if (pSurf)
        pSurf->ReleaseDC(hdc);
}

void PerformStandardWallDeflection(CBoardTile* tile, CBall* ball)
{
    if (!ball || !tile) return;

    ball->InitBallPoints();
    int firstHitIdx = -1;
    int lastHitIdx = -1;
    int hitFound = 0;

    POINT ptCenter;
    ball->GetCenterPoint(&ptCenter);

    BallPoint* pt = ball->GetNextPoint();
    while (pt) {
        POINT testPt;
        testPt.x = ptCenter.x + pt->x;
        testPt.y = ptCenter.y + pt->y;

        if (PointIntersectsWithTileDeflect(&testPt, ball)) {
            if (firstHitIdx == -1) {
                firstHitIdx = ball->GetPrevBallPoint();
                lastHitIdx = firstHitIdx;
            } else {
                lastHitIdx = ball->GetPrevBallPoint();
            }
            hitFound = 1;
        }
        pt = ball->GetNextPoint();
    }

    if (hitFound) {
        int midIdx = (lastHitIdx + firstHitIdx) / 2;
        if (lastHitIdx < firstHitIdx)
            midIdx = (midIdx + 16) % 32;

        BallPoint* deflPt = ball->GetPoint(midIdx);
        ball->Deflect((double)deflPt->x, (double)deflPt->y);
    }
}

void ConvertTileToFloor(CBoardTile* breakWall)
{
    if (!breakWall || !g_pCGameBoard) return;

    // Get alt tile from breakwall (offset +96)
    CBoardTile* altTile = ((CBoardTileBreakWall*)breakWall)->m_pAltTile;

    if (!altTile) {
        // Create a new floor tile
        BitmapRect* pBitmapRect = g_pCGameBoard->GetBitmapRect(0); // floor rect
        altTile = new CBoardTile(SUBTYPEID_FLOOR, breakWall->m_nCol, breakWall->m_nRow, pBitmapRect);
        if (!altTile) return;

        altTile->m_width  = g_pCGameBoard->m_nTileSize;
        altTile->m_height = g_pCGameBoard->m_nTileSize;
        altTile->m_posX   = breakWall->m_posX;
        altTile->m_posY   = breakWall->m_posY;
    }

    delete breakWall;
    g_pCGameBoard->SetTile(altTile);
    g_pCGameBoard->ShadowizeTile(altTile);
}

void ScoreBall(CBall* ball, int scorable)
{
    if (!ball || !g_pCGameBoard) return;

    if (scorable) {
        int points = DrainPoints[ball->m_nColor];
        CScoreManager* pScore = g_pCGameBoard->m_pScoreManager;
        if (pScore) {
            pScore->IncrementScore(points);
        }
    }

    g_pCGameBoard->m_nActiveBallCount--;
    if (g_pCGameBoard->m_nActiveBallCount <= 0) {
        // All balls drained - trigger gold animation
        g_pCGameManager->m_nGameState = 2;
    }
}

void KillPlayer(int cause)
{
    if (!g_pCGameBoard || !g_pCGameManager) return;

    int wasInactive = (g_pCGameManager->m_bBoardActive == 0);
    g_pCGameManager->m_bBoardActive = 0;
    g_pCGameManager->m_nLevelNumber = 0;
    g_pCGameManager->m_nGameState = 0;

    WCHAR szText[512];
    WCHAR szCaption[512];

    if (cause == 0) {
        LoadStringW(g_hInst, IDS_OUTOFTIME, szText, 512);
    } else if (cause == 1) {
        LoadStringW(g_hInst, IDS_WRONGCOLOR, szText, 512);
    }

    if (cause != 2) {
        LoadStringW(g_hInst, IDS_GAMEOVER, szCaption, 512);
        MessageBoxW(g_pCGameBoard->m_hWnd, szText, szCaption, 0);
    }

    // Reset score
    CScoreManager* pScore = g_pCGameBoard->m_pScoreManager;
    if (pScore) {
        pScore->m_nScore = 0;
        pScore->DrawToSurface();
    }

    // Reset tiles
    CTileManager* pTile = g_pCGameBoard->m_pTileManager;
    if (pTile) {
        pTile->m_nTileCount = 0;
        pTile->m_nScoreAccum = 0;
        pTile->DrawToSurface();
    }

    if (cause != 2) {
        // Reload last board
        extern BYTE g_pLastLoadedLevel[];
        extern int g_nLastLoadedLevelSize;
        g_pCGameManager->LoadBoard(g_pLastLoadedLevel, -1);
        g_pCGameManager->m_dwLastTickTime = timeGetTime();
    }

    // Redraw time
    if (g_pCGameBoard->m_pTimeManager) {
        g_pCGameBoard->m_pTimeManager->DrawToSurface();
    }

    if (!wasInactive) {
        g_pCGameManager->m_bBoardActive = 1;
    }
}

void ToggleRLWalls(int colorParam)
{
    if (!g_pCGameBoard) return;

    for (int i = 0; i < g_pCGameBoard->m_nRLWallCount; i++) {
        CBoardTile* tile = g_pCGameBoard->m_aRLWalls[i];
        if (!tile) continue;
        if (tile->m_nColor == colorParam) {
            // Toggle RL wall state
            CBoardTileRLColored* rlTile = (CBoardTileRLColored*)tile;
            rlTile->m_nAnimState = (rlTile->m_nAnimState == 0) ? 1 : 0;
        }
    }
}
