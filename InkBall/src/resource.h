//
// resource.h - Resource identifiers for InkBall
// Recovered from PDB symbols + resource scripts
//
#pragma once

// Resource IDs
#define IDI_INKBALL          101
#define IDR_MENU             102
#define IDR_ACCELERATOR      103
#define IDB_GAMEPIECES       501
#define IDR_BOARDDATA        20001

// Menu command IDs
#define IDM_EXIT             40000
#define IDM_NEWGAME          40001
#define IDM_BEGINNER         40002
#define IDM_NOVICE           40003
#define IDM_INTERMEDIATE     40004
#define IDM_ADVANCED         40005
#define IDM_EXPERT           40006
#define IDM_PAUSE            40010
#define IDM_HELP             40040
#define IDM_ABOUT            40041
#define IDM_CLEARINK         40042

// String table IDs (from MUI/ballgame.rc)
#define IDS_APPNAME          15000
#define IDS_GAMEOVER         15001
#define IDS_OUTOFTIME        15002
#define IDS_WRONGCOLOR       15003
#define IDS_ERROR            15011
#define IDS_BOARDLOADERROR   15012
#define IDS_DDRAWERROR       15013
#define IDS_NOFILES          15014
#define IDS_BADCMDLINE       15015
#define IDS_LICENSEDENY      15016
#define IDS_HELPERROR        15017
#define IDS_GENERALERROR     15018
#define IDS_TERMINALSVC      15019
#define IDS_CUSTOM           15020
#define IDS_TITLE            15051
#define IDS_DESCRIPTION      15052

// Cursor resource (IDC_PEN is Vista system cursor 0x7F77)
#define IDC_PEN_CURSOR       0x7F77

// Board constants
#define MAX_BOARD_COLS       17
#define MAX_BOARD_ROWS       17
#define MAX_TILES            (MAX_BOARD_COLS * MAX_BOARD_ROWS)  // 289
#define MAX_BALLS            64
#define MAX_UPDATE_OBJECTS   300
#define MAX_MOVING_OBJECTS   64
#define MAX_UPDATE_RECTS     289
#define MAX_INK_STROKES      20

// Default window dimensions (board area)
#define DEFAULT_BOARD_WIDTH  544
#define DEFAULT_BOARD_HEIGHT 586

// Timer constants
#define TIMER_PERIOD_100NS   (-150000LL)   // 15ms in 100-nanosecond units
#define PHYSICS_SUBSTEP_MS   4
#define DELTA_TIME_CAP       66             // 0x42 ms max frame delta

// Tile type identifiers (from BuildTileObject high nibble)
#define TILETYPE_FLOOR       0
#define TILETYPE_LAUNCHER    1
#define TILETYPE_DRAIN       2
#define TILETYPE_WALL        3
#define TILETYPE_BREAKWALL   4
#define TILETYPE_OWF         5
#define TILETYPE_RLGRAY      6
#define TILETYPE_RLCOLORED   7
#define TILETYPE_CHEVRON     8
#define TILETYPE_FLOORBALL   9
#define TILETYPE_BUMPER      10

// Tile sub-type codes (stored in CBoardTile::m_nSubType / offset +76)
#define SUBTYPEID_FLOOR      0
#define SUBTYPEID_LAUNCHER   1
#define SUBTYPEID_DRAIN_BASE 2   // +orientation → 2..5
#define SUBTYPEID_WALL       6
#define SUBTYPEID_BREAKWALL  9
#define SUBTYPEID_OWF        10
#define SUBTYPEID_BUMPER     11

// Collision return values (from CareAboutCollisions)
#define COLLISION_NONE       0
#define COLLISION_NONDEFLECT 1
#define COLLISION_DEFLECT    2

// Scoring
static const int DrainPoints[6]  = { 0, 200, 400, 800, 1600, 0 };
static const int BreakPoints[6]  = { 10, 10, 10, 10, 10, 0 };

// Ball color indices
#define BALLCOLOR_GRAY       0
#define BALLCOLOR_RED        1
#define BALLCOLOR_BLUE       2
#define BALLCOLOR_GREEN      3
#define BALLCOLOR_GOLD       4

// Tile count thresholds (CTileManager awards bonus tiles)
#define TILE_BONUS_SCORE     1600

// DDERR values we check (guarded - ddraw.h may define them)
#ifndef DDERR_SURFACELOST
#define DDERR_SURFACELOST        ((HRESULT)0x887601C2L)
#endif
#ifndef DDERR_WRONGMODE
#define DDERR_WRONGMODE          ((HRESULT)0x887601CBL)
#endif
#ifndef DDERR_EXCLUSIVEMODEALREADYSET
#define DDERR_EXCLUSIVEMODEALREADYSET ((HRESULT)0x887601C5L)
#endif

// Bitmap rect count
#define NUM_BITMAP_RECTS     159
