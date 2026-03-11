//
// Ball.h - CBall and related movement classes
//
#pragma once
#include "stdafx.h"
#include "BoardTile.h"

#define BALL_NUM_POINTS 32

//
// BallPoints - Circular buffer of perimeter test points for collision detection
//
struct BallPoints {
    BallPoint points[BALL_NUM_POINTS];
    int       nCurrent;
    int       nCount;

    BallPoints() : nCurrent(0), nCount(BALL_NUM_POINTS) {
        memset(points, 0, sizeof(points));
    }
    BallPoints(int count);
};

//
// CMovingObject - adds velocity and previous-position tracking
//
class CMovingObject : public CBoardObject {
public:
    double m_prevPosX;      // offset +88
    double m_prevPosY;      // offset +96
    double m_savePosX;      // offset +104
    double m_savePosY;      // offset +112
    int    m_saveWidth;     // offset +120
    int    m_saveHeight;    // offset +124
    double m_velX;          // offset +128
    double m_velY;          // offset +136
    int    m_nRefCount;     // offset +148 (dword +37)

    CMovingObject() : m_prevPosX(0), m_prevPosY(0), m_savePosX(0), m_savePosY(0),
                      m_saveWidth(0), m_saveHeight(0), m_velX(0), m_velY(0), m_nRefCount(0) {}

    void GetMovementRect(RECT* rc);
    void PrepareToMove();
};

//
// CBall - The ball object
// Total size: 0x1B8 (440 bytes)
//
class CBall : public CMovingObject {
public:
    int         m_bActive;     // offset +172 (dword +43)
    int         m_bAlive;      // offset +176 (dword +44)
    int         m_nBallIndex;  // offset +180 (dword +45)
    int         m_pad184[2];   // padding
    int         m_nBallColor;  // offset +192 (dword +48)
    int         m_nTallness;   // used for collision geometry
    BallPoints  m_ballPoints;  // collision test points
    int         m_nPointIndex; // current test point index

    CBall();
    CBall(BitmapRect* pBitmapRect, int color, int visible, int size);

    ULONG Release();
    void  Deflect(double dx, double dy);
    void  UpdateObject(int deltaMs) override;
    int   CheckBoardBounds();
    int   Collide(CBall* other);
    int   VerifyCollision(RECT* tileRect, POINT* hitPoint);
    int   Collide(int (*hitTestFunc)(const RECT*));
    void  SetTallness(int tallness);
    void  InitBallPoints();
    BallPoint* GetNextPoint();
    BallPoint* GetCurrBallPoint();
    int GetPrevBallPoint();
    BallPoint* GetPoint(int index);
};
