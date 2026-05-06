//
// Ball.cpp - CBall and BallPoints implementation
// Handles ball physics, collision detection, and deflection
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "Ball.h"

// ---------------------------------------------------------------------------
// BallPoints constructor - builds 32 perimeter test points for a circle
// ---------------------------------------------------------------------------
BallPoints::BallPoints(int diameter)
    : nCurrent(0), nCount(BALL_NUM_POINTS)
{
    double r = (double)diameter * 0.5;
    int neg_r = (int)(-r);

    // Point 0: (-r, 0)
    points[0].x = neg_r;
    points[0].y = 0;

    // Points 1-7: octant 0  (angles 11.25, 22.5, 33.75, 45, 56.25, 67.5, 78.75)
    double angles[] = { 11.25, 22.5, 33.75, 45.0, 56.25, 67.5, 78.75 };
    for (int i = 0; i < 7; i++) {
        points[1 + i].x = (int)(-cosd(angles[i]) * r);
        points[1 + i].y = (int)(-sind(angles[i]) * r);
    }

    // Point 8: (0, -r)
    points[8].x = 0;
    points[8].y = neg_r;

    // Points 9-15: mirror of points 7-1 (x negated)
    for (int i = 0; i < 7; i++) {
        points[9 + i].x = -points[7 - i].x;
        points[9 + i].y =  points[7 - i].y;
    }

    // Point 16: (r, 0)
    points[16].x = (int)r;
    points[16].y = 0;

    // Points 17-23: mirror of points 15-9 (y negated)
    for (int i = 0; i < 7; i++) {
        points[17 + i].x =  points[15 - i].x;
        points[17 + i].y = -points[15 - i].y;
    }

    // Point 24: (0, r)
    points[24].x = 0;
    points[24].y = (int)r;

    // Points 25-31: mirror of points 23-17 (x negated)
    for (int i = 0; i < 7; i++) {
        points[25 + i].x = -points[23 - i].x;
        points[25 + i].y =  points[23 - i].y;
    }
}

// ---------------------------------------------------------------------------
// CBall constructor variants
// ---------------------------------------------------------------------------
CBall::CBall()
    : m_bActive(0), m_bAlive(0), m_nBallIndex(0),
      m_nTallness(0), m_nPointIndex(0)
{
    memset(m_aCollisionFlags, 0, sizeof(m_aCollisionFlags));
}

CBall::CBall(BitmapRect* pBitmapRect, int color, int addToMoveList, int size)
    : m_bActive(0), m_bAlive(0), m_nBallIndex(0),
      m_nTallness(0), m_nPointIndex(0), m_ballPoints(size)
{
    m_pBitmapRect = pBitmapRect;
    m_nColor = color;
    m_width = size;
    m_height = size;
    m_saveWidth = size;
    m_saveHeight = size;
    m_scaleX = 1.0;
    m_scaleY = 1.0;
    memset(m_aCollisionFlags, 0, sizeof(m_aCollisionFlags));

    // dwords [148] = 0 already
    // m_nRefCount (dword +37) = default from CMovingObject

    if (addToMoveList && g_pCGameBoard) {
        // Add to moving object list
        if (g_pCGameBoard->m_nMovingObjectCount < MAX_MOVING_OBJECTS) {
            g_pCGameBoard->m_aMovingObjects[g_pCGameBoard->m_nMovingObjectCount] = this;
            g_pCGameBoard->m_nMovingObjectCount++;
        }
    }
}

// ---------------------------------------------------------------------------
// Release - Reference-counted destroy
// ---------------------------------------------------------------------------
ULONG CBall::Release()
{
    m_nRefCount--;
    ULONG ref = m_nRefCount;
    if (ref == 0) {
        delete this;
    }
    return ref;
}

// ---------------------------------------------------------------------------
// Deflect - Reflect velocity vector about the normal (dx, dy)
// ---------------------------------------------------------------------------
void CBall::Deflect(double dx, double dy)
{
    double vx = m_velX;
    double vy = m_velY;
    double dot2 = (vx * dx + vy * dy) * 2.0 / (dx * dx + dy * dy);
    m_velX = vx - dot2 * dx;
    m_velY = vy - dot2 * dy;
}

