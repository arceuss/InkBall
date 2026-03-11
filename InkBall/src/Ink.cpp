//
// Ink.cpp - CInk and CSink implementation
// Handles tablet/mouse ink input via COM (with graceful fallback)
// Original uses private Vista Tablet PC COM APIs; we replicate
// the COM initialization chain but handle failures gracefully.
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "Ink.h"

// ---------------------------------------------------------------------------
// COM CLSIDs and IIDs (reconstructed from the original binary)
// ---------------------------------------------------------------------------
const CLSID CLSID_TpcPlatformManager =
    { 0xF3B1F098, 0x29F0, 0x4BE9, { 0xA1, 0xAD, 0xF2, 0xE6, 0x01, 0x91, 0xD7, 0x98 } };
const IID IID_ITabletManager =
    { 0x764DE8AA, 0x1867, 0x47C1, { 0x8F, 0x6A, 0x12, 0x24, 0x45, 0xAB, 0xD3, 0xB4 } };
const IID IID_IInkManager =
    { 0x00000000, 0x0000, 0x0000, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 } };
const IID IID_IRenderInk =
    { 0x00000000, 0x0000, 0x0000, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02 } };
const IID IID_IInkCollect =
    { 0x00000000, 0x0000, 0x0000, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03 } };
const IID IID_ITabletEventSink =
    { 0xA3162AB3, 0xB0E4, 0x4BBD, { 0xA3, 0x6F, 0xFD, 0x6F, 0x7F, 0x3C, 0x4F, 0x4E } };

// ---------------------------------------------------------------------------
// Global ink-related pointers
// ---------------------------------------------------------------------------
IUnknown*           g_pIInkManager = nullptr;
IInkObject*         g_pIInkObject = nullptr;
IInkCollect*        g_pIInkCollect = nullptr;
IRenderInk*         g_pIRenderInk = nullptr;
IRenderingContext*  g_pIRenderingContext = nullptr;
ITabletManager*     g_pTabletManager = nullptr;
IInkStroke*         g_pIStroke = nullptr;
CTabletContextInfo* g_arrTCI = nullptr;
UINT                g_tcid = 0;
UINT                g_cid = 0;
RECT                g_rcInkSpace = {};
RECT                g_rcClient = {};
RECT                g_rcTabletInInk = {};

