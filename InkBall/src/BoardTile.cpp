//
// BoardTile.cpp - CBoardTile and all derived tile class implementations
// Handles tile collision detection, deflection behavior, and animation
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "BoardTile.h"
#include "Ball.h"
#include "ScoreManager.h"

// ---------------------------------------------------------------------------
// CalcUnsqrtDistance - squared distance between two points (no sqrt)
// ---------------------------------------------------------------------------
static __int64 CalcUnsqrtDistance(POINT* a, POINT* b)
{
    __int64 dx = (__int64)(a->x - b->x);
    __int64 dy = (__int64)(a->y - b->y);
    return dx * dx + dy * dy;
}

// ===========================================================================
//  CBoardTile - base tile class
// ===========================================================================

CBoardTile::CBoardTile()
{
    m_nClosestSide = 0;
    m_nSubType = 0;
    m_nFlags = 0;
    m_nCol = 0;
    m_nRow = 0;
    m_pad92 = 0;
}

CBoardTile::CBoardTile(int subType, int col, int row, BitmapRect* pBitmapRect)
{
    m_nSubType = subType;
    m_nCol = col;
    m_nRow = row;
    m_pBitmapRect = pBitmapRect;
    m_nClosestSide = 0;
    m_nFlags = 0;
    m_pad92 = 0;

    if (g_pCGameBoard) {
        m_width  = g_pCGameBoard->m_nTileSize;
        m_height = g_pCGameBoard->m_nTileSize;
        m_posX = (double)(col * g_pCGameBoard->m_nTileSize + g_pCGameBoard->m_nBoardLeft);
        m_posY = (double)(row * g_pCGameBoard->m_nTileSize + g_pCGameBoard->m_nBoardTop);
    }
}

// ---------------------------------------------------------------------------
// SetClosestSide - determine which side of tile is nearest to a given point
// ---------------------------------------------------------------------------
void CBoardTile::SetClosestSide(POINT* pt)
{
    RECT rc;
    GetBoundingRect(&rc);

    POINT test;
    int minDist = INT_MAX;
    int side = 0;

    // Top edge
    test.x = pt->x;
    test.y = rc.top;
    int d = CalcUnsqrtDistance(pt, &test);
    if (d < minDist) { minDist = d; side = 0; }

    // Right edge
    test.x = rc.right;
    test.y = pt->y;
    d = CalcUnsqrtDistance(pt, &test);
    if (d < minDist) { minDist = d; side = 1; }

    // Bottom edge
    test.x = pt->x;
    test.y = rc.bottom;
    d = CalcUnsqrtDistance(pt, &test);
    if (d < minDist) { minDist = d; side = 2; }

    // Left edge
    test.x = rc.left;
    test.y = pt->y;
    d = CalcUnsqrtDistance(pt, &test);
    if (d < minDist) { minDist = d; side = 3; }

    m_nClosestSide = side;
}

// ---------------------------------------------------------------------------
// Base DeflectBall - resets tallness (floor tile perspective adjust)
// ---------------------------------------------------------------------------
void CBoardTile::DeflectBall(CBall* ball)
{
    ball->SetTallness(0);
}

// ---------------------------------------------------------------------------
// Base CareAboutCollisions - checks if ball has initialized collision points
// Returns NONDEFLECT (1) if ball is ready for collision, else NONE (0)
// ---------------------------------------------------------------------------
int CBoardTile::CareAboutCollisions(CBall* ball, POINT* /*pt*/)
{
    if (!ball) return COLLISION_NONE;
    return (ball->m_nPointIndex != 0) ? 1 : 0;
}

// ===========================================================================
//  CBoardTileWall - solid colored wall
// ===========================================================================

void CBoardTileWall::DeflectBall(CBall* ball)
{
    // If wall has a color, paint the ball that color
    int wallColor = m_nColor;
    if (wallColor) {
        ball->m_nColor = wallColor;
        ball->m_pBitmapRect = g_pCGameBoard->GetBitmapRect(wallColor + 2);
    }
    PerformStandardWallDeflection(this, ball);
}

// ===========================================================================
//  CBoardTileBreakWall - destructible wall
// ===========================================================================

void CBoardTileBreakWall::DeflectBall(CBall* ball)
{
    PerformStandardWallDeflection(this, ball);

    // If wall has no color, or ball color matches wall color, break it
    int wallColor = m_nColor;
    if (!wallColor || wallColor == ball->m_nColor) {
        ConvertTileToFloor(this);

        // Score the break
        int points = BreakPoints[ball->m_nColor];
        if (g_pCGameBoard && g_pCGameBoard->m_pScoreManager)
            g_pCGameBoard->m_pScoreManager->IncrementScore(points);
    }
}

