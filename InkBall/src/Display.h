//
// Display.h - CDisplay and CSurface (DirectDraw 7 wrappers)
// Reconstructed from PDB symbols and decompiled code
//
#pragma once
#include "stdafx.h"

class CSurface {
public:
    IDirectDrawSurface7* m_pSurface;   // offset 0
    BOOL                 m_bColorKeyed; // offset +36 (dwords)
    // padding to match original ~144 byte layout
    BYTE _pad[128];

    CSurface();
    ~CSurface();

    HRESULT Create(IDirectDraw7* pDD, DDSURFACEDESC2* pDesc);
    HRESULT Clear();
    HRESULT DrawBitmap(HDC hSrcDC);
    HRESULT SetColorKey();   // sets DDCKEY_SRCBLT with magenta 0xFF00FF
    DWORD   ConvertGDIColor();
    IDirectDrawSurface7* GetDDrawSurface() { return m_pSurface; }
};

class CDisplay {
public:
    // vtable at offset 0
    IDirectDraw7*        m_pDD;           // offset +8 (qword 1)
    IDirectDrawSurface7* m_pFrontBuffer;  // offset +16 (qword 2)
    IDirectDrawSurface7* m_pBackBuffer;   // offset +24 (qword 3)
    IDirectDrawSurface7* m_pSpareBuffer;   // offset +32 (qword 4)
    IDirectDrawSurface7* m_pInkBuffer;    // offset +40 (qword 5)
    IDirectDrawSurface7* m_pBoardBuffer;  // offset +48 (qword 6)
    HWND                 m_hWnd;          // offset +56 (qword 7)
    BYTE _pad1[56];                       // padding to reach dword offsets
    RECT                 m_rcWindow;      // offset +128 (dwords 16-19)
    int                  m_bWindowed;     // offset +144 (dword 20)

    CDisplay();
    virtual ~CDisplay();

    virtual HRESULT DestroyObjects();
    HRESULT CreateWindowedDisplay(HWND hWnd, int width, int height);
    HRESULT CreateSurface(CSurface** ppSurface, DWORD width, DWORD height);
    HRESULT CreateSurfaceFromBitmap(CSurface** ppSurface, LPCWSTR strBMP, int width, int height);
    HRESULT Present(RECT* prcSource);
    HRESULT Blt(int x, int y, IDirectDrawSurface7* pSurf, RECT* prcSrc, DWORD dwFlags = 0);
    HRESULT Blt(int x, int y, CSurface* pSurf, RECT* prcSrc);
    HRESULT BltToBoard(int x, int y, CSurface* pSurf, RECT* prcSrc);
    HRESULT ClearInk(RECT* prc = nullptr);
    HRESULT BltInk(RECT* prc);
    HRESULT CreatePaletteFromBitmap(IDirectDrawPalette** ppPalette, LPCWSTR strBMP);
    HRESULT UpdateBounds();
    DWORD   ConvertGDIColor(COLORREF color);

    IDirectDraw7*        GetDirectDraw()   { return m_pDD; }
    IDirectDrawSurface7* GetFrontBuffer()  { return m_pFrontBuffer; }
    IDirectDrawSurface7* GetBackBuffer()   { return m_pBackBuffer; }
    IDirectDrawSurface7* GetInkBuffer()    { return m_pInkBuffer; }
    IDirectDrawSurface7* GetBoardBuffer()  { return m_pBoardBuffer; }
};

BOOL fPortraitMode();
