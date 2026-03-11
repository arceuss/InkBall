//
// BoardTile.h - CBoardObject, CBoardTile, and all derived tile classes
//
#pragma once
#include "stdafx.h"
#include "Globals.h"

//
// CGameObject - base class for all game objects (virtual UpdateObject)
//
class CGameObject {
public:
    virtual void UpdateObject(int deltaMs) {}
    virtual ~CGameObject() {}
};

//
// CBoardObject - adds position, size, scale, bounding rect
// Layout matches decompiled offsets exactly (96 bytes for CBoardTile)
//
class CBoardObject : public CGameObject {
public:
    double   m_posX;       // offset +8  (double)
    double   m_posY;       // offset +16 (double)
    int      m_width;      // offset +24 (dword +6)
    int      m_height;     // offset +28 (dword +7)
    BitmapRect*  m_pBitmapRect; // offset +32 (qword +4) pointer to BitmapRect
    int      m_nBitmapIndex; // offset +40 (dword +10)
    int      m_nDummy44;   // offset +44 (dword +11)
    int      m_nColor;     // offset +48 (dword +12)  
    int      m_pad52[1];   // padding
    double   m_scaleX;     // offset +56 (double)
    double   m_scaleY;     // offset +64 (double)

    CBoardObject() {
        m_posX = 0.0;
        m_posY = 0.0;
        m_pBitmapRect = nullptr;
        m_nDummy44 = 0;
        m_nColor = 0;
        m_width = 32;
        m_height = 32;
        m_scaleX = 1.0;
        m_scaleY = 1.0;
        m_nBitmapIndex = 0;
    }

    void GetCenterPoint(POINT* pt);
    void GetBoundingRect(RECT* rc);
};

//
// CBoardTile - base tile on the game board
// Total size: 0x60 (96) bytes
//
class CBoardTile : public CBoardObject {
public:
    int  m_nClosestSide; // offset +72 (dword +18)
    int  m_nSubType;     // offset +76 (dword +19) tile type identifier
    int  m_nFlags;       // offset +80 (dword +20) tile behavior flags
    int  m_nCol;         // offset +84 (dword +21)
    int  m_nRow;         // offset +88 (dword +22)
    int  m_pad92;        // padding

    CBoardTile();
    CBoardTile(int subType, int col, int row, BitmapRect* pBitmapRect);

    virtual void DeflectBall(CBall* ball);
    virtual int  CareAboutCollisions(CBall* ball = nullptr, POINT* pt = nullptr);

    void SetClosestSide(POINT* pt);
};

//
// CBoardTileWall - solid wall tile, deflects balls
//
class CBoardTileWall : public CBoardTile {
public:
    CBoardTileWall() {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override { return COLLISION_DEFLECT; }
};

//
// CBoardTileBreakWall - destructible wall (0x68 = 104 bytes, extra qword for alt tile)
//
class CBoardTileBreakWall : public CBoardTile {
public:
    CBoardTile* m_pAltTile;  // offset +96 (qword +12)

    CBoardTileBreakWall() : m_pAltTile(nullptr) {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override { return COLLISION_DEFLECT; }
};

//
// CBoardTileDrain - ball sink, scores or kills player
//
class CBoardTileDrain : public CBoardTile {
public:
    CBoardTileDrain() {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override { return COLLISION_NONDEFLECT; }
};

//
// CBoardTileChevron - redirector (0x68 bytes, has orientation)
//
class CBoardTileChevron : public CBoardTile {
public:
    int m_nOrientation; // offset +96 (dword +24)

    CBoardTileChevron() : m_nOrientation(0) {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override { return COLLISION_NONDEFLECT; }
};

//
// CBoardTileBumper - acts like wall but with special geometry (0x68 bytes)
//
class CBoardTileBumper : public CBoardTile {
public:
    int m_nOrientation; // offset +96 (dword +24) 0=horiz, 2=vert

    CBoardTileBumper() : m_nOrientation(0) {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override;
};

//
// CBoardTileOWF - one-way floor (0x68 bytes)
//
class CBoardTileOWF : public CBoardTile {
public:
    int m_nDirection;  // offset +96 (dword +24)

    CBoardTileOWF() : m_nDirection(0) {}
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override;
};

//
// CBoardTileRLColored - colored toggle wall (0x68 bytes)
//
class CBoardTileRLColored : public CBoardTile {
public:
    int m_nElapsed;    // offset +96  (dword[24]) animation frame timer
    int m_nAnimState;  // offset +100 (dword[25]) 0=lowering, 1=waiting, 2=raising

    CBoardTileRLColored() : m_nElapsed(0), m_nAnimState(0) {}
    CBoardTileRLColored(int col, int row, BitmapRect* pBitmapRect, int tileColor, int initState);

    void UpdateObject(int deltaMs) override;
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override;
};

//
// CBoardTileRLGray - timed toggle wall (0x78 = 120 bytes)
//
class CBoardTileRLGray : public CBoardTile {
public:
    int m_nElapsed;      // offset +96  (dword[24]) main elapsed timer
    int m_nAnimElapsed;  // offset +100 (dword[25]) frame animation timer
    int m_nAnimState;    // offset +104 (dword[26]) 0=lowered, 1=raised+waiting, 2=raising
    int m_nTimerUp;      // offset +108 (dword[27]) raise-phase duration ms
    int m_nTimerDown;    // offset +112 (dword[28]) lower-phase duration ms

    CBoardTileRLGray() : m_nElapsed(0), m_nAnimElapsed(0), m_nAnimState(0),
                         m_nTimerUp(500), m_nTimerDown(500) {}
    CBoardTileRLGray(int col, int row, BitmapRect* pBitmapRect,
                     int initState, int timerUp, int timerDown);

    void UpdateObject(int deltaMs) override;
    void DeflectBall(CBall* ball) override;
    int  CareAboutCollisions(CBall* ball, POINT* pt) override;
};
