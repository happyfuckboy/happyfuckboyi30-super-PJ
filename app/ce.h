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

typedef struct {
    long height, width, escapement, orientation, weight;
    unsigned char italic, underline, strike, charset, out, clip, quality, pitch;
    WCHAR face[32];
} LOGFONT;
typedef struct { long x, y; } POINT;
typedef struct { unsigned short year, month, weekday, day, hour, minute, second, millisecond; } SYSTEMTIME;

enum { WM_PAINT = 0x0f, WM_COMMAND = 0x111, WM_TIMER = 0x113, WM_LBUTTONDOWN = 0x201, WM_LBUTTONUP = 0x202 };
enum { WS_EX_TOPMOST = 8, WS_EX_NOACTIVATE = 0x08000000 };
enum { SW_HIDE = 0, SW_SHOWNA = 8 };
enum { SWP_NOSIZE = 1, SWP_NOMOVE = 2, SWP_NOACTIVATE = 0x10 };
#define HWND_TOPMOST ((HANDLE)-1)
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
enum { DT_LEFT = 0, DT_CENTER = 1, DT_RIGHT = 2, DT_VCENTER = 4, DT_SINGLELINE = 0x20, DT_END_ELLIPSIS = 0x8000,
       TRANSPARENT = 1 };
enum { FW_BOLD = 700, ANTIALIASED_QUALITY = 4, NULL_PEN = 8, CP_UTF8 = 65001, SRCCOPY = 0x00cc0020 };

void *memset(void *target, int value, unsigned size);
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
HANDLE CreateFontIndirectW(const LOGFONT *font);
HANDLE SelectObject(HANDLE dc, HANDLE object);
HANDLE GetStockObject(int number);
int RoundRect(HANDLE dc, int left, int top, int right, int bottom, int width, int height);
int Polygon(HANDLE dc, const POINT *points, int count);
HANDLE CreateCompatibleDC(HANDLE dc);
HANDLE CreateCompatibleBitmap(HANDLE dc, int width, int height);
int BitBlt(HANDLE target, int x, int y, int width, int height, HANDLE source, int from_x, int from_y, unsigned mode);
int DeleteDC(HANDLE dc);
HANDLE FindWindowW(const WCHAR *kind, const WCHAR *title);
int PostMessageW(HANDLE window, unsigned message, unsigned wparam, long lparam);
unsigned GetWindowThreadProcessId(HANDLE window, unsigned *process);
HANDLE OpenProcess(unsigned access, int inherit, unsigned process);
int ReadProcessMemory(HANDLE process, const void *address, void *buffer, unsigned size, unsigned *done);
int CloseHandle(HANDLE handle);
unsigned GetTickCount(void);
void Sleep(unsigned milliseconds);
int EnumWindows(int (*visit)(HANDLE window, long extra), long extra);
int ShowWindow(HANDLE window, int show);
int IsWindowVisible(HANDLE window);
int GetWindowRect(HANDLE window, RECT *area);
HANDLE GetForegroundWindow(void);
int GetClassNameW(HANDLE window, WCHAR *text, int capacity);
int GetWindowTextW(HANDLE window, WCHAR *text, int capacity);
int wsprintfW(WCHAR *text, const WCHAR *format, ...);
void GetLocalTime(SYSTEMTIME *now);
int SystemTimeToFileTime(const SYSTEMTIME *time, unsigned long long *ticks);
int FileTimeToSystemTime(const unsigned long long *ticks, SYSTEMTIME *time);
int MultiByteToWideChar(unsigned page, unsigned flags, const char *text, int length, WCHAR *wide, int capacity);

#endif
