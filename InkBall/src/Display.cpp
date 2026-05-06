//
// Display.cpp - CDisplay and CSurface DirectDraw 7 wrapper implementations
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"

// ---------------------------------------------------------------------------
// fPortraitMode - check if display is rotated 90/270 degrees
// ---------------------------------------------------------------------------
BOOL fPortraitMode()
{
    DEVMODEW dm = {};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsExW(nullptr, ENUM_CURRENT_SETTINGS, &dm, EDS_ROTATEDMODE)) {
        if (dm.dmFields & DM_DISPLAYORIENTATION) {
            return (dm.dmDisplayOrientation == DMDO_90 || dm.dmDisplayOrientation == DMDO_270);
        }
    }
    // Fallback: compare screen dimensions
    int cx = GetSystemMetrics(SM_CXSCREEN);
    int cy = GetSystemMetrics(SM_CYSCREEN);
    return (cy > cx);
}

// ---------------------------------------------------------------------------
// CSurface
// ---------------------------------------------------------------------------
CSurface::CSurface()
    : m_pSurface(nullptr), m_bColorKeyed(FALSE)
{
}

CSurface::~CSurface()
{
    if (m_pSurface) {
        m_pSurface->Release();
        m_pSurface = nullptr;
    }
}

HRESULT CSurface::Create(IDirectDraw7* pDD, DDSURFACEDESC2* pddsd)
{
    HRESULT hr = pDD->CreateSurface(pddsd, &m_pSurface, nullptr);
    return hr;
}

HRESULT CSurface::Clear()
{
    if (!m_pSurface) return E_POINTER;
    DDBLTFX ddbltfx = {};
    ddbltfx.dwSize = sizeof(ddbltfx);
    ddbltfx.dwFillColor = 0;
    return m_pSurface->Blt(nullptr, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &ddbltfx);
}

HRESULT CSurface::DrawBitmap(HDC hBitmapDC)
{
    if (!m_pSurface) return E_POINTER;
    HDC hdc;
    HRESULT hr = m_pSurface->GetDC(&hdc);
    if (FAILED(hr)) return hr;

    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    m_pSurface->GetSurfaceDesc(&ddsd);

    // Get bitmap dimensions
    BITMAP bm;
    HGDIOBJ hObj = GetCurrentObject(hBitmapDC, OBJ_BITMAP);
    GetObjectW(hObj, sizeof(bm), &bm);

    StretchBlt(hdc, 0, 0, ddsd.dwWidth, ddsd.dwHeight,
               hBitmapDC, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);

    m_pSurface->ReleaseDC(hdc);
    return S_OK;
}

HRESULT CSurface::SetColorKey()
{
    if (!m_pSurface) return E_POINTER;
    DDCOLORKEY ddck;
    ddck.dwColorSpaceLowValue = ConvertGDIColor();
    ddck.dwColorSpaceHighValue = ddck.dwColorSpaceLowValue;
    m_bColorKeyed = TRUE;
    return m_pSurface->SetColorKey(DDCKEY_SRCBLT, &ddck);
}

DWORD CSurface::ConvertGDIColor()
{
    // Convert magenta (RGB 255,0,255) to native surface color
    if (!m_pSurface) return 0;
    COLORREF rgbMagenta = RGB(255, 0, 255);
    HDC hdc;
    if (FAILED(m_pSurface->GetDC(&hdc))) return 0;

    // Set a single pixel to magenta, then read back the native format value
    COLORREF crOld = GetPixel(hdc, 0, 0);
    SetPixel(hdc, 0, 0, rgbMagenta);
    m_pSurface->ReleaseDC(hdc);

    // Lock and read the pixel
    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    HRESULT hr = m_pSurface->Lock(nullptr, &ddsd, DDLOCK_WAIT, nullptr);
    DWORD dwColor = 0;
    if (SUCCEEDED(hr)) {
        dwColor = *(DWORD*)ddsd.lpSurface;
        m_pSurface->Unlock(nullptr);
    }

    // Restore old pixel
    if (SUCCEEDED(m_pSurface->GetDC(&hdc))) {
        SetPixel(hdc, 0, 0, crOld);
        m_pSurface->ReleaseDC(hdc);
    }
    return dwColor;
}

// ---------------------------------------------------------------------------
// CDisplay
// ---------------------------------------------------------------------------
CDisplay::CDisplay()
    : m_pDD(nullptr), m_pFrontBuffer(nullptr), m_pBackBuffer(nullptr),
      m_pSpareBuffer(nullptr), m_pInkBuffer(nullptr), m_pBoardBuffer(nullptr),
      m_hWnd(nullptr), m_bWindowed(FALSE)
{
    SetRectEmpty(&m_rcWindow);
}

