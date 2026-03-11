//
// BallManager.cpp - CBallManager implementation
// Handles ball spawning queue, preview rendering, and speed assignment
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "BoardTile.h"
#include "Ball.h"
#include "BallManager.h"
#include "TimeManager.h"

// ---------------------------------------------------------------------------
// CBallManager constructor
// ---------------------------------------------------------------------------
CBallManager::CBallManager()
{
    m_nPosX = 0;
    m_nPosY = 0;
    m_nSurfaceW = 104;
    m_nSurfaceH = 42;
    m_rcBounds = { 0, 0, 104, 42 };

    m_nBallsSpawned = 0;
    m_nTotalBalls = 0;
    m_nSpawnInterval = 4;
    m_nBlinkAccum = 0;
    m_nBlinkState = 0;
    m_pad60 = 0;

    m_nNumGenerators = 0;
    m_padGen = 0;

    m_bDrawNeeded = 0;
    m_nSpawnTimer = 0;
    m_bHasSpawned = 0;
    m_nMinSpeed = 150;
    m_nMaxSpeed = 150;

    // Create the BallManager DDraw surface
    InitSurface();

    // Create 6 preview ball objects
    for (int i = 0; i < MAX_PREVIEW_BALLS; i++) {
        try {
            CBall* ball = new CBall(nullptr, 0, 0, 18);
            m_aPreviewBalls[i] = ball;
            if (ball) {
                ball->m_nRefCount++;
            }
        }
        catch (...) {
            // Clean up on allocation failure
            for (int j = 0; j < i; j++) {
                if (m_aPreviewBalls[j]) {
                    m_aPreviewBalls[j]->Release();
                    m_aPreviewBalls[j] = nullptr;
                }
            }
            break;
        }
    }

    // Zero generator array
    memset(m_aGenerators, 0, sizeof(m_aGenerators));
}

// ---------------------------------------------------------------------------
// InitSurface - create the ball manager surface via DirectDraw
// ---------------------------------------------------------------------------
HRESULT CBallManager::InitSurface()
{
    if (!g_pDisplay) return E_FAIL;

    // Create the BallManager surface (104x42 pixels)
    HRESULT hr = g_pDisplay->CreateSurface(&g_pBallManagerSurface, m_nSurfaceW, m_nSurfaceH);
    return hr;
}

// ---------------------------------------------------------------------------
// UpdateBallList - rotate preview balls to show upcoming spawns
// ---------------------------------------------------------------------------
void CBallManager::UpdateBallList()
{
    // Shift preview balls: move each to the previous slot
    CBall* last = m_aPreviewBalls[0];
    for (int i = 0; i < MAX_PREVIEW_BALLS - 1; i++) {
        CBall* next = m_aPreviewBalls[i + 1];
        m_aPreviewBalls[i] = next;
        next->m_bActive = 0;
    }
    m_aPreviewBalls[MAX_PREVIEW_BALLS - 1] = last;
    last->m_bActive = 0;

    // Update preview ball colors from the game board's ball list
    int spawned = m_nBallsSpawned;
    int count = 0;
    for (int i = spawned; i < spawned + m_nTotalBalls && count < MAX_PREVIEW_BALLS; i++, count++) {
        CBall* gameBall = g_pCGameBoard->GetBall(i);
        if (gameBall) {
            m_aPreviewBalls[count]->m_nColor = gameBall->m_nColor;
            m_aPreviewBalls[count]->m_bActive = 1;
        }
    }
}

