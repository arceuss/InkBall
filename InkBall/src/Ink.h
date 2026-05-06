//
// Ink.h - CInk and CSink for tablet/mouse ink input
// The original uses private Vista Tablet PC COM interfaces. We define
// minimal forward-declared COM interfaces so the project compiles without
// the proprietary SDK. At runtime, COM creation failures are handled
// gracefully (no ink if no tablet driver).
//
#pragma once
#include "stdafx.h"

// ---------------------------------------------------------------------------
// Forward declarations for private Tablet PC COM interfaces
// These are just IUnknown-derived stubs so the code compiles.
// ---------------------------------------------------------------------------
MIDL_INTERFACE("764DE8AA-1867-47C1-8F6A-122445ABD3B4")
ITabletManager : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE GetTabletCount(UINT* pCount) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTablet(UINT idx, IUnknown** ppTablet) = 0;
};

MIDL_INTERFACE("A3162AB3-B0E4-4BBD-A36F-FD6F7F3C4F4E")
ITabletEventSink : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE CursorNew(UINT tcid, UINT cid) = 0;
    virtual HRESULT STDMETHODCALLTYPE CursorInRange(UINT tcid, UINT cid) = 0;
    virtual HRESULT STDMETHODCALLTYPE CursorOutOfRange(UINT tcid, UINT cid) = 0;
    virtual HRESULT STDMETHODCALLTYPE CursorDown(UINT tcid, UINT cid, IUnknown* pTablet, UINT nSerialNum, BYTE* pPacket) = 0;
    virtual HRESULT STDMETHODCALLTYPE CursorUp(UINT tcid, UINT cid, IUnknown* pTablet, UINT nSerialNum, BYTE* pPacket) = 0;
    virtual HRESULT STDMETHODCALLTYPE Packets(UINT tcid, IUnknown* pTablet, UINT cPkts, BYTE* pPackets, UINT* pnSerialNum, UINT cid) = 0;
    virtual HRESULT STDMETHODCALLTYPE SystemEvent(UINT tcid, UINT cid, SHORT sysEvt) = 0;
    virtual HRESULT STDMETHODCALLTYPE CursorMove(UINT tcid, IUnknown* pUnk, HWND hWnd) = 0;
    virtual HRESULT STDMETHODCALLTYPE ContextDestroy() = 0;
};

// Minimal stubs for ink interfaces (these are dispatched via vtable offsets)
struct IInkObject  : public IUnknown {};
struct IInkCollect : public IUnknown {};
struct IRenderInk  : public IUnknown {};
struct IRenderingContext : public IUnknown {};
struct IInkStroke  : public IUnknown {};

// CTabletContextInfo: per-tablet-context data (32 bytes)
struct CTabletContextInfo {
    IUnknown*   pTablet;        // 0
    IUnknown*   pContext;        // 8
    UINT        nContextId;      // 16 (high word stored separately)
    UINT        nContextIdHi;    // 20
    UINT        nBarrelBtnIdx;   // 24
    UINT        nBarrelBtnMask;  // 28
};

// ---------------------------------------------------------------------------
// CLSIDs / IIDs we reference (defined in Ink.cpp)
// ---------------------------------------------------------------------------
extern const CLSID CLSID_TpcPlatformManager;
extern const IID   IID_IInkManager;
extern const IID   IID_IRenderInk;
extern const IID   IID_IInkCollect;
extern const IID   IID_ITabletManager;
extern const IID   IID_ITabletEventSink;

// Global ink-related pointers (already in Globals.h as externs where needed)
extern IUnknown*             g_pIInkManager;
extern IInkObject*           g_pIInkObject;
extern IInkCollect*          g_pIInkCollect;
extern IRenderInk*           g_pIRenderInk;
extern IRenderingContext*    g_pIRenderingContext;
extern ITabletManager*       g_pTabletManager;
extern IInkStroke*           g_pIStroke;
extern CTabletContextInfo*   g_arrTCI;
extern UINT                  g_tcid;
extern UINT                  g_cid;
extern RECT                  g_rcInkSpace;
extern RECT                  g_rcClient;
extern RECT                  g_rcTabletInInk;