// ---------------------------------------------------------------------------
// UpdateObject - Per-frame ball update (physics body)
// ---------------------------------------------------------------------------
void CBall::UpdateObject(int deltaMs)
{
    if (!m_bActive) return;

    double dt = (double)deltaMs / 1000.0;

    // Save previous position
    m_prevPosX = m_posX;
    m_prevPosY = m_posY;

    // Integrate velocity
    m_posX += m_velX * dt;
    m_posY += m_velY * dt;

    // Check board boundary collisions
    if (CheckBoardBounds())
        return;

    // Add reference for collision checks
    m_nRefCount++;

    // Check non-deflecting tile collisions (drains, chevrons)
    CheckForBallCollisionWithNonDeflectingTile(this);

    // Only check further if we actually moved
    if ((int)m_posX != (int)m_prevPosX || (int)m_posY != (int)m_prevPosY) {
        // Check ball-vs-ball collisions
        for (int i = 0; i < g_pCGameBoard->m_nBallCount; i++) {
            if (i != m_nBallIndex) {
                CBall* other = g_pCGameBoard->GetBall(i);
                if (other && other->m_bActive) {
                    Collide(other);
                }
            }
        }

        // Check ink collisions
        CheckForBallCollisionWithInk(this);

        // Check deflecting tile collisions (walls)
        CheckForBallCollisionWithTile(this);
    }

    // Release reference
    Release();
}

// ---------------------------------------------------------------------------
// CheckBoardBounds - Bounce off playing field edges
// ---------------------------------------------------------------------------
int CBall::CheckBoardBounds()
{
    if (!g_pCGameBoard) return 0;

    int bounced = 0;
    int boardLeft   = g_pCGameBoard->m_nBoardLeft;
    int boardTop    = g_pCGameBoard->m_nBoardTop;
    int boardRight  = g_pCGameBoard->m_nBoardRight;
    int boardBottom = g_pCGameBoard->m_nBoardBottom;

    // X bounds
    if (m_posX < (double)boardLeft) {
        m_posX = (double)boardLeft;
        m_velX = -m_velX;
        bounced = 1;
    } else {
        int maxX = boardRight - m_width;
        if (m_posX > (double)maxX) {
            m_posX = (double)(maxX - 1);
            m_velX = -m_velX;
            bounced = 1;
        }
    }

    // Y bounds
    if (m_posY < (double)boardTop) {
        m_posY = (double)boardTop;
        m_velY = -m_velY;
        bounced = 1;
    } else {
        int maxY = boardBottom - m_height;
        if (m_posY > (double)maxY) {
            m_posY = (double)(maxY - 1);
            m_velY = -m_velY;
            bounced = 1;
        }
    }

    return bounced;
}

// ---------------------------------------------------------------------------
// Collide(CBall*) - Ball-to-ball elastic collision
// ---------------------------------------------------------------------------
int CBall::Collide(CBall* other)
{
    if (!other) return 0;

    // Check if balls intersect
    double r1 = (double)m_width * 0.5;
    double r2 = (double)other->m_width * 0.5;
    double dx = m_posX - other->m_posX;
    double dy = m_posY - other->m_posY;
    double dist = sqrt(dx * dx + dy * dy);

    if (r1 + r2 <= dist) {
        // Not intersecting - clear collision flags
        if (other->m_nBallIndex >= 0 && other->m_nBallIndex < MAX_BALLS)
            m_aCollisionFlags[other->m_nBallIndex] = 0;
        if (m_nBallIndex >= 0 && m_nBallIndex < MAX_BALLS)
            other->m_aCollisionFlags[m_nBallIndex] = 0;
        return 0;
    }

    // Check if moving towards each other
    double approach = (other->m_posX - m_posX) * m_velX + (other->m_posY - m_posY) * m_velY;
    if (approach <= 0.0)
        return 1;

    // Compute center-to-center vector
    double cx = r1 + m_posX - (r2 + other->m_posX);
    double cy = r1 + m_posY - (r2 + other->m_posY);
    double cdist = sqrt(cx * cx + cy * cy);
    if (cdist == 0.0) return 1;

    double nx = cx / cdist;
    double ny = cy / cdist;

    double mass1 = m_scaleX;  // uses scale as mass proxy
    double mass2 = other->m_scaleX;
    double v1n = m_velX * nx + m_velY * ny;
    double v2n = other->m_velX * nx + other->m_velY * ny;
    double impulse = (v1n - v2n) * 2.0 / (mass1 + mass2);

    m_velX -= mass2 * impulse * nx;
    m_velY -= impulse * other->m_scaleX * ny;
    other->m_velX += mass1 * impulse * nx;
    other->m_velY += impulse * m_scaleX * ny;

    // Set collision flags
    if (other->m_nBallIndex >= 0 && other->m_nBallIndex < MAX_BALLS)
        m_aCollisionFlags[other->m_nBallIndex] = 1;
    if (m_nBallIndex >= 0 && m_nBallIndex < MAX_BALLS)
        other->m_aCollisionFlags[m_nBallIndex] = 1;

    return 1;
}

