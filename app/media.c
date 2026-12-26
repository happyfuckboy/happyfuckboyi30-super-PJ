// 폰 음악 화면. 순정 위에 뜨고, 접으면 작은 단추만 남는다. 순정 파일은 고치지 않는다.
// 조작: 순정 블루투스 앱의 숨은 점검 창(CEngMode)에 단추 번호를 보낸다.
// 상태: 같은 앱의 메모리를 읽기만 한다. 주소는 순정 00.061의 btHAbigP.exe에서만 맞는다.
// 포커스를 가져가지 않아 물리 버튼은 순정으로 간다.
#include "ce.h"

enum { KEY_PLAY = 0x3f8, KEY_PAUSE = 0x3f9, KEY_PREVIOUS = 0x3fb, KEY_NEXT = 0x3fc };
enum { PHONE_ROOT = 0xab90c, LINKED = 0xc1b, PHONE_INDEX = 0xbb4, PHONES = 0x9c4, PHONE_SIZE = 0x5c, PHONE_NAME = 0x17,
       PLAYER = 0x2bbc, PLAY_STATE = 0x404, NAME_BYTES = 0x21, MAX_PHONES = 5,
       TRACK = 0x2bd0, TITLE = 0x53, ARTIST = 0x153, TEXT_BYTES = 0x100 };
enum { BOUNCE = 500 };  // 밀리초
enum { FOLD, PREVIOUS, PLAY, NEXT, BUTTONS, NONE = -1 };

#define COLOR(r, g, b) ((unsigned)(r) | (unsigned)(g) << 8 | (unsigned)(b) << 16)
#define BACK COLOR(13, 16, 22)
#define PANEL COLOR(30, 38, 52)
#define PRESSED COLOR(70, 86, 112)
#define ACCENT COLOR(38, 104, 232)
#define WHITE COLOR(255, 255, 255)
#define DIM COLOR(110, 120, 136)
#define SOFT COLOR(176, 186, 202)
#define GREEN COLOR(64, 210, 130)

typedef struct { int linked, playing; WCHAR name[TEXT_BYTES], title[TEXT_BYTES], artist[TEXT_BYTES]; } STATE;

static const RECT buttons[BUTTONS] = {{640, 24, 776, 92}, {40, 190, 270, 440}, {285, 190, 515, 440}, {530, 190, 760, 440}};
static const RECT folded_place = {650, 8, 790, 56}, open_place = {0, 0, 800, 480};
static STATE state, fresh;
static int folded = 1, pressed = NONE, seen_player = -1;
static HANDLE large_font, small_font;

static int read_at(HANDLE process, unsigned address, void *buffer, unsigned size)
{
    unsigned done = 0;
    return ReadProcessMemory(process, (const void *)address, buffer, size, &done) && done == size;
}

static int read_text(HANDLE process, unsigned address, unsigned size, WCHAR *wide)
{
    char text[TEXT_BYTES + 1] = {0};
    if (!read_at(process, address, text, size)) return 0;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, TEXT_BYTES);
    wide[TEXT_BYTES - 1] = 0;
    return 1;
}

static int read_state(HANDLE target, STATE *now)
{
    unsigned id = 0, root = 0, player = 0, track = 0;
    unsigned char linked = 0, index = 0, play = 0;
    HANDLE process;
    int ok;
    GetWindowThreadProcessId(target, &id);
    process = OpenProcess(0, 0, id);
    if (!process) return 0;
    ok = read_at(process, PHONE_ROOT, &root, 4) && root && read_at(process, root + LINKED, &linked, 1)
        && read_at(process, root + PHONE_INDEX, &index, 1) && read_at(process, root + PLAYER, &player, 4)
        && player && read_at(process, player + PLAY_STATE, &play, 1);
    if (ok && linked && index < MAX_PHONES)
        ok = read_text(process, root + PHONES + index * PHONE_SIZE + PHONE_NAME, NAME_BYTES, now->name)
            && read_at(process, root + TRACK, &track, 4) && track
            && read_text(process, track + TITLE, TEXT_BYTES, now->title)
            && read_text(process, track + ARTIST, TEXT_BYTES, now->artist);
    CloseHandle(process);
    if (!ok) return 0;
    now->linked = linked == 1;
    // 순정이 바꾼 값만 따라간다. 우리가 보낸 명령은 순정 값에 나타나지 않는다.
    now->playing = play == seen_player ? state.playing : play == 1;
    seen_player = play;
    return 1;
}

