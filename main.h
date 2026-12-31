/* CursorSet - shared definitions. Pure Win32 C, no CRT. */
#ifndef MAIN_H
#define MAIN_H

#include <windows.h>
#include <shellapi.h>
#include "resource.h"

#define APP_TITLE L"CursorSet"
#define APP_HOMEPAGE L"https://www.hudi.site"
#define APP_CLASS L"CursorSetMain"
#define OVERLAY_CLASS L"CursorSetOverlay"
#define MAX_PARTICLES 64
#define PMODE_DRIFT   0
#define PMODE_GRAVITY 1
#define MAX_CLICK_FX 24
#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_TICK (WM_APP + 2)
#define TRAY_ID 1

#define MAX_MARKS 64
#define MAX_MARK_POINTS 256
#define MARK_TOOL_LINE  0
#define MARK_TOOL_RECT  1
#define MARK_TOOL_ARROW 2

typedef enum
{
    SHAPE_BUBBLE   = 0x01,
    SHAPE_STAR     = 0x02,
    SHAPE_HEART    = 0x04,
    SHAPE_DIAMOND  = 0x08,
    SHAPE_SNOW     = 0x10,
    SHAPE_TRIANGLE = 0x20,
    SHAPE_ALL      = 0x3f
} ShapeMode;
typedef enum
{
    COL_CYAN,
    COL_RED,
    COL_YELLOW,
    COL_GREEN,
    COL_MULTI
} ColorMode;
typedef enum
{
    SIZE_LARGE,
    SIZE_SMALL,
    SIZE_MIXED
} SizeMode;
typedef enum
{
    COUNT_HIGH,
    COUNT_NORMAL,
    COUNT_LOW
} CountMode;
typedef enum
{
    SPEED_SHORT,
    SPEED_NORMAL,
    SPEED_LONG
} SpeedLenMode;

#define PAL_WHITE 0
#define PAL_RED 1
#define PAL_GREEN 2
#define PAL_BLUE 3
#define PAL_YELLOW 4
#define PAL_CYAN 5
#define PAL_MAGENTA 6
#define PAL_ORANGE 7
#define PALETTE_COUNT 8

#define FX_LEFT       0
#define FX_RIGHT      1
#define FX_MIDDLE     2
#define FX_WHEEL_UP   3
#define FX_WHEEL_DOWN 4
#define FX_DRAG       5
#define FX_DOUBLE     6
#define FX_LONG       7
#define FX_COUNT      8