// ===========================================================================
//  CBoardTileDrain - ball sink with gravity attraction
// ===========================================================================

void CBoardTileDrain::DeflectBall(CBall* ball)
{
    RECT rc;
    GetBoundingRect(&rc);

    // Determine drain hole corner based on sub-type (orientation)
    // Sub-type values 2-5 map to the four corners
    int cornerX, cornerY;
    int orient = m_nSubType;

    if (orient == 2 || orient == 4)
        cornerX = rc.right;
    else
        cornerX = rc.left;

    if (orient == 2 || orient == 3)
        cornerY = rc.bottom;
    else
        cornerY = rc.top;

    // Get ball center and compute distance to drain hole
    POINT ptBall;
    ball->GetCenterPoint(&ptBall);
    int dx = ptBall.x - cornerX;
    int dy = ptBall.y - cornerY;
    double dist = sqrt((double)(dx * dx + dy * dy));

    // Choose bitmap: far = normal ball sprite, close = draining sprite
    int bmpIdx;
    if (dist > 42.0)
        bmpIdx = ball->m_nColor + 2;
    else
        bmpIdx = ball->m_nColor + 7;

    ball->m_pBitmapRect = &g_CBitmapRects[bmpIdx];

    // Check proximity to drain center
    double halfSize = (double)ball->m_width * 0.5;
    if (halfSize + dist <= 12.0) {
        // Ball has reached the drain - score or kill
        int drainColor = m_nColor;
        if (drainColor != ball->m_nColor && drainColor && ball->m_nColor) {
            // Wrong color drain
            KillPlayer(1);
        } else {
            // Correct drain (or gray drain)
            ScoreBall(ball, drainColor);
            ball->m_bActive = 0;
            if (drainColor && ball->m_nColor)
                ToggleRLWalls(drainColor);
        }
    } else if (dist <= 32.0) {
        // Ball is being attracted toward drain hole
        double invDistSq = 1.0 / (dist * dist);
        ball->m_velX = ball->m_velX * 0.993 - (double)dx * invDistSq * 25.0;
        ball->m_velY = ball->m_velY * 0.993 - (double)dy * invDistSq * 25.0;
        int tallness = (int)Round(0.0 - 3.0 / dist * 8.0);
        ball->SetTallness(tallness);
    }
}

// ===========================================================================
//  CBoardTileChevron - directional velocity boost
// ===========================================================================

void CBoardTileChevron::DeflectBall(CBall* ball)
{
    static const double BOOST = 3.0;
    static const double MAX_VEL = 400.0;

    switch (m_nOrientation) {
    case 0: // Up
        ball->m_velY -= BOOST;
        if (fabs(ball->m_velY) > MAX_VEL)
            ball->m_velY = ball->m_velY / fabs(ball->m_velY) * MAX_VEL;
        break;
    case 1: // Down
        ball->m_velY += BOOST;
        if (fabs(ball->m_velY) > MAX_VEL)
            ball->m_velY = ball->m_velY / fabs(ball->m_velY) * MAX_VEL;
        break;
    case 2: // Left
        ball->m_velX -= BOOST;
        if (fabs(ball->m_velX) > MAX_VEL)
            ball->m_velX = ball->m_velX / fabs(ball->m_velX) * MAX_VEL;
        break;
    case 3: // Right
        ball->m_velX += BOOST;
        if (fabs(ball->m_velX) > MAX_VEL)
            ball->m_velX = ball->m_velX / fabs(ball->m_velX) * MAX_VEL;
        break;
    }
}

// ===========================================================================
//  CBoardTileBumper - partial-width wall, deflects different-color balls
// ===========================================================================

void CBoardTileBumper::DeflectBall(CBall* ball)
{
    PerformStandardWallDeflection(this, ball);
}

int CBoardTileBumper::CareAboutCollisions(CBall* ball, POINT* pt)
{
    if (!ball) return COLLISION_NONE;

    POINT ptCenter;
    GetCenterPoint(&ptCenter);
    ball->GetCenterPoint(&ptCenter);   // overwrite with ball center

    RECT rc;
    GetBoundingRect(&rc);

    int shrink = m_width / 3;

    if (m_nOrientation == 0) {
        // Horizontal bumper
        if (!m_nColor || m_nColor == ball->m_nColor) return 0;
        if (!pt) return 2;
        rc.top += shrink;
        rc.bottom -= shrink;
        if (!PointInRect(pt->x, pt->y, &rc)) return 0;
        return 2;
    }
    else if (m_nOrientation == 2) {
        // Vertical bumper
        if (!m_nColor || m_nColor == ball->m_nColor) return 0;
        if (!pt) return 2;
        rc.left += shrink;
        rc.right -= shrink;
        if (!PointInRect(pt->x, pt->y, &rc)) return 0;
        return 2;
    }

    return 0;
}