static void refresh(HANDLE window)
{
    const char *before = (const char *)&state, *after = (const char *)&fresh;
    HANDLE target = FindWindowW(L"CEngMode", 0);
    unsigned index = 0;
    memset(&fresh, 0, sizeof fresh);
    if (!target || !read_state(target, &fresh)) memset(&fresh, 0, sizeof fresh);
    if (!fresh.linked) fresh.playing = 0;
    while (index < sizeof state && before[index] == after[index]) index++;
    if (index == sizeof state) return;  // 바뀐 것이 없으면 다시 그리지 않는다
    if (fresh.linked != state.linked) OutputDebugStringW(fresh.linked ? L"[MEDIA] linked" : L"[MEDIA] not linked");
    state = fresh;
    InvalidateRect(window, 0, 0);
}

static void send_key(unsigned key)
{
    HANDLE target = FindWindowW(L"CEngMode", 0);
    if (!target) return;
    PostMessageW(target, WM_COMMAND, key, 0);  // 누름과 뗌. 순정도 같은 명령을 두 번 보낸다
    PostMessageW(target, WM_COMMAND, key, 0);
}

static void place(HANDLE window)
{
    const RECT *spot = folded ? &folded_place : &open_place;
    SetWindowPos(window, HWND_TOPMOST, spot->left, spot->top, spot->right - spot->left, spot->bottom - spot->top,
                 SWP_NOACTIVATE);
    InvalidateRect(window, 0, 0);
}

static void box(HANDLE dc, const RECT *area, unsigned color, int round)
{
    HANDLE brush = CreateSolidBrush(color), before = SelectObject(dc, brush);
    RoundRect(dc, area->left, area->top, area->right, area->bottom, round, round);
    SelectObject(dc, before);
    DeleteObject(brush);
}

static void triangle(HANDLE dc, int x, int y, int width, int half)
{
    POINT points[3] = {{x, y - half}, {x + width, y}, {x, y + half}};
    Polygon(dc, points, 3);
}

static void write_text(HANDLE dc, HANDLE font, const WCHAR *text, RECT area, unsigned color, unsigned format)
{
    HANDLE before = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &area, format | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, before);
}

static void icon(HANDLE dc, int button, unsigned color)
{
    const RECT *area = &buttons[button];
    int x = (area->left + area->right) / 2, y = (area->top + area->bottom) / 2;
    HANDLE brush = CreateSolidBrush(color), before = SelectObject(dc, brush);
    if (button == PLAY && state.playing) {
        RECT left = {x - 40, y - 52, x - 12, y + 52}, right = {x + 12, y - 52, x + 40, y + 52};
        FillRect(dc, &left, brush);
        FillRect(dc, &right, brush);
    } else if (button == PLAY) {
        triangle(dc, x - 38, y, 92, 58);
    } else {
        int side = button == NEXT ? 1 : -1;
        RECT bar = {x + side * 44 - 5, y - 40, x + side * 44 + 5, y + 40};
        triangle(dc, x - side * 44, y, side * 44, 40);
        triangle(dc, x, y, side * 44, 40);
        FillRect(dc, &bar, brush);
    }
    SelectObject(dc, before);
    DeleteObject(brush);
}

static void draw(HANDLE dc)
{
    RECT dot = {40, 32, 58, 50}, name = {72, 22, 620, 60}, title = {40, 76, 620, 128}, artist = {40, 130, 620, 168};
    RECT fold = {0, 0, 140, 48};
    int button;
    if (folded) {
        box(dc, &fold, PANEL, 0);
        write_text(dc, small_font, L"폰 음악", fold, state.linked ? WHITE : DIM, DT_CENTER);
        return;
    }
    box(dc, &open_place, BACK, 0);
    box(dc, &dot, state.linked ? GREEN : DIM, 20);
    write_text(dc, small_font, state.linked ? state.name : L"연결 안 됨", name, SOFT, DT_LEFT);
    write_text(dc, large_font, !state.linked ? L"폰을 기다리는 중" : *state.title ? state.title : L"폰 음악", title, WHITE, DT_LEFT);
    write_text(dc, small_font, state.linked ? state.artist : L"폰의 블루투스를 켜 두면 연결됩니다", artist, SOFT, DT_LEFT);
    for (button = FOLD; button < BUTTONS; button++) {
        unsigned color = button == PLAY && state.linked ? ACCENT : PANEL;
        box(dc, &buttons[button], pressed == button ? PRESSED : color, 28);
        if (button != FOLD) icon(dc, button, state.linked ? WHITE : DIM);
    }
    write_text(dc, small_font, L"접기", buttons[FOLD], WHITE, DT_CENTER);
}

