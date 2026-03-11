//
// Main.cpp - Entry point, window procedure, and message loop for InkBall
//
#include "stdafx.h"
#include "resource.h"
#include "Globals.h"
#include "Display.h"
#include "GameBoard.h"
#include "GameManager.h"
#include "BoardTile.h"
#include "Ball.h"
#include "BallManager.h"
#include "Ink.h"
#include "ScoreManager.h"
#include "TileManager.h"
#include "TimeManager.h"
#include "Registry.h"
#include "BitmapRects.h"

// ---- Global variable definitions ----
WCHAR           g_szAppName[] = L"InkBall";
double          dSizeFactor = 1.0;
HINSTANCE       g_hInst = nullptr;
HWND            g_hWnd = nullptr;
CDisplay*       g_pDisplay = nullptr;
CGameBoard*     g_pCGameBoard = nullptr;
CGameManager*   g_pCGameManager = nullptr;
CSurface*       g_pGamePiecesSurface = nullptr;
CSurface*       g_pBallManagerSurface = nullptr;
CSurface*       g_pScoreManagerSurface = nullptr;
CSurface*       g_pTileManagerSurface = nullptr;
CSurface*       g_pTimeManagerSurface = nullptr;
BitmapRect      g_CBitmapRects[NUM_BITMAP_RECTS];
UINT            iLastChecked = IDM_BEGINNER;
int             g_fMouseInside = 0;
int             g_fLastPauseFromMenu = 0;
unsigned int    dwLeftDrawDif = 3;
unsigned int    dwTopDrawLoc = 13;
unsigned int    dwTimeDigitWidth = 9;

BYTE            BoardData[4096]; // current board data buffer
int             iBoardSizeBytes = 0;
int             g_nDifficulty = 0;

int             dword_4DA6F8 = 0;       // goldAnimTimer
void*           qword_4DA700 = nullptr;  // goldTile1
void*           qword_4DA708 = nullptr;  // goldTile2
int             dword_4DA710 = 0;       // goldAnimRow
int             dword_4DA714 = 0;       // goldAnimPhase
RECT            stru_4DA728 = {};        // goldAnimRect
RECT            stru_4DB740 = {};        // goldTile2Rect
RECT            stru_4DB750 = {};        // goldTile1Rect

BOARDHIST       g_bhPrevBoards[MAX_BOARD_HISTORY] = {};
BOARDHIST       g_bhPrevBonusBoards[MAX_BOARD_HISTORY] = {};

// Board data resource buffer and collection arrays
BYTE            g_BoardDataResource[335876] = {};
BYTE            g_pLastLoadedLevel[4096] = {};
int             g_nLastLoadedLevelSize = 0;
BoardCollection g_aBeginnerBoards = {};
BoardCollection g_aBeginnerBonusBoards = {};
BoardCollection g_aNoviceBoards = {};
BoardCollection g_aNoviceBonusBoards = {};
BoardCollection g_aIntermediateBoards = {};
BoardCollection g_aIntermediateBonusBoards = {};
BoardCollection g_aAdvancedBoards = {};
BoardCollection g_aAdvancedBonusBoards = {};
BoardCollection g_aExpertBoards = {};
BoardCollection g_aExpertBonusBoards = {};
BoardCollection* paBoardList = nullptr;
BoardCollection* paBonusBoardList = nullptr;
int             iBoardListCount = 0;
int             iBonusBoardListCount = 0;

// Flat array storing byte offsets of each discovered board in the IKL blob.
// Each offset points to the 2-byte big-endian size prefix of a board.
#define MAX_TOTAL_BOARDS 600
static int g_AllBoardOffsets[MAX_TOTAL_BOARDS];
static int g_nTotalBoards = 0;

int             dword_464AD8 = 1;  // one-time surface init flag (PerformUpdate Phase 0)
int             dword_464ADC = 0;  // time manager last drawn time  
int             g_timeDigitCache[3] = { -1, -1, -1 };

CRegistryManager g_CRegistryManager;

// GDI+ token for startup/shutdown
static ULONG_PTR g_gdiplusToken = 0;

// ---------------------------------------------------------------------------
// CBoardManager globals
// ---------------------------------------------------------------------------
struct CBoardManager {
    BYTE* m_pBoardData;
    int   m_nDataSize;
};
static CBoardManager g_CBoardManager = {};