typedef struct
{
    ShapeMode shape;
    ColorMode color;
    SizeMode size;
    CountMode count;
    BOOL idleFade;
    int maxStars;
    int posX, posY;
    BOOL shakeZoom;
    BOOL cursorTrail;
    int cursorTrailLen;
    BOOL clickFirework;
    int fireworkColor;   /* -1 = multi-color, 0..7 = palette index */
    BOOL speedLines;
    int speedColor;
    SpeedLenMode speedLen;
    BOOL crosshair;
    BOOL crosshairOnPress;  /* show crosshair only while a mouse button is held */
    BOOL gravityOn;         /* gravity particles: pulled toward the cursor */
    BOOL timeMark;          /* timestamp label on each click */
    BOOL coordDisplay;      /* live cursor coordinates */
    BOOL screenRuler;       /* drag-to-measure ruler */
    BOOL highlighter;
    BOOL highlighterBreath;
    BOOL clickFx;
    BOOL clickText;
    BOOL spotlight;
    BOOL locateCtrl;
    BOOL trackMouse;        /* KDE-style: hold Ctrl+Alt to highlight pointer */
    BOOL keyViz;
    BOOL windowReveal;
    BOOL cursorWrap;
    BOOL edgeBarrier;       /* KDE-style sticky internal monitor edges */
    int edgeBarrierWidth;   /* 10..100 px, larger = stickier */
    BOOL edgeBarrierShiftBypass; /* Hold Shift to cross the barrier */
    BOOL cursorHide;
    BOOL hideOnKeyboard;
    BOOL hideOnIdle;
    int hideIdleSec;
    BOOL particleOn;
    int lang;           /* 0=Simplified Chinese, 1=English */
    int autoButton;      /* 0=left, 1=right, 2=middle */
    int autoInterval;    /* milliseconds, >= 50 */
    int autoCount;       /* 0 = unlimited */
    int autoPattern;     /* 0=single, 1=double, 2=triple */
    int autoHoldMs;      /* button down hold time, 0 = instant */
    BOOL autoCountdown;  /* 3-2-1 before first click */
    int autoHotkeyMod;   /* bits: 1=Ctrl, 2=Shift, 4=Alt */
    int autoHotkeyVk;
    int lockHotkeyMod;   /* bits: 1=Ctrl, 2=Shift, 4=Alt */
    int lockHotkeyVk;
    int rulerHotkeyMod;
    int rulerHotkeyVk;
    int markHotkeyMod;
    int markHotkeyVk;
    int menuHotkeyMod;
    int menuHotkeyVk;
    int markColor;
    int markWidth;
    int markTool;
    BOOL markFade;
    int crosshairColor;
    int highlighterColor;
    int clickLeftColor;
    int clickRightColor;
    int clickMiddleColor;
    int wheelUpColor;
    int wheelDownColor;
    int dragColor;
    int doubleColor;
    int longColor;
} Config;

typedef struct
{
    int x, y;
    int vx, vy;
    int age, life;
    int size;
    int shape; /* SHAPE_BUBBLE / SHAPE_STAR */
    int mode;  /* PMODE_DRIFT / PMODE_GRAVITY */
    COLORREF rgb;
    int alpha;
    BOOL alive;
} Particle;

typedef struct
{
    int x, y;
    int age, life;
    int kind;   /* FX_* */
    BOOL alive;
} ClickEffect;

typedef struct
{
    int kind;              /* MARK_TOOL_* */
    int color;             /* palette index */
    int width;             /* 1..5 */
    int fade;              /* temporary stroke: fades out after a delay */
    DWORD born;
    int pointCount;
    POINT pts[MAX_MARK_POINTS];
    int x0, y0, x1, y1;    /* rectangles and arrows */
    BOOL alive;
} Mark;

typedef struct
{
    HINSTANCE hInst;
    HWND hwndMain;
    HWND hwndOverlay;
    BOOL gdiFallback;       /* overlay fell back from UpdateLayeredWindow */
    HICON hTrayOn;
    HDC hdcMem;
    HBITMAP hDib;
    HBITMAP hOldBmp;
    BYTE *bits;
    int screenW, screenH;
    int screenX, screenY;
    Particle particles[MAX_PARTICLES];
    ClickEffect clickFx[MAX_CLICK_FX];
    int cursorX, cursorY;
    BOOL lockFollow;        /* spotlight/highlighter pinned to lockX/lockY */
    int lockX, lockY;
    BOOL markMode;          /* session-only annotation mode */
    BOOL mouseDown;         /* any mouse button currently held */
    int lastX, lastY;
    int velX, velY;         /* recent pointer velocity for speed lines */
    DWORD velTick;
    BOOL cursorIdle;
    DWORD lastMoveTick;
    Config cfg;
    BOOL running;
    BOOL menuOpen;
    BOOL modalOpen;
    HANDLE hStopEvent;
    HANDLE hThread;
    DWORD seed;
    DWORD zoomStart, zoomUntil;
    DWORD locateUntil;
    BOOL trackMouseHeld;    /* pure Ctrl+Alt held (no Shift); session state */
    BOOL pickerActive;
    COLORREF pickerColor;
    DWORD pickerUntil;
    BOOL autoRunning;
} App;

extern App g_app;

/* main.c */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPSTR cmd, int show);
void LockFollow_Toggle(void);

#endif
