// WinCE 6.0에서 쓰는 함수와 구조체 중 우리 앱에 필요한 것만 적었다.
// 함수를 더 쓰려면 여기에 선언하고 tools/build_app.py의 ORDINALS에 번호를 넣는다.
#ifndef I30_CE_H
#define I30_CE_H

typedef unsigned short WCHAR;
typedef void *HANDLE;
typedef struct { long left, top, right, bottom; } RECT;
typedef struct { HANDLE dc; int erase; RECT area; int restore, update; unsigned char reserved[32]; } PAINTSTRUCT;
typedef struct { HANDLE window; unsigned message, wparam; long lparam; unsigned time; long x, y; } MSG;
typedef struct {
    unsigned style;
    long (*procedure)(HANDLE, unsigned, unsigned, long);
    int class_extra, window_extra;
    HANDLE instance, icon, cursor, background;
    const WCHAR *menu, *name;
} WNDCLASS;

enum { WM_PAINT = 0x0f, WM_TIMER = 0x113, WM_LBUTTONDOWN = 0x201 };
enum { WS_EX_TOPMOST = 8, WS_EX_NOACTIVATE = 0x08000000 };
enum { SWP_NOSIZE = 1, SWP_NOMOVE = 2, SWP_NOACTIVATE = 0x10 };
#define HWND_TOPMOST ((HANDLE)-1)
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
enum { DT_CENTER = 1, DT_VCENTER = 4, DT_SINGLELINE = 0x20, TRANSPARENT = 1 };

void OutputDebugStringW(const WCHAR *text);
unsigned short RegisterClassW(const WNDCLASS *kind);
HANDLE CreateWindowExW(unsigned extended, const WCHAR *kind, const WCHAR *title, unsigned style, int x, int y,
                       int width, int height, HANDLE parent, HANDLE menu, HANDLE instance, void *extra);
long DefWindowProcW(HANDLE window, unsigned message, unsigned wparam, long lparam);
int GetMessageW(MSG *message, HANDLE window, unsigned first, unsigned last);
int TranslateMessage(const MSG *message);
long DispatchMessageW(const MSG *message);
HANDLE BeginPaint(HANDLE window, PAINTSTRUCT *paint);
int EndPaint(HANDLE window, const PAINTSTRUCT *paint);
int GetClientRect(HANDLE window, RECT *area);
int InvalidateRect(HANDLE window, const RECT *area, int erase);
int FillRect(HANDLE dc, const RECT *area, HANDLE brush);
int DrawTextW(HANDLE dc, const WCHAR *text, int length, RECT *area, unsigned format);
HANDLE CreateSolidBrush(unsigned color);
int DeleteObject(HANDLE object);
int SetWindowPos(HANDLE window, HANDLE after, int x, int y, int width, int height, unsigned flags);
unsigned SetTimer(HANDLE window, unsigned id, unsigned milliseconds, void *callback);
int SetBkMode(HANDLE dc, int mode);
unsigned SetTextColor(HANDLE dc, unsigned color);

#endif