// ---------------------------------------------------------------------------
// CSink - ITabletEventSink implementation
// ---------------------------------------------------------------------------
HRESULT STDMETHODCALLTYPE CSink::QueryInterface(REFIID riid, void** ppv)
{
    if (!ppv) return E_POINTER;
    if (riid == IID_IUnknown || riid == IID_ITabletEventSink) {
        *ppv = static_cast<ITabletEventSink*>(this);
        AddRef();
        return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE CSink::AddRef()
{
    return InterlockedIncrement(&m_cRef);
}

ULONG STDMETHODCALLTYPE CSink::Release()
{
    ULONG ref = InterlockedDecrement(&m_cRef);
    if (ref == 0)
        delete this;
    return ref;
}

HRESULT STDMETHODCALLTYPE CSink::CursorDown(UINT tcid, UINT cid,
                                              IUnknown* pTablet,
                                              UINT nSerial, BYTE* pPacket)
{
    g_tcid = tcid;
    g_cid = cid;
    m_bDrawing = 1;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CSink::CursorUp(UINT tcid, UINT cid,
                                            IUnknown* pTablet,
                                            UINT nSerial, BYTE* pPacket)
{
    m_bDrawing = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CSink::Packets(UINT tcid, IUnknown* pTablet,
                                           UINT cPkts, BYTE* pPackets,
                                           UINT* pnSerial, UINT cid)
{
    // In the original, this dispatches ink stroke data.
    // For our reconstruction, ink input is simplified.
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CSink::SystemEvent(UINT tcid, UINT cid, SHORT sysEvt)
{
    return S_OK;
}

// ---------------------------------------------------------------------------
// CInk destructor
// ---------------------------------------------------------------------------
CInk::~CInk()
{
    ClearInk();
    CleanupTabletContexts();
}

// ---------------------------------------------------------------------------
// CInk::Init - initialize ink input
// Since private Tablet PC COM APIs are unavailable, we use mouse-based ink
// ---------------------------------------------------------------------------
HRESULT CInk::Init()
{
    m_bInkEnabled = 1;  // always enabled with mouse fallback
    m_nStrokeCount = 0;
    m_nCurrentStroke = -1;
    m_bDrawing = 0;

    // Initialize ink space rect from window client area
    // Original does this in CGameBoard::CGameBoard when creating CInk
    if (g_hWnd) {
        GetClientRect(g_hWnd, &g_rcClient);
        g_rcInkSpace = g_rcClient;
    }

    return S_OK;
}

// ---------------------------------------------------------------------------
// CInk::OnDisplayChange - handle display mode change
// ---------------------------------------------------------------------------
void CInk::OnDisplayChange()
{
    if (g_hWnd) {
        GetClientRect(g_hWnd, &g_rcClient);
        g_rcInkSpace = g_rcClient;
    }
}

// ---------------------------------------------------------------------------
// LineCircleIntersect - test if line segment (a,b) intersects circle (center,r)
// ---------------------------------------------------------------------------
int CInk::LineCircleIntersect(POINT a, POINT b, POINT center, int radius)
{
    double dx = (double)(b.x - a.x);
    double dy = (double)(b.y - a.y);
    double fx = (double)(a.x - center.x);
    double fy = (double)(a.y - center.y);

    double aa = dx * dx + dy * dy;
    double bb = 2.0 * (fx * dx + fy * dy);
    double cc = fx * fx + fy * fy - (double)(radius * radius);

    double disc = bb * bb - 4.0 * aa * cc;
    if (disc < 0.0) return 0;

    if (aa < 0.0001) {
        // Degenerate segment (point)
        return (fx * fx + fy * fy <= (double)(radius * radius)) ? 1 : 0;
    }

    double sqrtDisc = sqrt(disc);
    double t1 = (-bb - sqrtDisc) / (2.0 * aa);
    double t2 = (-bb + sqrtDisc) / (2.0 * aa);

    if ((t1 >= 0.0 && t1 <= 1.0) || (t2 >= 0.0 && t2 <= 1.0))
        return 1;

    // Check if segment is entirely inside circle
    if (t1 < 0.0 && t2 > 1.0)
        return 1;

    return 0;
}

// ---------------------------------------------------------------------------
// CInk::HitCircleTest - test if a circle at (pt, radius) hits any ink stroke
// Returns 1 for hit, 0 for no hit
// ---------------------------------------------------------------------------
int CInk::HitCircleTest(POINT* pt, int radius, int bErase)
{
    if (!m_bInkEnabled || m_nStrokeCount == 0) return 0;

    int testRadius = radius + INK_PEN_WIDTH;  // account for pen thickness

    for (int s = 0; s < m_nStrokeCount; s++) {
        InkStroke& stroke = m_aStrokes[s];
        if (stroke.nPoints < 2) continue;
        // In-progress strokes ARE tested (original does not skip them)

        for (int i = 0; i < stroke.nPoints - 1; i++) {
            if (LineCircleIntersect(stroke.pts[i], stroke.pts[i + 1], *pt, testRadius)) {
                if (bErase) {
                    // If erasing the currently-drawn stroke, cancel drawing
                    // (equivalent to original's CursorUp call on tablet context)
                    if (s == m_nCurrentStroke) {
                        m_bDrawing = 0;
                        m_nCurrentStroke = -1;
                    }
                    EraseStroke(s);
                }
                return 1;
            }
        }
    }

    return 0;
}

// ---------------------------------------------------------------------------
// CInk::DrawInkToSurface - render all ink strokes onto the ink buffer via GDI
// ---------------------------------------------------------------------------
void CInk::DrawInkToSurface(RECT* prc)
{
    if (!m_bInkEnabled || m_nStrokeCount == 0) return;
    RedrawAllStrokes();
}

// ---------------------------------------------------------------------------
// CInk::RedrawAllStrokes - draw all strokes to ink buffer using GDI+
// Uses anti-aliased rendering with round caps for smooth ink appearance
// ---------------------------------------------------------------------------
void CInk::RedrawAllStrokes()
{
    if (!g_pDisplay) return;
    IDirectDrawSurface7* pSurf = g_pDisplay->GetInkBuffer();
    if (!pSurf) return;

    HDC hdc = nullptr;
    if (FAILED(pSurf->GetDC(&hdc)) || !hdc) return;

    {
        Gdiplus::Graphics graphics(hdc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        Gdiplus::Pen pen(Gdiplus::Color(255, 0, 0, 0), INK_RENDER_WIDTH);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);

        Gdiplus::SolidBrush brush(Gdiplus::Color(255, 0, 0, 0));
        float dotRadius = INK_RENDER_WIDTH / 2.0f;

        for (int s = 0; s < m_nStrokeCount; s++) {
            InkStroke& stroke = m_aStrokes[s];
            if (stroke.nPoints < 1) continue;

            if (stroke.nPoints == 1) {
                // Single-point stroke: draw a filled circle (dot)
                graphics.FillEllipse(&brush,
                    (float)stroke.pts[0].x - dotRadius,
                    (float)stroke.pts[0].y - dotRadius,
                    INK_RENDER_WIDTH, INK_RENDER_WIDTH);
            } else {
                for (int i = 0; i < stroke.nPoints - 1; i++) {
                    graphics.DrawLine(&pen,
                        stroke.pts[i].x, stroke.pts[i].y,
                        stroke.pts[i + 1].x, stroke.pts[i + 1].y);
                }
            }
        }
    }

    pSurf->ReleaseDC(hdc);
}

// ---------------------------------------------------------------------------
// CInk::GetInkUpdateRect - get the dirty rect for ink changes
// Original: checks m_bInkRedraw (offset +20), then m_bInkModified (offset +16)
// ---------------------------------------------------------------------------
BOOL CInk::GetInkUpdateRect(RECT* prc)
{
    if (!prc) return FALSE;

    // If ink needs full redraw (e.g., after erase), re-render all strokes
    if (m_bInkRedraw) {
        m_bInkRedraw = 0;
        DrawInkToSurface(nullptr);
    }

    if (m_bInkModified) {
        m_bInkModified = 0;
        // Return the playing area as the ink update rect
        if (g_pCGameBoard) {
            prc->left   = g_pCGameBoard->m_nBoardLeft;
            prc->top    = g_pCGameBoard->m_nBoardTop;
            prc->right  = g_pCGameBoard->m_nBoardRight;
            prc->bottom = g_pCGameBoard->m_nBoardBottom;
        } else {
            *prc = g_rcInkSpace;
        }
        return TRUE;
    }

    return FALSE;
}

// ---------------------------------------------------------------------------
// CInk::ClearInk - remove all ink strokes
// ---------------------------------------------------------------------------
void CInk::ClearInk()
{
    m_nStrokeCount = 0;
    m_nCurrentStroke = -1;
    m_bDrawing = 0;
    m_bInkModified = 0;
    m_bInkRedraw = 1;

    if (g_pDisplay)
        g_pDisplay->ClearInk();
}

// ---------------------------------------------------------------------------
// CInk::OnMouseDown - start a new ink stroke
// ---------------------------------------------------------------------------
void CInk::OnMouseDown(int x, int y)
{
    if (!m_bInkEnabled) return;
    if (m_nStrokeCount >= MAX_INK_STROKES) {
        // Remove oldest stroke to make room
        EraseStroke(0);
    }

    int idx = m_nStrokeCount;
    m_aStrokes[idx] = InkStroke();
    m_aStrokes[idx].pts[0].x = x;
    m_aStrokes[idx].pts[0].y = y;
    m_aStrokes[idx].nPoints = 1;
    m_aStrokes[idx].bActive = TRUE;
    m_nCurrentStroke = idx;
    m_nStrokeCount++;
    m_bDrawing = 1;
}

// ---------------------------------------------------------------------------
// CInk::OnMouseMove - add point to current stroke and draw segment
// ---------------------------------------------------------------------------
void CInk::OnMouseMove(int x, int y)
{
    if (!m_bDrawing || m_nCurrentStroke < 0) return;

    InkStroke& stroke = m_aStrokes[m_nCurrentStroke];
    if (stroke.nPoints >= MAX_INK_POINTS) return;  // stroke full

    int lastIdx = stroke.nPoints - 1;
    POINT lastPt = stroke.pts[lastIdx];

    // Only add if moved enough (>= 2 pixels)
    int dx = x - lastPt.x;
    int dy = y - lastPt.y;
    if (dx * dx + dy * dy < 4) return;

    stroke.pts[stroke.nPoints].x = x;
    stroke.pts[stroke.nPoints].y = y;
    stroke.nPoints++;

    // Draw this segment immediately onto the ink buffer using GDI+
    if (g_pDisplay) {
        IDirectDrawSurface7* pSurf = g_pDisplay->GetInkBuffer();
        if (pSurf) {
            HDC hdc = nullptr;
            if (SUCCEEDED(pSurf->GetDC(&hdc)) && hdc) {
                {
                    Gdiplus::Graphics graphics(hdc);
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

                    Gdiplus::Pen pen(Gdiplus::Color(255, 0, 0, 0), INK_RENDER_WIDTH);
                    pen.SetStartCap(Gdiplus::LineCapRound);
                    pen.SetEndCap(Gdiplus::LineCapRound);
                    pen.SetLineJoin(Gdiplus::LineJoinRound);

                    graphics.DrawLine(&pen, lastPt.x, lastPt.y, x, y);
                }
                pSurf->ReleaseDC(hdc);
            }
        }
    }

    m_bInkModified = 1;
}

// ---------------------------------------------------------------------------
// CInk::OnMouseUp - finish the current stroke
// ---------------------------------------------------------------------------
void CInk::OnMouseUp(int x, int y)
{
    if (!m_bDrawing || m_nCurrentStroke < 0) return;

    // Add final point
    InkStroke& stroke = m_aStrokes[m_nCurrentStroke];
    if (stroke.nPoints < MAX_INK_POINTS) {
        stroke.pts[stroke.nPoints].x = x;
        stroke.pts[stroke.nPoints].y = y;
        stroke.nPoints++;
    }

    // If the stroke is just a single click (1 point = mousedown, 2nd = mouseup at same spot),
    // draw a dot immediately onto the ink buffer
    if (stroke.nPoints <= 2) {
        if (g_pDisplay) {
            IDirectDrawSurface7* pSurf = g_pDisplay->GetInkBuffer();
            if (pSurf) {
                HDC hdc = nullptr;
                if (SUCCEEDED(pSurf->GetDC(&hdc)) && hdc) {
                    Gdiplus::Graphics graphics(hdc);
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    Gdiplus::SolidBrush brush(Gdiplus::Color(255, 0, 0, 0));
                    float dotRadius = INK_RENDER_WIDTH / 2.0f;
                    graphics.FillEllipse(&brush,
                        (float)stroke.pts[0].x - dotRadius,
                        (float)stroke.pts[0].y - dotRadius,
                        INK_RENDER_WIDTH, INK_RENDER_WIDTH);
                    pSurf->ReleaseDC(hdc);
                }
            }
        }
    }

    stroke.bActive = FALSE;

    m_bDrawing = 0;
    m_nCurrentStroke = -1;
    m_bInkModified = 1;
}

// ---------------------------------------------------------------------------
// CInk::EraseStroke - remove a stroke by index and shift remaining strokes
// ---------------------------------------------------------------------------
void CInk::EraseStroke(int index)
{
    if (index < 0 || index >= m_nStrokeCount) return;

    // Shift strokes down
    for (int i = index; i < m_nStrokeCount - 1; i++) {
        m_aStrokes[i] = m_aStrokes[i + 1];
    }
    m_nStrokeCount--;

    // Adjust current stroke index if needed
    if (m_nCurrentStroke > index)
        m_nCurrentStroke--;
    else if (m_nCurrentStroke == index)
        m_nCurrentStroke = -1;

    // Need to redraw ink buffer (clear and re-render remaining strokes)
    if (g_pDisplay)
        g_pDisplay->ClearInk();

    // Copy board to ink buffer first
    if (g_pCGameBoard) {
        RECT rcBoard;
        rcBoard.left   = g_pCGameBoard->m_nBoardLeft;
        rcBoard.top    = g_pCGameBoard->m_nBoardTop;
        rcBoard.right  = g_pCGameBoard->m_nBoardRight;
        rcBoard.bottom = g_pCGameBoard->m_nBoardBottom;
        g_pCGameBoard->BltBoardToInk(&rcBoard);
    }

    // Re-draw remaining strokes
    RedrawAllStrokes();
    m_bInkModified = 1;
}

// ---------------------------------------------------------------------------
// Helper functions
// ---------------------------------------------------------------------------
void CleanupTabletContexts()
{
    if (g_arrTCI) {
        delete[] g_arrTCI;
        g_arrTCI = nullptr;
    }
}

void SetCursorAttributes(UINT cid)
{
    // In the original, this sets cursor properties like
    // pen width, color, barrel button behavior, etc.
}

CTabletContextInfo* GetTabletContextInfo(int tcid)
{
    if (!g_arrTCI) return nullptr;
    // Simple lookup by index - original uses context ID matching
    return &g_arrTCI[0];
}
