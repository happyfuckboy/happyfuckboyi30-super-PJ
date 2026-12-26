// 시험용. 지금 보이는 창을 위에서부터 적고, 바뀔 때마다 디버그 출력으로 알린다. 화면에는 아무것도 띄우지 않는다.
#include "ce.h"

enum { MAX_WINDOWS = 24 };
typedef struct { HANDLE window; RECT area; } SEEN;

static SEEN seen[MAX_WINDOWS], last[MAX_WINDOWS];
static int count, last_count;

static int note(HANDLE window, long unused)
{
    (void)unused;
    if (count == MAX_WINDOWS) return 0;
    if (IsWindowVisible(window)) {
        seen[count].window = window;
        GetWindowRect(window, &seen[count++].area);
    }
    return 1;
}

static int changed(void)
{
    const char *left = (const char *)seen, *right = (const char *)last;
    unsigned index;
    if (count != last_count) return 1;
    for (index = 0; index < count * sizeof(SEEN); index++)
        if (left[index] != right[index]) return 1;
    return 0;
}

int start(HANDLE instance, HANDLE previous, WCHAR *command, int show)
{
    WCHAR kind[64], title[64], line[256];
    int index;
    (void)instance; (void)previous; (void)command; (void)show;
    for (;;) {
        count = 0;
        EnumWindows(note, 0);
        if (changed()) {
            HANDLE front = GetForegroundWindow();
            wsprintfW(line, L"[WIN] ---- %d\r\n", GetTickCount());
            OutputDebugStringW(line);
            for (index = 0; index < count; index++) {
                const RECT *area = &seen[index].area;
                kind[0] = title[0] = 0;
                GetClassNameW(seen[index].window, kind, 64);
                GetWindowTextW(seen[index].window, title, 64);
                wsprintfW(line, L"[WIN] %s%s | %s | %d,%d %dx%d\r\n", seen[index].window == front ? L"*" : L"", kind, title,
                          area->left, area->top, area->right - area->left, area->bottom - area->top);
                OutputDebugStringW(line);
                last[index] = seen[index];
            }
            last_count = count;
        }
        Sleep(500);
    }
}