// GUID for Classic Windows theme COM
static const CLSID CLSID_ClassicW = 
    { 0x0C539790, 0x12E4, 0x11CF, { 0xB6, 0x61, 0x00, 0xAA, 0x00, 0x4C, 0xD6, 0xD8 } };

// GUID used for enabling key (theming)
static const GUID CLSID_EnablingKey =
    { 0x6D5140C1, 0x7436, 0x11CE, { 0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA } };

// Help topic COM GUIDs  
static const CLSID GUID_8cec58e7 =
    { 0x8cec58e7, 0x07a1, 0x11d9, { 0xb1, 0x5e, 0x00, 0x0d, 0x56, 0xbf, 0xe6, 0xee } };
static const IID GUID_8cec5884 =
    { 0x8cec5884, 0x07a1, 0x11d9, { 0xb1, 0x5e, 0x00, 0x0d, 0x56, 0xbf, 0xe6, 0xee } };

// ---------------------------------------------------------------------------
// Forward declarations (internal to this file)
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
static HRESULT WinInit(HINSTANCE hInst, int nShowCmd, HWND* phWnd, HACCEL* phAccel);
static void    SetMenuChecks(HWND hWnd);

void DispError(HWND hWnd, int captionId, UINT textId)
{
    WCHAR szCaption[64];
    WCHAR szText[4096];
    LoadStringW(g_hInst, IDS_ERROR, szCaption, 64);
    LoadStringW(g_hInst, textId, szText, 4096);
    MessageBoxW(hWnd, szText, szCaption, MB_ICONERROR);
}

// ---------------------------------------------------------------------------
// CBoardManager methods (simplified)
// ---------------------------------------------------------------------------
void CBoardManager_Init()
{
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_BOARDDATA), L"IKL");
    if (!hRes) return;
    HGLOBAL hGlob = LoadResource(nullptr, hRes);
    if (!hGlob) return;
    DWORD cbSize = SizeofResource(nullptr, hRes);
    const void* pData = LockResource(hGlob);
    if (pData && cbSize <= sizeof(g_BoardDataResource))
        memcpy(g_BoardDataResource, pData, cbSize);
    g_CBoardManager.m_pBoardData = g_BoardDataResource;
    g_CBoardManager.m_nDataSize = (int)cbSize;
}

// Parse the IKL resource to discover individual boards.
// The IKL blob is a flat concatenation of boards. Each board starts with a
// 2-byte big-endian size prefix followed by that many bytes of board data.
// The original exe has the difficulty-to-board mapping baked into its .data
// section. We reconstruct it by walking the blob sequentially and assigning
// boards to difficulty groups based on the known per-group counts.
static void ParseBoardIndex(const BYTE* pData, int nTotalSize)
{
    // Known board counts per group from the original exe's data section.
    // Order: beginner, beginner_bonus, novice, novice_bonus, intermediate,
    //        intermediate_bonus, advanced, advanced_bonus, expert, expert_bonus
    static const int kGroupCounts[10] = { 138, 48, 78, 28, 77, 26, 73, 21, 45, 17 };
    static BoardCollection* kGroups[10] = {
        &g_aBeginnerBoards,        &g_aBeginnerBonusBoards,
        &g_aNoviceBoards,          &g_aNoviceBonusBoards,
        &g_aIntermediateBoards,    &g_aIntermediateBonusBoards,
        &g_aAdvancedBoards,        &g_aAdvancedBonusBoards,
        &g_aExpertBoards,          &g_aExpertBonusBoards
    };

    // Walk through the blob, recording the offset of each board
    g_nTotalBoards = 0;
    int pos = 0;
    while (pos + 2 <= nTotalSize && g_nTotalBoards < MAX_TOTAL_BOARDS) {
        int boardSize = (pData[pos] << 8) | pData[pos + 1]; // big-endian u16
        if (boardSize <= 0 || pos + 2 + boardSize > nTotalSize)
            break;
        g_AllBoardOffsets[g_nTotalBoards] = pos;
        g_nTotalBoards++;
        pos += 2 + boardSize;
    }

    // Distribute boards to difficulty groups sequentially
    int cursor = 0;
    for (int g = 0; g < 10; g++) {
        kGroups[g]->pOffsets = &g_AllBoardOffsets[cursor];
        int avail = g_nTotalBoards - cursor;
        int want = kGroupCounts[g];
        kGroups[g]->nCount = (want <= avail) ? want : avail;
        cursor += kGroups[g]->nCount;
        if (cursor >= g_nTotalBoards)
            break;
    }
}