// ---------------------------------------------------------------------------
// CSink: ITabletEventSink implementation
// ---------------------------------------------------------------------------
class CSink : public ITabletEventSink {
public:
    LONG m_cRef;       // offset 8
    int  m_bDrawing;   // offset 12

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // ITabletEventSink
    HRESULT STDMETHODCALLTYPE CursorNew(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CursorInRange(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CursorOutOfRange(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CursorDown(UINT tcid, UINT cid, IUnknown* pTablet, UINT nSerial, BYTE* pPacket) override;
    HRESULT STDMETHODCALLTYPE CursorUp(UINT tcid, UINT cid, IUnknown* pTablet, UINT nSerial, BYTE* pPacket) override;
    HRESULT STDMETHODCALLTYPE Packets(UINT tcid, IUnknown* pTablet, UINT cPkts, BYTE* pPackets, UINT* pnSerial, UINT cid) override;
    HRESULT STDMETHODCALLTYPE SystemEvent(UINT tcid, UINT cid, SHORT sysEvt) override;
    HRESULT STDMETHODCALLTYPE CursorMove(UINT, IUnknown*, HWND) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ContextDestroy() override { return S_OK; }
};

// ---------------------------------------------------------------------------
// CInk: ink management wrapper
// Original used private Tablet PC COM APIs; this reconstruction uses
// mouse-based polyline strokes drawn via GDI onto the DDraw ink buffer.
// ---------------------------------------------------------------------------

#define MAX_INK_POINTS  512
#define INK_TO_DISPLAY_SCALE 10
#define INK_PEN_WIDTH_INK 100.0f
#define INK_RENDER_WIDTH 10.0f
#define INK_COLLISION_HALF_WIDTH ((int)(INK_RENDER_WIDTH / 2.0f))
#define INK_DIRTY_PADDING 20     // original expands stroke bounds by 200 ink units

struct InkStroke {
    POINT   pts[MAX_INK_POINTS];
    int     nPoints;
    BOOL    bActive;  // still being drawn (current stroke)

    InkStroke() : nPoints(0), bActive(FALSE) { memset(pts, 0, sizeof(pts)); }
};

class CInk {
public:
    void*  m_vtable;        // offset 0 (vptr)
    int    m_pad1;          // offset 8
    int    m_pad2;          // offset 12
    int    m_bInkModified;  // offset 16
    int    m_bInkRedraw;    // offset 20
    int    m_bInkEnabled;   // offset 24  (CInk::Init sets [6]=1)

    // Mouse-based ink stroke storage
    InkStroke m_aStrokes[MAX_INK_STROKES];
    int       m_nStrokeCount;
    int       m_nCurrentStroke;  // index of stroke being drawn, or -1
    int       m_bDrawing;        // currently drawing
    RECT      m_rcInkUpdate;     // mouse fallback dirty rect in display coords
    int       m_bHasInkUpdate;

    CInk() : m_vtable(nullptr), m_pad1(0), m_pad2(0),
             m_bInkModified(0), m_bInkRedraw(0), m_bInkEnabled(0),
             m_nStrokeCount(0), m_nCurrentStroke(-1), m_bDrawing(0),
             m_bHasInkUpdate(0) { SetRectEmpty(&m_rcInkUpdate); }
    ~CInk();

    HRESULT Init();
    void    OnDisplayChange();
    int     HitCircleTest(POINT* pt, int radius, int bErase = 0);
    void    DrawInkToSurface(RECT* prc);
    BOOL    GetInkUpdateRect(RECT* prc);
    void    ClearInk();

    // Mouse-based ink input
    void    OnMouseDown(int x, int y);
    void    OnMouseMove(int x, int y);
    void    OnMouseUp(int x, int y);
    void    EraseStroke(int index);
    void    RedrawAllStrokes();

private:
    int     LineCircleIntersect(POINT a, POINT b, POINT center, int radius);
    void    AddInkUpdateRect(const RECT* prc);
    void    AddStrokeUpdateRect(const InkStroke& stroke);
    void    AddFullBoardUpdateRect();
};

// Free helpers
void  CleanupTabletContexts();
void  SetCursorAttributes(UINT cid);
CTabletContextInfo* GetTabletContextInfo(int tcid);

// end of Ink.h