CDisplay::~CDisplay()
{
    DestroyObjects();
}

HRESULT CDisplay::DestroyObjects()
{
    if (m_pBoardBuffer)  { m_pBoardBuffer->Release();  m_pBoardBuffer = nullptr; }
    if (m_pInkBuffer)    { m_pInkBuffer->Release();    m_pInkBuffer = nullptr; }
    if (m_pSpareBuffer)  { m_pSpareBuffer->Release();  m_pSpareBuffer = nullptr; }
    if (m_pBackBuffer)   { m_pBackBuffer->Release();   m_pBackBuffer = nullptr; }
    if (m_pFrontBuffer)  { m_pFrontBuffer->Release();  m_pFrontBuffer = nullptr; }

    if (m_pDD) {
        m_pDD->SetCooperativeLevel(m_hWnd, DDSCL_NORMAL);
        m_pDD->Release();
        m_pDD = nullptr;
    }
    return S_OK;
}

HRESULT CDisplay::CreateWindowedDisplay(HWND hWnd, int nWidth, int nHeight)
{
    DestroyObjects();

    HRESULT hr = DirectDrawCreateEx(nullptr, (void**)&m_pDD, IID_IDirectDraw7, nullptr);
    if (FAILED(hr)) return hr;

    hr = m_pDD->SetCooperativeLevel(hWnd, DDSCL_NORMAL);
    if (FAILED(hr)) return hr;

    // Adjust and position the window
    RECT rc = { 0, 0, nWidth, nHeight };
    LONG exStyle = GetWindowLongW(hWnd, GWL_EXSTYLE);
    BOOL bMenu = GetMenu(hWnd) != nullptr;
    LONG style = GetWindowLongW(hWnd, GWL_STYLE);
    AdjustWindowRectEx(&rc, style, bMenu, exStyle);
    SetWindowPos(hWnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);

    // Ensure the window stays within the desktop work area
    RECT rcWork;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    GetWindowRect(hWnd, &rc);
    if (rc.left < rcWork.left) rc.left = rcWork.left;
    if (rc.top < rcWork.top)   rc.top = rcWork.top;
    SetWindowPos(hWnd, nullptr, rc.left, rc.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    // Create primary (front buffer) surface
    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS;
    ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    hr = m_pDD->CreateSurface(&ddsd, &m_pFrontBuffer, nullptr);
    if (FAILED(hr)) return hr;

    // Create back buffer (offscreen)
    ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    ddsd.dwWidth = nWidth;
    ddsd.dwHeight = nHeight;
    if (fPortraitMode())
        ddsd.ddsCaps.dwCaps |= DDSCAPS_OWNDC;

    hr = m_pDD->CreateSurface(&ddsd, &m_pBackBuffer, nullptr);
    if (FAILED(hr)) return hr;

    // Original windowed path creates front/back/ink/board surfaces here;
    // offset +32 remains unused in this path.
    m_pSpareBuffer = nullptr;

    // Ink buffer
    hr = m_pDD->CreateSurface(&ddsd, &m_pInkBuffer, nullptr);
    if (FAILED(hr)) return hr;

    // Board buffer
    hr = m_pDD->CreateSurface(&ddsd, &m_pBoardBuffer, nullptr);
    if (FAILED(hr)) return hr;

    // Create and attach clipper for windowed mode
    IDirectDrawClipper* pClipper = nullptr;
    hr = m_pDD->CreateClipper(0, &pClipper, nullptr);
    if (FAILED(hr)) return hr;
    hr = pClipper->SetHWnd(0, hWnd);
    if (SUCCEEDED(hr))
        hr = m_pFrontBuffer->SetClipper(pClipper);
    pClipper->Release();
    if (FAILED(hr)) return hr;

    m_hWnd = hWnd;
    m_bWindowed = TRUE;
    UpdateBounds();
    return S_OK;
}

HRESULT CDisplay::CreateSurface(CSurface** ppSurface, DWORD dwWidth, DWORD dwHeight)
{
    if (!ppSurface) return E_INVALIDARG;
    if (!m_pDD) return E_FAIL;

    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    ddsd.dwWidth = dwWidth;
    ddsd.dwHeight = dwHeight;
    if (fPortraitMode())
        ddsd.ddsCaps.dwCaps |= DDSCAPS_OWNDC;

    CSurface* pNew = new CSurface();
    HRESULT hr = pNew->Create(m_pDD, &ddsd);
    if (FAILED(hr)) {
        delete pNew;
        *ppSurface = nullptr;
        return hr;
    }
    *ppSurface = pNew;
    return S_OK;
}

HRESULT CDisplay::CreateSurfaceFromBitmap(CSurface** ppSurface, LPCWSTR /*pszBmp*/,
                                           int /*nUnused*/, int /*nFlags*/)
{
    if (!ppSurface) return E_INVALIDARG;
    if (!m_pDD) return E_FAIL;
    *ppSurface = nullptr;

    // Load the game pieces bitmap from resource IDB_GAMEPIECES (501)
    HMODULE hMod = GetModuleHandleW(nullptr);
    HBITMAP hBmp = (HBITMAP)LoadImageW(hMod, MAKEINTRESOURCEW(IDB_GAMEPIECES),
                                        IMAGE_BITMAP, 381, 400, LR_CREATEDIBSECTION);
    if (!hBmp) {
        hBmp = (HBITMAP)LoadImageW(nullptr, MAKEINTRESOURCEW(IDB_GAMEPIECES),
                                    IMAGE_BITMAP, 381, 400, LR_CREATEDIBSECTION | LR_SHARED);
        if (!hBmp) return E_FAIL;
    }

    BITMAP bm = {};
    GetObjectW(hBmp, sizeof(bm), &bm);

    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    ddsd.dwWidth = bm.bmWidth;
    ddsd.dwHeight = bm.bmHeight;

    CSurface* pNew = new CSurface();
    HRESULT hr = pNew->Create(m_pDD, &ddsd);
    if (FAILED(hr)) {
        delete pNew;
        DeleteObject(hBmp);
        return hr;
    }

    // Blit bitmap to surface using GDI
    HDC hBmpDC = CreateCompatibleDC(nullptr);
    HGDIOBJ hOld = SelectObject(hBmpDC, hBmp);
    hr = pNew->DrawBitmap(hBmpDC);
    SelectObject(hBmpDC, hOld);
    DeleteDC(hBmpDC);

    if (FAILED(hr)) {
        delete pNew;
        DeleteObject(hBmp);
        return hr;
    }

    DeleteObject(hBmp);
    *ppSurface = pNew;
    return S_OK;
}

HRESULT CDisplay::Present(RECT* prcSrc)
{
    if (!m_pFrontBuffer || !m_pBackBuffer) return E_POINTER;

    if (prcSrc) {
        if (!m_bWindowed) return E_NOINTERFACE;

        RECT rcDst, rcSrc;
        CopyRect(&rcDst, prcSrc);
        OffsetRect(&rcDst, m_rcWindow.left, m_rcWindow.top);
        IntersectRect(&rcSrc, &rcDst, &m_rcWindow);
        CopyRect(&rcDst, &rcSrc);
        OffsetRect(&rcDst, -m_rcWindow.left, -m_rcWindow.top);

        // Apply size factor for scaling
        RECT rcDstScaled;
        rcDstScaled.left   = m_rcWindow.left + (int)((double)rcDst.left / dSizeFactor);
        rcDstScaled.top    = m_rcWindow.top  + (int)((double)rcDst.top / dSizeFactor);
        rcDstScaled.right  = rcDstScaled.left + (int)((double)(rcSrc.right - rcSrc.left) / dSizeFactor);
        rcDstScaled.bottom = rcDstScaled.top  + (int)((double)(rcSrc.bottom - rcSrc.top) / dSizeFactor);

        return m_pFrontBuffer->Blt(&rcDstScaled, m_pBackBuffer, &rcDst,
                                   DDBLT_WAIT, nullptr);
    } else {
        // Full present
        while (true) {
            HRESULT hr;
            if (m_bWindowed) {
                RECT rcDst;
                rcDst.left   = m_rcWindow.left;
                rcDst.top    = m_rcWindow.top;
                rcDst.right  = rcDst.left + (int)((double)(m_rcWindow.right - m_rcWindow.left) / dSizeFactor);
                rcDst.bottom = rcDst.top  + (int)((double)(m_rcWindow.bottom - m_rcWindow.top) / dSizeFactor);
                hr = m_pFrontBuffer->Blt(&rcDst, m_pBackBuffer, nullptr, DDBLT_WAIT, nullptr);
            } else {
                hr = m_pFrontBuffer->Flip(nullptr, 0);
            }

            if (hr == DDERR_SURFACELOST)
                return DDERR_SURFACELOST;
            if (hr != DDERR_WASSTILLDRAWING)
                return hr;
        }
    }
}

HRESULT CDisplay::Blt(int x, int y, IDirectDrawSurface7* pSrcSurface, RECT* prcSrc, DWORD dwFlags)
{
    if (!m_pBackBuffer) return E_POINTER;
    DWORD bltFlags = (dwFlags & 1) ? (DDBLT_KEYSRC | DDBLT_WAIT) : DDBLT_WAIT;

    // If prcSrc is nullptr, query source surface dimensions for dest rect
    if (!prcSrc) {
        DDSURFACEDESC2 ddsd = {};
        ddsd.dwSize = sizeof(ddsd);
        pSrcSurface->GetSurfaceDesc(&ddsd);
        RECT rcDst = { (LONG)x, (LONG)y,
                       (LONG)(x + (LONG)ddsd.dwWidth),
                       (LONG)(y + (LONG)ddsd.dwHeight) };
        return m_pBackBuffer->Blt(&rcDst, pSrcSurface, nullptr, bltFlags, nullptr);
    }

    RECT rcDst = { (LONG)x, (LONG)y,
                   (LONG)(x + (prcSrc->right - prcSrc->left)),
                   (LONG)(y + (prcSrc->bottom - prcSrc->top)) };
    return m_pBackBuffer->Blt(&rcDst, pSrcSurface, prcSrc, bltFlags, nullptr);
}

HRESULT CDisplay::Blt(int x, int y, CSurface* pSrc, RECT* prcSrc)
{
    if (!pSrc) return E_INVALIDARG;
    DWORD flags = pSrc->m_bColorKeyed ? 1 : 0;
    return Blt(x, y, pSrc->m_pSurface, prcSrc, flags);
}

HRESULT CDisplay::BltToBoard(int x, int y, CSurface* pSrc, RECT* prcSrc)
{
    CSurface* pGamePieces = g_pGamePiecesSurface;
    if (!pGamePieces || !m_pBoardBuffer) return E_INVALIDARG;
    DWORD bltFlags = pGamePieces->m_bColorKeyed ? (DDBLT_KEYSRC | DDBLT_WAIT) : DDBLT_WAIT;
    RECT rcDst = { (LONG)x, (LONG)y,
                   (LONG)(x + (prcSrc->right - prcSrc->left)),
                   (LONG)(y + (prcSrc->bottom - prcSrc->top)) };
    return m_pBoardBuffer->Blt(&rcDst, pGamePieces->m_pSurface, prcSrc, bltFlags, nullptr);
}

HRESULT CDisplay::ClearInk(RECT* prc)
{
    if (!m_pInkBuffer || !m_pBoardBuffer) return E_POINTER;
    return m_pInkBuffer->Blt(prc, m_pBoardBuffer, prc, DDBLT_WAIT, nullptr);
}

HRESULT CDisplay::BltInk(RECT* prc)
{
    if (!m_pBackBuffer || !m_pInkBuffer) return E_POINTER;
    return m_pBackBuffer->Blt(prc, m_pInkBuffer, prc, DDBLT_WAIT, nullptr);
}

HRESULT CDisplay::CreatePaletteFromBitmap(IDirectDrawPalette** /*ppPalette*/, LPCWSTR /*pszBmp*/)
{
    // The original creates a palette from the bitmap for 8-bit mode.
    // On modern systems in 32-bit mode this is unused.
    return S_OK;
}

HRESULT CDisplay::UpdateBounds()
{
    if (m_hWnd) {
        GetClientRect(m_hWnd, &m_rcWindow);
        ClientToScreen(m_hWnd, (POINT*)&m_rcWindow.left);
        ClientToScreen(m_hWnd, (POINT*)&m_rcWindow.right);
    }
    return S_OK;
}

DWORD CDisplay::ConvertGDIColor(COLORREF cr)
{
    if (!m_pBackBuffer) return 0;
    HDC hdc;
    if (FAILED(m_pBackBuffer->GetDC(&hdc))) return 0;
    COLORREF crOld = GetPixel(hdc, 0, 0);
    SetPixel(hdc, 0, 0, cr);
    m_pBackBuffer->ReleaseDC(hdc);

    DDSURFACEDESC2 ddsd = {};
    ddsd.dwSize = sizeof(ddsd);
    DWORD dwColor = 0;
    if (SUCCEEDED(m_pBackBuffer->Lock(nullptr, &ddsd, DDLOCK_WAIT, nullptr))) {
        dwColor = *(DWORD*)ddsd.lpSurface;
        m_pBackBuffer->Unlock(nullptr);
    }

    if (SUCCEEDED(m_pBackBuffer->GetDC(&hdc))) {
        SetPixel(hdc, 0, 0, crOld);
        m_pBackBuffer->ReleaseDC(hdc);
    }
    return dwColor;
}