// ---------------------------------------------------------------------------
// UpdateBallPositions - animate preview balls sliding into position
// ---------------------------------------------------------------------------
void CBallManager::UpdateBallPositions(int deltaMs)
{
    double dt = (double)deltaMs / 1000.0;

    // First preview ball: animate toward its target position (104, 14)
    CBall* first = m_aPreviewBalls[0];
    if (first->m_posX > 6.0) {
        first->m_velX -= 6.0;
        first->m_posX += dt * first->m_velX;
        first->m_posY += dt * first->m_velY;
    } else {
        first->m_velX = 0.0;
        first->m_posX = 6.0;
    }

    // Chain subsequent balls: each follows the previous ball
    for (int i = 1; i < MAX_PREVIEW_BALLS; i++) {
        CBall* prev = m_aPreviewBalls[i - 1];
        CBall* curr = m_aPreviewBalls[i];

        double targetX = prev->m_posX + (double)prev->m_width + 0.0;
        if (targetX < curr->m_posX) {
            curr->m_velX -= (double)(MAX_PREVIEW_BALLS - i);
            curr->m_posX += dt * curr->m_velX;
            curr->m_posY += dt * curr->m_velY;
        } else {
            curr->m_velX = 0.0;
            curr->m_posX = targetX;
        }
    }
}

// ---------------------------------------------------------------------------
// DrawToSurface - render preview balls onto the ball manager surface
// ---------------------------------------------------------------------------
void CBallManager::DrawToSurface()
{
    if (!g_pBallManagerSurface || !g_pGamePiecesSurface) return;

    IDirectDrawSurface7* pDest = g_pBallManagerSurface->GetDDrawSurface();
    IDirectDrawSurface7* pSrc  = g_pGamePiecesSurface->GetDDrawSurface();
    if (!pDest || !pSrc) return;

    // Clear the surface with the ball-manager panel background (rect 106)
    RECT rcBg = { g_CBitmapRects[106].left, g_CBitmapRects[106].top,
                  g_CBitmapRects[106].right, g_CBitmapRects[106].bottom };
    pDest->Blt(&m_rcBounds, pSrc, &rcBg, 0, nullptr);

    // Draw each visible preview ball
    for (int i = 0; i < MAX_PREVIEW_BALLS; i++) {
        CBall* ball = m_aPreviewBalls[i];
        if (!ball->m_bActive) continue;
        if (i == 0 && m_nBlinkState) continue;  // blink first ball

        RECT rcDest;
        ball->GetBoundingRect(&rcDest);
        if (rcDest.left >= 104) continue;  // off-screen

        // Get the ball sprite rect
        int spriteIdx = ball->m_nColor + 12;
        RECT rcSprite = { g_CBitmapRects[spriteIdx].left, g_CBitmapRects[spriteIdx].top,
                          g_CBitmapRects[spriteIdx].right, g_CBitmapRects[spriteIdx].bottom };

        // Clip right edge
        if (rcDest.right > 104)
            rcSprite.right = 104 - rcDest.right + rcSprite.right;

        pDest->BltFast((DWORD)(int)ball->m_posX, (DWORD)(int)ball->m_posY,
                       pSrc, &rcSprite, 0);
    }

    AddDisplayUpdateRect(&m_rcBounds);
}

// ---------------------------------------------------------------------------
// SetBallSpeed - assign random or directional speed to a ball
// ---------------------------------------------------------------------------
void CBallManager::SetBallSpeed(CBall* ball, double angle)
{
    double speed;
    if (m_nMaxSpeed == m_nMinSpeed)
        speed = (double)m_nMaxSpeed;
    else
        speed = (double)(m_nMinSpeed + (int)GetRandomNumber(m_nMaxSpeed - m_nMinSpeed));

    if (angle == -1.0) {
        // Random direction
        double vx = (double)((int)GetRandomNumber(100)) / 100.0 * speed;
        ball->m_velX = vx;
        ball->m_velY = sqrt(speed * speed - vx * vx);

        if (GetRandomNumber(2))
            ball->m_velX = -ball->m_velX;
        if (GetRandomNumber(2))
            ball->m_velY = -ball->m_velY;
    } else {
        // Specific angle
        if (angle == 0.0) angle = 360.0;

        if (angle > 270.0) {
            ball->m_velX = -sind(360.0 - angle) * speed;
            ball->m_velY = -cosd(360.0 - angle) * speed;
        } else if (angle > 180.0) {
            ball->m_velX = -cosd(270.0 - angle) * speed;
            ball->m_velY =  sind(270.0 - angle) * speed;
        } else if (angle > 90.0) {
            ball->m_velX =  sind(180.0 - angle) * speed;
            ball->m_velY =  cosd(180.0 - angle) * speed;
        } else {
            ball->m_velX =  cosd(90.0 - angle) * speed;
            ball->m_velY = -sind(90.0 - angle) * speed;
        }
    }
}