static void paint(HANDLE window)
{
    PAINTSTRUCT info;
    RECT area = {0, 0, 0, 0};
    HANDLE screen = BeginPaint(window, &info), dc = CreateCompatibleDC(screen), bitmap, before;
    GetClientRect(window, &area);
    bitmap = CreateCompatibleBitmap(screen, area.right, area.bottom);
    before = SelectObject(dc, bitmap);
    SelectObject(dc, GetStockObject(NULL_PEN));
    SetBkMode(dc, TRANSPARENT);
    draw(dc);
    BitBlt(screen, 0, 0, area.right, area.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, before);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(window, &info);
}

static int find_button(int x, int y)
{
    int button;
    if (folded) return FOLD;
    for (button = FOLD; button < BUTTONS; button++) {
        const RECT *area = &buttons[button];
        if (x >= area->left && x < area->right && y >= area->top && y < area->bottom) return button;
    }
    return NONE;
}

// 손을 뗀 신호는 오지 않을 때가 있어 누르는 순간 바로 동작한다.
static void press(HANDLE window, int button)
{
    static unsigned folded_at;
    pressed = button;
    if (button == FOLD) {
        pressed = NONE;
        if (GetTickCount() - folded_at < BOUNCE) return;  // 한 번 눌렀는데 두 번 들어온 것
        folded_at = GetTickCount();
        folded = !folded;
        OutputDebugStringW(folded ? L"[MEDIA] fold " : L"[MEDIA] open ");
        place(window);
        return;
    }
    if (button != NONE && state.linked) {
        if (button == PLAY) {
            send_key(state.playing ? KEY_PAUSE : KEY_PLAY);
            state.playing = !state.playing;
        } else {
            send_key(button == NEXT ? KEY_NEXT : KEY_PREVIOUS);
        }
    }
    InvalidateRect(window, 0, 0);
}

static void release(HANDLE window)
{
    if (pressed == NONE) return;
    pressed = NONE;
    InvalidateRect(window, 0, 0);
}

static long on_message(HANDLE window, unsigned message, unsigned wparam, long lparam)
{
    switch (message) {
    case WM_LBUTTONDOWN:
        press(window, find_button((short)(lparam & 0xffff), (short)(lparam >> 16)));
        return 0;
    case WM_LBUTTONUP:
        release(window);
        return 0;
    case WM_TIMER:  // 순정 창이 덮으면 다시 위로 올라오고, 연결 상태를 새로 읽는다
        release(window);
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        refresh(window);
        return 0;
    case WM_PAINT:
        paint(window);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static HANDLE make_font(int height, int weight)
{
    LOGFONT font = {0};
    font.height = -height;
    font.weight = weight;
    font.quality = ANTIALIASED_QUALITY;
    return CreateFontIndirectW(&font);
}

int start(HANDLE instance, HANDLE previous, WCHAR *command, int show)
{
    WNDCLASS kind = {0};
    MSG message;
    HANDLE window;
    (void)previous; (void)command; (void)show;
    large_font = make_font(38, FW_BOLD);
    small_font = make_font(24, FW_BOLD);  // 보통 굵기는 순정 글꼴에서 빈칸이 지나치게 넓다
    kind.procedure = on_message;
    kind.instance = instance;
    kind.name = L"I30MEDIA";
    RegisterClassW(&kind);
    window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"I30MEDIA", L"I30MEDIA", WS_POPUP | WS_VISIBLE,
                             folded_place.left, folded_place.top, folded_place.right - folded_place.left,
                             folded_place.bottom - folded_place.top, 0, 0, instance, 0);
    OutputDebugStringW(window ? L"[MEDIA] window ok" : L"[MEDIA] window failed");
    SetTimer(window, 1, 1000, 0);
    while (GetMessageW(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