// ===========================================================================
//  CBoardTileOWF - one-way floor
// ===========================================================================

void CBoardTileOWF::DeflectBall(CBall* ball)
{
    PerformStandardWallDeflection(this, ball);
}

int CBoardTileOWF::CareAboutCollisions(CBall* ball, POINT* pt)
{
    if (!ball) return COLLISION_NONE;

    POINT ptCenter;
    GetCenterPoint(&ptCenter);
    ball->GetCenterPoint(&ptCenter);   // overwrite with ball center

    RECT rc;
    GetBoundingRect(&rc);

    int shrink = (int)((double)m_width / 1.6);
    int result = 2;  // default: DEFLECT
    bool passThroughSide = false;

    // Check direction and ball position/velocity
    switch (m_nDirection) {
    case 0: // Up passthrough (blocks downward movement)
        rc.bottom -= shrink;
        if (ptCenter.y < (rc.bottom + rc.top) / 2) {
            // Ball is in upper half - check if moving upward (allowed)
            if (ball->m_velY <= 0.0)
                passThroughSide = true;  // moving up = allowed → check color
            else
                return 2;  // moving down through top = DEFLECT
        } else {
            passThroughSide = true;  // ball in lower half → check color
        }
        break;

    case 1: // Down passthrough (blocks upward movement)
        rc.top += shrink;
        if (ptCenter.y > (rc.top + rc.bottom) / 2) {
            // Ball is in lower half - check if moving downward
            if (ball->m_velY >= 0.0)
                passThroughSide = true;
            else
                return 2;
        } else {
            passThroughSide = true;
        }
        break;

    case 2: // Left passthrough (blocks rightward movement)
        rc.right -= shrink;
        if (ptCenter.x < (rc.right + rc.left) / 2) {
            if (ball->m_velX <= 0.0)
                passThroughSide = true;
            else
                return 2;
        } else {
            passThroughSide = true;
        }
        break;

    case 3: // Right passthrough (blocks leftward movement)
        rc.left += shrink;
        if (ptCenter.x > (rc.left + rc.right) / 2) {
            if (ball->m_velX >= 0.0)
                passThroughSide = true;
            else
                return 2;
        } else {
            passThroughSide = true;
        }
        break;

    default:
        return 0;
    }

    // Color/position check for pass-through determination
    if (passThroughSide) {
        int owfColor = m_nColor;
        if (!owfColor || owfColor == ball->m_nColor)
            return 0;  // no color or matching → pass
        if (pt && !PointInRect(pt->x, pt->y, &rc))
            return 0;  // point not in narrowed rect → pass
    }

    return result;
}

// ===========================================================================
//  CBoardTileRLColored - colored raise/lower toggle wall
// ===========================================================================

CBoardTileRLColored::CBoardTileRLColored(int col, int row, BitmapRect* pBitmapRect,
                                         int tileColor, int initState)
    : m_nElapsed(0), m_nAnimState(initState != 0 ? 2 : 0)
{
    m_nColor   = tileColor;
    m_nFlags   = initState;   // animation frame (0=lowered, 4=raised)
    m_nSubType = 7;
    m_nCol     = col;
    m_nRow     = row;
    m_pBitmapRect = pBitmapRect;

    // Add to update list for per-frame animation
    if (g_pCGameBoard) {
        g_pCGameBoard->AddGameObjectToUpdateList(this);

        // Add to RL wall tracking list
        if (g_pCGameBoard->m_nRLWallCount < MAX_TILES) {
            g_pCGameBoard->m_aRLWalls[g_pCGameBoard->m_nRLWallCount] = this;
            g_pCGameBoard->m_nRLWallCount++;
        }
    }
}

void CBoardTileRLColored::DeflectBall(CBall* ball)
{
    PerformStandardWallDeflection(this, ball);
}

int CBoardTileRLColored::CareAboutCollisions(CBall* /*ball*/, POINT* /*pt*/)
{
    // Deflect when raised (m_nFlags > 0 means animation frame > 0)
    return (m_nFlags > 0) ? COLLISION_DEFLECT : COLLISION_NONE;
}