void CBoardManager_SetDifficulty(unsigned int nDiff)
{
    g_nDifficulty = (int)nDiff;
    // Set paBoardList / paBonusBoardList based on difficulty
    switch (nDiff) {
    case 0: paBoardList = &g_aBeginnerBoards; paBonusBoardList = &g_aBeginnerBonusBoards; break;
    case 1: paBoardList = &g_aNoviceBoards;   paBonusBoardList = &g_aNoviceBonusBoards; break;
    case 2: paBoardList = &g_aIntermediateBoards; paBonusBoardList = &g_aIntermediateBonusBoards; break;
    case 3: paBoardList = &g_aAdvancedBoards;  paBonusBoardList = &g_aAdvancedBonusBoards; break;
    case 4: paBoardList = &g_aExpertBoards;    paBonusBoardList = &g_aExpertBonusBoards; break;
    default: paBoardList = &g_aBeginnerBoards; paBonusBoardList = &g_aBeginnerBonusBoards; break;
    }
    iBoardListCount = paBoardList->nCount;
    iBonusBoardListCount = paBonusBoardList->nCount;
}

int fPrevSeen(int idx, BOARDHIST* pHist, int count)
{
    for (int i = 0; i < count; i++) {
        if (pHist[i].nBoardIndex == idx) return 1;
    }
    return 0;
}

void CBoardManager_LoadRandomBoardFromResources(BYTE* pOutData, int* pOutSize)
{
    if (!paBoardList || paBoardList->nCount == 0 || !paBoardList->pOffsets) {
        DisplayBoardLoadMsg();
        return;
    }
    // Pick a random board, avoiding recently-played ones
    int idx;
    int attempts = 0;
    do {
        idx = GetRandomNumber(paBoardList->nCount);
        attempts++;
    } while (fPrevSeen(idx, g_bhPrevBoards, MAX_BOARD_HISTORY) && attempts < paBoardList->nCount * 2);

    int offset = paBoardList->pOffsets[idx];
    const BYTE* p = g_BoardDataResource + offset;
    int boardSize = (p[0] << 8) | p[1]; // 2-byte big-endian size prefix
    if (boardSize > 0 && boardSize <= 4096) {
        memcpy(pOutData, p + 2, boardSize); // copy board data (skip size prefix)
        memcpy(g_pLastLoadedLevel, pOutData, boardSize);
        g_nLastLoadedLevelSize = boardSize;
    }
    *pOutSize = -1; // signal "unbounded / self-describing" to LoadBoard

    // Record in history
    for (int i = MAX_BOARD_HISTORY - 1; i > 0; i--)
        g_bhPrevBoards[i] = g_bhPrevBoards[i - 1];
    g_bhPrevBoards[0].nBoardIndex = idx;
}

void CBoardManager_LoadRandomBonusBoardFromResources(BYTE* pOutData, int* pOutSize)
{
    if (!paBonusBoardList || paBonusBoardList->nCount == 0 || !paBonusBoardList->pOffsets) {
        DisplayBoardLoadMsg();
        return;
    }
    int idx;
    int attempts = 0;
    do {
        idx = GetRandomNumber(paBonusBoardList->nCount);
        attempts++;
    } while (fPrevSeen(idx, g_bhPrevBonusBoards, MAX_BOARD_HISTORY) && attempts < paBonusBoardList->nCount * 2);

    int offset = paBonusBoardList->pOffsets[idx];
    const BYTE* p = g_BoardDataResource + offset;
    int boardSize = (p[0] << 8) | p[1];
    if (boardSize > 0 && boardSize <= 4096) {
        memcpy(pOutData, p + 2, boardSize);
        memcpy(g_pLastLoadedLevel, pOutData, boardSize);
        g_nLastLoadedLevelSize = boardSize;
    }
    *pOutSize = -1;

    for (int i = MAX_BOARD_HISTORY - 1; i > 0; i--)
        g_bhPrevBonusBoards[i] = g_bhPrevBonusBoards[i - 1];
    g_bhPrevBonusBoards[0].nBoardIndex = idx;
}