// ---------------------------------------------------------------------------
// UpdateObject - per-frame update: spawn timer, blink, and ball launching
// ---------------------------------------------------------------------------
void CBallManager::UpdateObject(int deltaMs)
{
    // If draw needed flag is set, refresh the preview list
    if (m_bDrawNeeded) {
        UpdateBallList();

        // Initialize preview ball positions
        m_aPreviewBalls[0]->m_posX = 104.0;
        m_aPreviewBalls[0]->m_posY = 14.0;
        for (int i = 1; i < MAX_PREVIEW_BALLS; i++) {
            CBall* prev = m_aPreviewBalls[i - 1];
            m_aPreviewBalls[i]->m_posX = prev->m_posX + (double)prev->m_width + 0.0;
            m_aPreviewBalls[i]->m_posY = 14.0;
        }
        m_nBlinkState = 0;
        m_bDrawNeeded = 0;
    }

    if (m_nTotalBalls <= 0) {
        // All balls spawned - start the game timer
        if (g_pCGameBoard && g_pCGameBoard->m_pTimeManager)
            g_pCGameBoard->m_pTimeManager->m_bRunning = 1;
        goto draw;
    }

    // Animate preview ball sliding
    UpdateBallPositions(deltaMs);

    // Count down spawn timer
    m_nSpawnTimer -= deltaMs;

    // Blink the first preview ball near spawn time
    if (m_nSpawnTimer <= 800) {
        m_nBlinkAccum += deltaMs;
        if ((unsigned int)m_nBlinkAccum >= 100u) {
            m_nBlinkState = (m_nBlinkState == 0) ? 1 : 0;
            m_nBlinkAccum = 0;
        }
    }

    // Time to spawn a ball
    if (m_nSpawnTimer <= 0 && m_nNumGenerators > 0) {
        // Pick a random launcher tile
        CBoardTile* launcher = m_aGenerators[(int)GetRandomNumber(m_nNumGenerators)];

        // If a ball is already on the launcher, retry next frame
        if (BallOnTile(launcher)) {
            m_nSpawnTimer = 0;
        } else {
            // Get the next ball from the game board
            int ballIdx = m_nBallsSpawned;
            m_nBallsSpawned = ballIdx + 1;
            CBall* ball = g_pCGameBoard->GetBall(ballIdx);

            // Position ball at launcher center
            if (m_nNumGenerators > 0) {
                POINT ptLauncher;
                launcher->GetCenterPoint(&ptLauncher);
                int halfSize = ball->m_width / 2;
                ball->m_posX = (double)(ptLauncher.x - halfSize);
                ball->m_posY = (double)(ptLauncher.y - halfSize);
            }

            // Assign random speed
            SetBallSpeed(ball, -1.0);

            // Activate the ball
            ball->m_bAlive = 1;
            ball->m_bActive = 1;
            m_nTotalBalls--;
            m_nSpawnTimer = m_nSpawnInterval;
            m_nBlinkState = 0;

            // Refresh preview list
            UpdateBallList();

            // Start game timer on first spawn
            if (!m_bHasSpawned) {
                m_bHasSpawned = 1;
                if (g_pCGameBoard && g_pCGameBoard->m_pTimeManager)
                    g_pCGameBoard->m_pTimeManager->m_bRunning = 1;
            }
        }
    }

draw:
    DrawToSurface();
}
