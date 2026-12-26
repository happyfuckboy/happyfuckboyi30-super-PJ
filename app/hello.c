// 내비에서 처음으로 돌려 보는 우리 프로그램.
// 순정 화면 위에 작은 창을 띄우고 터치 횟수를 센다. 포커스를 가져가지 않아 물리 버튼 동작은 그대로다.
#include "ce.h"

#define TOUCH_TEXT 64
static int touches;

static void append_number(WCHAR *text, int value)
{
    WCHAR digits[12];
    int count = 0;
    while (*text) text++;
    do { digits[count++] = (WCHAR)(L'0' + value % 10); value /= 10; } while (value);
    while (count) *text++ = digits[--count];
    *text = 0;
}

static long on_message(HANDLE window, unsigned message, unsigned wparam, long lparam)
{
    if (message == WM_LBUTTONDOWN) {
        WCHAR line[TOUCH_TEXT] = L"[I30APP] touch ";
        append_number(line, ++touches);
        OutputDebugStringW(line);
        InvalidateRect(window, 0, 1);
        return 0;
    }
    if (message == WM_TIMER) {  // 뒤에 뜬 순정 창이 덮으면 다시 위로 올라온다
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        WCHAR line[TOUCH_TEXT] = L"I30 우리 앱  터치 ";
        RECT area = {0, 0, 0, 0};
        HANDLE dc = BeginPaint(window, &paint), brush = CreateSolidBrush(0x00603010);
        GetClientRect(window, &area);
        FillRect(dc, &area, brush);
        DeleteObject(brush);
        append_number(line, touches);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, 0x00ffffff);
        DrawTextW(dc, line, -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

int start(HANDLE instance, HANDLE previous, WCHAR *command, int show)
{
    WNDCLASS kind = {0};
    MSG message;
    HANDLE window;
    (void)previous; (void)command; (void)show;
    OutputDebugStringW(L"[I30APP] start");
    kind.procedure = on_message;
    kind.instance = instance;
    kind.name = L"I30APP";
    RegisterClassW(&kind);
    window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"I30APP", L"I30APP", WS_POPUP | WS_VISIBLE,
                             250, 8, 300, 48, 0, 0, instance, 0);
    OutputDebugStringW(window ? L"[I30APP] window ok" : L"[I30APP] window failed");
    SetTimer(window, 1, 1000, 0);
    while (GetMessageW(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