// ---------------------------------------------------------------------------
// VerifyCollision - Check if any ball perimeter point is inside the rect
// ---------------------------------------------------------------------------
int CBall::VerifyCollision(RECT* tileRect, POINT* hitPoint)
{
    POINT ptCenter;
    GetCenterPoint(&ptCenter);

    for (int i = 0; i < m_ballPoints.nCount; i++) {
        BallPoint* pt = GetPoint(i);
        hitPoint->x = ptCenter.x + pt->x;
        hitPoint->y = ptCenter.y + pt->y;
        if (PointInRect(hitPoint->x, hitPoint->y, tileRect))
            return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Collide(hitTestFunc) - Test ball perimeter against a hit-test callback
// Used for ink collision detection
// ---------------------------------------------------------------------------
int CBall::Collide(int (*hitTestFunc)(const RECT*))
{
    InitBallPoints();
    int firstHitIdx = -1;
    int lastHitIdx = -1;
    int hitFound = 0;

    POINT ptCenter;
    GetCenterPoint(&ptCenter);

    BallPoint* pt = GetNextPoint();
    while (pt) {
        RECT rc;
        rc.left   = ptCenter.x + pt->x;
        rc.right  = ptCenter.x + pt->x;
        rc.top    = ptCenter.y + pt->y;
        rc.bottom = ptCenter.y + pt->y;

        if (hitTestFunc(&rc)) {
            if (firstHitIdx == -1) {
                firstHitIdx = GetPrevBallPoint();
                lastHitIdx = firstHitIdx;
            } else {
                lastHitIdx = GetPrevBallPoint();
            }
            hitFound = 1;
        }
        pt = GetNextPoint();
    }

    if (hitFound) {
        int midIdx = (lastHitIdx + firstHitIdx) / 2;
        if (lastHitIdx < firstHitIdx)
            midIdx = (midIdx + 16) % 32;

        BallPoint* deflPt = GetPoint(midIdx);
        Deflect((double)deflPt->x, (double)deflPt->y);
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// SetTallness - Adjust ball size for perspective effect
// ---------------------------------------------------------------------------
void CBall::SetTallness(int tallness)
{
    int delta = tallness - m_nTallness;
    if (delta == 0) return;

    m_width  += 2 * delta;
    m_height += 2 * delta;
    m_posX -= (double)delta;
    m_posY -= (double)delta;

    CheckBoardBounds();
    m_nTallness = tallness;

    // Rebuild ball points for new size
    m_ballPoints = BallPoints(m_width);
}

// ---------------------------------------------------------------------------
// InitBallPoints - Find the starting index for collision scan
// Starts from the direction the ball is moving towards
// ---------------------------------------------------------------------------
void CBall::InitBallPoints()
{
    BallPoint* pts = m_ballPoints.points;
    int bestIdx = 0;
    float bestDot = (float)((double)pts[1].x * m_velX + (double)pts[1].y * m_velY);

    // Use original formula: find the point index most aligned with velocity
    float firstDot = (float)((double)pts[0].x * m_velX + (double)pts[0].y * m_velY);
    bestDot = firstDot;

    for (int i = 1; i < 32; i++) {
        float dot = (float)((double)pts[i].x * m_velX + (double)pts[i].y * m_velY);
        if (dot > bestDot) {
            bestDot = dot;
            bestIdx = i;
        }
    }

    // Start 8 points before the best alignment (quarter turn back)
    m_ballPoints.nCurrent = bestIdx - 8;
    if (m_ballPoints.nCurrent < 0)
        m_ballPoints.nCurrent += 32;

    m_nPointIndex = 0;
}

// ---------------------------------------------------------------------------
// GetNextPoint - Iterator over 17 perimeter points (half-circle + 1)
// ---------------------------------------------------------------------------
BallPoint* CBall::GetNextPoint()
{
    if (m_nPointIndex > 16) {
        m_nPointIndex = 0;
        return nullptr;
    }

    int idx = (m_nPointIndex + m_ballPoints.nCurrent) % 32;
    m_nPointIndex++;
    return &m_ballPoints.points[idx];
}

// ---------------------------------------------------------------------------
// GetCurrBallPoint - Current scan index
// ---------------------------------------------------------------------------
BallPoint* CBall::GetCurrBallPoint()
{
    int idx = (m_ballPoints.nCurrent + m_nPointIndex) % 32;
    return &m_ballPoints.points[idx];
}

// ---------------------------------------------------------------------------
// GetPrevBallPoint - Previous scan index (returns index, not pointer)
// ---------------------------------------------------------------------------
int CBall::GetPrevBallPoint()
{
    int idx = (m_ballPoints.nCurrent + m_nPointIndex) % 32;
    if (idx == 0) idx = 31;
    else idx--;
    return idx;
}

// ---------------------------------------------------------------------------
// GetPoint - Get a specific perimeter point by index
// ---------------------------------------------------------------------------
BallPoint* CBall::GetPoint(int index)
{
    return &m_ballPoints.points[index % 32];
}
