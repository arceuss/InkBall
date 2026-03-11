//
// BallManager.h - CBallManager manages ball spawning and previews
//
#pragma once
#include "stdafx.h"
#include "Ball.h"

#define MAX_BALL_GENERATORS 289
#define MAX_PREVIEW_BALLS   6

class CBallManager : public CGameObject {
public:
    // Surface info (drawn in top bar, 104x42 at position 0,0)
    int          m_nPosX;             // +8
    int          m_nPosY;             // +12
    int          m_nSurfaceW;         // +16 = 104
    int          m_nSurfaceH;         // +20 = 42
    RECT         m_rcBounds;          // +24 = {0,0,104,42}

    // Ball tracking
    int          m_nBallsSpawned;     // +40 (dword[10]) - index of next ball to spawn
    int          m_nTotalBalls;       // +44 (dword[11]) - balls remaining to spawn
    int          m_nSpawnInterval;    // +48 (dword[12]) - ms between spawns
    int          m_nBlinkAccum;       // +52 (dword[13]) - blink timer accumulator
    int          m_nBlinkState;       // +56 (dword[14]) - blink on/off flag
    int          m_pad60;             // alignment padding

    // Preview balls (6 balls shown in the upcoming queue)
    CBall*       m_aPreviewBalls[MAX_PREVIEW_BALLS]; // +64 (qwords[8..13])

    // Ball launchers
    int          m_nNumGenerators;    // +112 (dword[28])
    int          m_padGen;
    CBoardTile*  m_aGenerators[MAX_BALL_GENERATORS]; // +120 (qwords[15..])

    // Spawn state (at high offsets in original binary)
    int          m_bDrawNeeded;       // bool: preview list changed
    int          m_nSpawnTimer;       // countdown to next spawn (ms)
    int          m_bHasSpawned;       // first ball has been spawned
    int          m_nMinSpeed;         // minimum ball speed
    int          m_nMaxSpeed;         // maximum ball speed

    CBallManager();

    HRESULT InitSurface();
    void    UpdateBallList();
    void    UpdateBallPositions(int deltaMs);
    void    DrawToSurface();
    void    SetBallSpeed(CBall* ball, double angle);
    void    UpdateObject(int deltaMs) override;
};