int CBoardManager_LoadBoardFromResources(const WCHAR* pszFile, BYTE* pOutData, int* pOutSize)
{
    // Load from external file (command line /r:filename support)
    HANDLE hFile = CreateFileW(pszFile, GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return 0;
    DWORD dwRead = 0;
    ReadFile(hFile, pOutData, 4096, &dwRead, nullptr);
    CloseHandle(hFile);
    *pOutSize = (int)dwRead;
    return (dwRead > 0) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// MainWndProc
// ---------------------------------------------------------------------------
static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
{
    HMENU hMenu = GetMenu(hWnd);

    switch (Msg) {

    case WM_DESTROY:
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;

    case WM_MOVE:
        if (g_pDisplay)
            g_pDisplay->UpdateBounds();
        return 0;

    case WM_SIZE:
        if (g_pCGameManager) {
            // Original: deactivate on SIZE_MINIMIZED(1) or SIZE_MAXHIDE(4)
            // Otherwise, activate if not paused
            if (wParam == SIZE_MINIMIZED || wParam == SIZE_MAXHIDE) {
                g_pCGameManager->m_bBoardActive = 0;
            } else if (!g_pCGameManager->m_bIsPaused) {
                g_pCGameManager->m_bBoardActive = 1;
            }
            if (g_pDisplay)
                g_pDisplay->UpdateBounds();
        }
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hWnd, &ps);
        if (g_pCGameBoard)
            g_pCGameBoard->Paint();
        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_GETMINMAXINFO: {
        MINMAXINFO* pmmi = (MINMAXINFO*)lParam;
        RECT rc = { 0, 0, DEFAULT_BOARD_WIDTH, DEFAULT_BOARD_HEIGHT };
        if (g_pCGameBoard) {
            rc.right = g_pCGameBoard->m_nBoardRight;
            rc.bottom = g_pCGameBoard->m_nBoardBottom;
        }
        LONG exStyle = GetWindowLongW(hWnd, GWL_EXSTYLE);
        BOOL bMenu = GetMenu(hWnd) != nullptr;
        LONG style = GetWindowLongW(hWnd, GWL_STYLE);
        AdjustWindowRectEx(&rc, style, bMenu, exStyle);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        pmmi->ptMaxTrackSize.x = w;
        pmmi->ptMaxTrackSize.y = h;
        pmmi->ptMinTrackSize.x = w;
        pmmi->ptMinTrackSize.y = h;
        return 0;
    }

    case WM_ERASEBKGND:
        return 0;

    case WM_NCACTIVATE:
        if (g_pCGameManager && !g_fLastPauseFromMenu)
            g_pCGameManager->m_bBoardActive = (wParam != 0);
        // Fall through to TrackMouseEvent check
        if (!g_fMouseInside) {
            g_fMouseInside = 1;
            TRACKMOUSEEVENT tme = {};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hWnd;
            TrackMouseEvent(&tme);
        }
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_DISPLAYCHANGE:
        if (g_pCGameBoard && g_pCGameBoard->m_pInk)
            g_pCGameBoard->m_pInk->OnDisplayChange();
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_MOUSEMOVE:
        if (!g_fMouseInside) {
            g_fMouseInside = 1;
            TRACKMOUSEEVENT tme = {};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hWnd;
            TrackMouseEvent(&tme);
        }
        // Ink drawing: add point to current stroke
        if ((wParam & MK_LBUTTON) && g_pCGameBoard && g_pCGameBoard->m_pInk) {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            g_pCGameBoard->m_pInk->OnMouseMove(x, y);
        }
        return 0;

    case WM_LBUTTONDOWN:
        // Start ink drawing
        if (g_pCGameBoard && g_pCGameBoard->m_pInk && AcceptInkInput()) {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            // Only draw on the play area (below top bar at y=42)
            if (y >= 42) {
                SetCapture(hWnd);
                g_pCGameBoard->m_pInk->OnMouseDown(x, y);
            }
        }
        return 0;

    case WM_LBUTTONUP:
        // Finish ink stroke
        if (g_pCGameBoard && g_pCGameBoard->m_pInk) {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            g_pCGameBoard->m_pInk->OnMouseUp(x, y);
            ReleaseCapture();
        }
        return 0;

    case WM_RBUTTONDOWN:
        if (g_pCGameManager)
            g_pCGameManager->DropWallTile(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_ENTERSIZEMOVE:
        if (g_pCGameManager)
            g_pCGameManager->m_bBoardActive = 0;
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_EXITSIZEMOVE:
        if (g_pCGameManager) {
            g_pCGameManager->m_dwLastTickTime = timeGetTime();
            if (!g_pCGameManager->m_bIsPaused)
                g_pCGameManager->m_bBoardActive = 1;
        }
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_ENTERMENULOOP:
        if (g_pCGameManager) {
            g_pCGameManager->m_dwLastTickTime = timeGetTime();
        }
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_MOUSELEAVE:
        g_fMouseInside = 0;
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_QUERYNEWPALETTE:
        if (g_pCGameBoard)
            g_pCGameBoard->QueryNewPallete();
        return DefWindowProcW(hWnd, Msg, wParam, lParam);

    case WM_COMMAND: {
        WORD cmd = LOWORD(wParam);
        switch (cmd) {
        case IDM_EXIT:
            PostMessageW(hWnd, WM_CLOSE, 0, 0);
            return 0;

        case IDM_NEWGAME:
            KillPlayer(2);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            InvalidateRect(hWnd, nullptr, FALSE);
            return 0;

        case IDM_BEGINNER:
            CheckMenuItem(hMenu, iLastChecked, MF_UNCHECKED);
            iLastChecked = IDM_BEGINNER;
            CheckMenuItem(hMenu, IDM_BEGINNER, MF_CHECKED);
            CBoardManager_SetDifficulty(0);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            return 0;

        case IDM_NOVICE:
            CheckMenuItem(hMenu, iLastChecked, MF_UNCHECKED);
            iLastChecked = IDM_NOVICE;
            CheckMenuItem(hMenu, IDM_NOVICE, MF_CHECKED);
            CBoardManager_SetDifficulty(1);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            return 0;

        case IDM_INTERMEDIATE:
            CheckMenuItem(hMenu, iLastChecked, MF_UNCHECKED);
            iLastChecked = IDM_INTERMEDIATE;
            CheckMenuItem(hMenu, IDM_INTERMEDIATE, MF_CHECKED);
            CBoardManager_SetDifficulty(2);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            return 0;

        case IDM_ADVANCED:
            CheckMenuItem(hMenu, iLastChecked, MF_UNCHECKED);
            iLastChecked = IDM_ADVANCED;
            CheckMenuItem(hMenu, IDM_ADVANCED, MF_CHECKED);
            CBoardManager_SetDifficulty(3);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            return 0;

        case IDM_EXPERT:
            CheckMenuItem(hMenu, iLastChecked, MF_UNCHECKED);
            iLastChecked = IDM_EXPERT;
            CheckMenuItem(hMenu, IDM_EXPERT, MF_CHECKED);
            CBoardManager_SetDifficulty(4);
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            if (g_pCGameManager)
                g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            return 0;

        case IDM_PAUSE:
            if (g_pCGameManager) {
                if (g_pCGameManager->m_bIsPaused) {
                    g_pCGameManager->m_bBoardActive = 1;
                    g_pCGameManager->m_bIsPaused = 0;
                    if (g_pCGameBoard && g_pCGameBoard->m_pInk)
                        g_pCGameBoard->m_pInk->m_bInkEnabled = 1;
                    CheckMenuItem(hMenu, IDM_PAUSE, MF_UNCHECKED);
                    g_fLastPauseFromMenu = 0;
                } else {
                    g_pCGameManager->m_bBoardActive = 0;
                    g_pCGameManager->m_bIsPaused = 1;
                    if (g_pCGameBoard && g_pCGameBoard->m_pInk)
                        g_pCGameBoard->m_pInk->m_bInkEnabled = 0;
                    CheckMenuItem(hMenu, IDM_PAUSE, MF_CHECKED);
                    g_fLastPauseFromMenu = 1;
                }
            }
            return 0;

        case IDM_HELP: {
            // Open Vista help topic via COM (simplified)
            IUnknown* pHelp = nullptr;
            HRESULT hr = CoCreateInstance(GUID_8cec58e7, nullptr, CLSCTX_ALL,
                                           GUID_8cec5884, (void**)&pHelp);
            if (FAILED(hr)) {
                DispError(hWnd, IDS_HELPERROR, IDS_HELPERROR);
            } else {
                // The original calls IHelpPane::DisplayTask with a BSTR
                // For reconstruction we attempt to call through vtable
                BSTR bstr = SysAllocString(L"mshelp://Windows/?id=c209fb0d-530b-43ce-954b-7c91aeca0013");
                if (bstr) {
                    // vtable[3] = DisplayTask
                    typedef HRESULT (STDMETHODCALLTYPE *PFN_DisplayTask)(IUnknown*, BSTR);
                    PFN_DisplayTask pfn = (PFN_DisplayTask)(*(void***)(pHelp))[3];
                    hr = pfn(pHelp, bstr);
                    SysFreeString(bstr);
                }
                pHelp->Release();
                if (FAILED(hr))
                    DispError(hWnd, IDS_HELPERROR, IDS_HELPERROR);
            }
            return 0;
        }

        case IDM_ABOUT: {
            WCHAR szApp[264] = {};
            WCHAR szOther[1024] = {};
            LoadStringW(g_hInst, IDS_APPNAME, szApp, 260);
            OSVERSIONINFOW osvi = {};
            osvi.dwOSVersionInfoSize = sizeof(osvi);
#pragma warning(suppress: 4996)
            GetVersionExW(&osvi);
            StringCchPrintfW(szOther, 1024, L"%s %lu.%lu.%lu",
                szApp, osvi.dwMajorVersion, osvi.dwMinorVersion, osvi.dwBuildNumber);
            HICON hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(IDI_INKBALL));
            ShellAboutW(hWnd, szApp, szOther, hIcon);
            return 0;
        }

        case IDM_CLEARINK:
            if (g_pCGameBoard && g_pCGameBoard->m_pInk) {
                g_pCGameBoard->m_pInk->ClearInk();
                BltBoardToInk(nullptr);
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            return 0;
        }
        break;
    }
    } // end switch(Msg)

    return DefWindowProcW(hWnd, Msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// WinInit - register window class and create window
// ---------------------------------------------------------------------------
static HRESULT WinInit(HINSTANCE hInst, int nShowCmd, HWND* phWnd, HACCEL* phAccel)
{
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpszClassName = g_szAppName;
    wc.lpfnWndProc = MainWndProc;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_INKBALL));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(IDC_PEN_CURSOR));
    if (!wc.hCursor)
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
    wc.lpszMenuName = MAKEINTRESOURCEW(IDR_MENU);

    if (!RegisterClassExW(&wc))
        return E_FAIL;

    *phAccel = LoadAcceleratorsW(hInst, MAKEINTRESOURCEW(IDR_ACCELERATOR));

    WCHAR szTitle[256] = {};
    LoadStringW(hInst, IDS_APPNAME, szTitle, 256);

    RECT rc = { 0, 0, DEFAULT_BOARD_WIDTH, DEFAULT_BOARD_HEIGHT };
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, TRUE, 0);

    HWND hWnd = CreateWindowExW(0, g_szAppName, szTitle,
        (WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME) | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst, nullptr);

    if (!hWnd)
        return E_FAIL;

    *phWnd = hWnd;
    return S_OK;
}