void CBoardTileRLColored::UpdateObject(int deltaMs)
{
    int prevFrame = m_nFlags;   // current animation frame (0-4)
    m_nElapsed += deltaMs;

    if (m_nAnimState == 0) {
        // State 0: lowering / fully lowered
        if (prevFrame > 0 && (unsigned int)m_nElapsed > 0x32u) {
            m_nFlags = prevFrame - 1;
            m_nElapsed = 0;
        }
    }
    else if (m_nAnimState == 1) {
        // State 1: waiting for ball to leave tile before raising
        if (!BallOnTile(this)) {
            m_nAnimState = 2;
            m_nElapsed = 0;
        }
    }
    else {
        // State 2: raising
        if (prevFrame < 4 && (unsigned int)m_nElapsed > 0x32u) {
            m_nFlags = prevFrame + 1;
            m_nElapsed = 0;
        }
    }

    // If frame changed, update bitmap and shadow
    int newFrame = m_nFlags;
    if (newFrame != prevFrame) {
        m_pBitmapRect = GetBitmapRect(5 * newFrame + m_nColor + 77);
        UpdateBoardTile(this);
        ShadowizeTile(this);
    }
}

// ===========================================================================
//  CBoardTileRLGray - timed raise/lower toggle wall (gray, no color)
// ===========================================================================

CBoardTileRLGray::CBoardTileRLGray(int col, int row, BitmapRect* pBitmapRect,
                                   int initState, int timerUp, int timerDown)
    : m_nElapsed(0), m_nAnimElapsed(0),
      m_nAnimState(initState != 0 ? 2 : 0),
      m_nTimerUp(timerUp), m_nTimerDown(timerDown)
{
    m_nColor   = 0;            // gray (no color)
    m_nFlags   = initState;    // animation frame (0=lowered, 4=raised)
    m_nSubType = 7;
    m_nCol     = col;
    m_nRow     = row;
    m_pBitmapRect = pBitmapRect;

    // Add to update list for per-frame animation
    if (g_pCGameBoard) {
        g_pCGameBoard->AddGameObjectToUpdateList(this);
    }
}

void CBoardTileRLGray::DeflectBall(CBall* ball)
{
    PerformStandardWallDeflection(this, ball);
}

int CBoardTileRLGray::CareAboutCollisions(CBall* /*ball*/, POINT* /*pt*/)
{
    return (m_nFlags > 0) ? COLLISION_DEFLECT : COLLISION_NONE;
}

void CBoardTileRLGray::UpdateObject(int deltaMs)
{
    int prevFrame = m_nFlags;   // current animation frame (0-4)
    m_nElapsed += deltaMs;
    unsigned int elapsed = (unsigned int)m_nElapsed;
    m_nAnimElapsed += deltaMs;

    if (m_nAnimState == 0) {
        // State 0: lowered phase — wait for down timer to expire
        if (elapsed >= (unsigned int)m_nTimerDown) {
            // Timer expired → start raising (go to state 1: raised+waiting)
            m_nAnimState = 1;
            m_nElapsed = 0;
        }
        else if (prevFrame > 0 && (unsigned int)m_nAnimElapsed > 0x32u) {
            // Animate lowering
            m_nFlags = prevFrame - 1;
            m_nAnimElapsed = 0;
        }
    }
    else if (m_nAnimState == 1) {
        // State 1: raised, waiting for ball to clear
        if (elapsed <= (unsigned int)m_nTimerUp) {
            // Timer not yet expired — check if ball has left
            if (!BallOnTile(this)) {
                m_nAnimState = 2;
                m_nElapsed = 0;
                m_nAnimElapsed = 0;
            }
        }
        else {
            // Timer expired while waiting — force lower
            m_nAnimState = 0;
            m_nElapsed = 0;
        }
    }
    else {
        // State 2: raising phase
        if (elapsed >= (unsigned int)m_nTimerUp) {
            // Raising phase timer expired → go to lowered
            m_nAnimState = 0;
            m_nElapsed = 0;
            m_nAnimElapsed = 0;
        }
        else if (prevFrame < 4 && (unsigned int)m_nAnimElapsed > 0x32u) {
            // Animate raising
            m_nFlags = prevFrame + 1;
            m_nAnimElapsed = 0;
        }
    }

    // If frame changed, update bitmap and shadow (gray uses no color offset)
    int newFrame = m_nFlags;
    if (newFrame != prevFrame) {
        m_pBitmapRect = GetBitmapRect(5 * newFrame + 77);
        UpdateBoardTile(this);
        ShadowizeTile(this);
    }
}