// ---------------------------------------------------------------------------
// SetMenuChecks - check the difficulty radio item in menu
// ---------------------------------------------------------------------------
static void SetMenuChecks(HWND hWnd)
{
    HMENU hMenu = GetMenu(hWnd);
    switch (g_nDifficulty) {
    case 0:  CheckMenuItem(hMenu, IDM_BEGINNER, MF_CHECKED); iLastChecked = IDM_BEGINNER; break;
    case 1:  CheckMenuItem(hMenu, IDM_NOVICE, MF_CHECKED);   iLastChecked = IDM_NOVICE; break;
    case 2:  CheckMenuItem(hMenu, IDM_INTERMEDIATE, MF_CHECKED); iLastChecked = IDM_INTERMEDIATE; break;
    case 3:  CheckMenuItem(hMenu, IDM_ADVANCED, MF_CHECKED);  iLastChecked = IDM_ADVANCED; break;
    case 4:  CheckMenuItem(hMenu, IDM_EXPERT, MF_CHECKED);    iLastChecked = IDM_EXPERT; break;
    }
}

// ---------------------------------------------------------------------------
// wWinMain - application entry point
// ---------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/,
                    LPWSTR lpCmdLine, int nShowCmd)
{
    int wParam = -1;
    HANDLE hTimer = nullptr;
    IUnknown* pTheme = nullptr;
    BOOL bComInit = FALSE;

    // DPI awareness
    SetProcessDPIAware();

    // Initialize COM
    HRESULT hr = CoInitialize(nullptr);
    bComInit = SUCCEEDED(hr);
    if (!bComInit)
        goto Cleanup;

    // Initialize GDI+ for anti-aliased ink rendering
    {
        Gdiplus::GdiplusStartupInput gdiplusInput;
        Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusInput, nullptr);
    }

    // Set up classic theme (optional, ignore failure)
    CoCreateInstance(CLSID_ClassicW, nullptr, CLSCTX_ALL, IID_IUnknown, (void**)&pTheme);

    g_hInst = hInstance;

    // Initialize bitmap rects (sprite atlas)
    InitBitmapRects();

    // Load board data from resources
    CBoardManager_Init();
    ParseBoardIndex(g_BoardDataResource, g_CBoardManager.m_nDataSize);

    // Create window
    {
        HWND hWnd = nullptr;
        HACCEL hAccel = nullptr;
        if (FAILED(WinInit(hInstance, nShowCmd, &hWnd, &hAccel)))
            goto Cleanup;

        g_hWnd = hWnd;

        // Create game manager (which creates game board internally)
        try {
            g_pCGameManager = new CGameManager(hWnd);
        } catch (...) {
            goto Cleanup;
        }

        // Initialize ink system (gracefully handles tablet absence)
        if (g_pCGameBoard && g_pCGameBoard->m_pInk)
            g_pCGameBoard->m_pInk->Init();

        // Read difficulty from registry
        {
            DWORD dwDiff = 0;
            if (ReadRegValueDWORD(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Inkball",
                                   L"Difficulty", (BYTE*)&dwDiff)) {
                CBoardManager_SetDifficulty(dwDiff);
            } else {
                CreateInkballKey();
                g_CRegistryManager.WriteDifficulty(0);
                CBoardManager_SetDifficulty(0);
            }
        }

        // Handle command line (/r:filename for custom board)
        if (lpCmdLine && *lpCmdLine) {
            if (lpCmdLine[0] == L'/' && (lpCmdLine[1] == L'r' || lpCmdLine[1] == L'R')
                && lpCmdLine[2] == L':') {
                LPWSTR pFile = lpCmdLine + 3;
                if (*pFile == L'"') pFile++;
                size_t len = wcslen(pFile);
                if (len > 0 && pFile[len - 1] == L'"') pFile[len - 1] = 0;
                if (!CBoardManager_LoadBoardFromResources(pFile, BoardData, &iBoardSizeBytes))
                    CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            } else {
                CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
            }
        } else {
            CBoardManager_LoadRandomBoardFromResources(BoardData, &iBoardSizeBytes);
        }

        // Load the first board
        if (g_pCGameManager) {
            g_pCGameManager->LoadBoard(BoardData, iBoardSizeBytes);
            g_pCGameManager->m_bBoardActive = 1;
        }

        SetMenuChecks(hWnd);

        // Create waitable timer for game loop (15ms period)
        hTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        LARGE_INTEGER dueTime;
        dueTime.QuadPart = TIMER_PERIOD_100NS;
        if (hTimer)
            SetWaitableTimer(hTimer, &dueTime, 0, nullptr, nullptr, FALSE);

        ShowWindow(hWnd, nShowCmd);
        UpdateWindow(hWnd);

        // Main message loop
        MSG msg = {};
        for (;;) {
            // Wait for timer or messages
            DWORD dwWait = MsgWaitForMultipleObjects(1, &hTimer, FALSE, INFINITE, QS_ALLINPUT);
            if (dwWait == WAIT_OBJECT_0) {
                // Timer fired - update game
                SetWaitableTimer(hTimer, &dueTime, 0, nullptr, nullptr, FALSE);
                if (g_pCGameManager)
                    g_pCGameManager->PerformGameUpdate();
            }

            // Process all pending messages
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    wParam = (int)msg.wParam;
                    goto Cleanup;
                }
                if (!TranslateAcceleratorW(hWnd, hAccel, &msg)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
        }
    }

Cleanup:
    if (hTimer) {
        CloseHandle(hTimer);
        hTimer = nullptr;
    }
    if (g_pCGameManager) {
        if (g_pCGameBoard) {
            delete g_pCGameBoard;
            g_pCGameBoard = nullptr;
        }
        delete g_pCGameManager;
        g_pCGameManager = nullptr;
    }
    if (pTheme) {
        pTheme->Release();
        pTheme = nullptr;
    }
    if (g_gdiplusToken) {
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        g_gdiplusToken = 0;
    }
    if (bComInit)
        CoUninitialize();

    return wParam;
}
