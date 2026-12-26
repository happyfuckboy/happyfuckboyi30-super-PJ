// 폰 음악 화면. 순정 위에 뜨고, 접으면 작은 단추만 남는다. 순정 파일은 고치지 않는다.
// 조작: 순정 블루투스 앱의 숨은 점검 창(CEngMode)에 단추 번호를 보낸다.
// 상태: 같은 앱의 메모리를 읽기만 한다. 주소는 순정 00.061의 btHAbigP.exe에서만 맞는다.
// 포커스를 가져가지 않아 물리 버튼은 순정으로 간다.
// 물리 PHONE 버튼을 누르면 뜨고, 다른 화면을 고르거나 후진하면 숨는다.
#include "ce.h"

enum { KEY_PLAY = 0x3f8, KEY_PAUSE = 0x3f9, KEY_PREVIOUS = 0x3fb, KEY_NEXT = 0x3fc };
enum { PHONE_ROOT = 0xab90c, LINKED = 0xc1b, PHONE_INDEX = 0xbb4, PHONES = 0x9c4, PHONE_SIZE = 0x5c, PHONE_NAME = 0x17,
       PLAYER = 0x2bbc, PLAY_STATE = 0x404, NAME_BYTES = 0x21, MAX_PHONES = 5,
       TRACK = 0x2bd0, TITLE = 0x53, ARTIST = 0x153, TEXT_BYTES = 0x100 };
enum { BOUNCE = 500, WATCH = 200, REFRESH = 1000 };  // 밀리초
enum { SYSTEM_MODE = 0x9fc34 + 0x128, MODE_MAP = 2, MODE_PHONE = 4, MODE_LAST = 6 };  // 순정 00.061의 uComH_New.exe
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

static const RECT buttons[BUTTONS] = {{470, 16, 604, 68}, {284, 232, 388, 308}, {404, 232, 524, 308}, {540, 232, 644, 308}};
static const RECT folded_place = {650, 8, 790, 56}, open_place = {0, 0, 800, 480};
static STATE state, fresh;
static int folded = 1, pressed = NONE, seen_player = -1;
static HANDLE clock_font, large_font, small_font;
static SYSTEMTIME now;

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

// 순정 시계처럼 시스템 시각(세계시)에 9시간을 더한다.
static void read_clock(void)
{
    unsigned long long ticks;
    GetLocalTime(&now);
    SystemTimeToFileTime(&now, &ticks);
    ticks += 9ull * 3600 * 10000000;
    FileTimeToSystemTime(&ticks, &now);
}

static void refresh(HANDLE window)
{
    const char *before = (const char *)&state, *after = (const char *)&fresh;
    HANDLE target = FindWindowW(L"CEngMode", 0);
    unsigned index = 0;
    int minute = now.minute;
    read_clock();
    if (now.minute != minute) InvalidateRect(window, 0, 0);
    memset(&fresh, 0, sizeof fresh);
    if (!target || !read_state(target, &fresh)) memset(&fresh, 0, sizeof fresh);
    if (!fresh.linked) fresh.playing = 0;
    while (index < sizeof state && before[index] == after[index]) index++;
    if (index == sizeof state) return;  // 바뀐 것이 없으면 다시 그리지 않는다
    if (fresh.linked != state.linked) OutputDebugStringW(fresh.linked ? L"[MEDIA] linked" : L"[MEDIA] not linked");
    state = fresh;
    InvalidateRect(window, 0, 0);
}

// 총괄 앱이 기억하는 화면 모드. 읽지 못하면 0이라 우리 화면이 뜨지 않는다.
static int screen_mode(void)
{
    HANDLE target = FindWindowW(L"UComH", 0), process;
    unsigned id = 0;
    unsigned char modes[2] = {0};
    int ok;
    if (!target) return 0;
    GetWindowThreadProcessId(target, &id);
    process = OpenProcess(0, 0, id);
    if (!process) return 0;
    ok = read_at(process, SYSTEM_MODE, modes, sizeof modes);
    CloseHandle(process);
    return ok && modes[0] >= MODE_MAP && modes[0] <= MODE_LAST && modes[1] >= MODE_MAP && modes[1] <= MODE_LAST ? modes[0] : 0;
}

static void place(HANDLE window);

static void watch(HANDLE window)
{
    static int last_mode, last_shown;
    HANDLE camera = FindWindowW(0, L"IDC_SHOT_HMIREARVIEW");
    int mode = screen_mode(), shown = mode == MODE_PHONE && !(camera && IsWindowVisible(camera));
    if (mode == MODE_PHONE && last_mode != MODE_PHONE) {
        folded = 0;
        place(window);
    }
    last_mode = mode;
    if (shown == last_shown) return;
    last_shown = shown;
    ShowWindow(window, shown ? SW_SHOWNA : SW_HIDE);
    OutputDebugStringW(shown ? L"[MEDIA] show\r\n" : L"[MEDIA] hide\r\n");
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
        RECT left = {x - 18, y - 22, x - 6, y + 22}, right = {x + 6, y - 22, x + 18, y + 22};
        FillRect(dc, &left, brush);
        FillRect(dc, &right, brush);
    } else if (button == PLAY) {
        triangle(dc, x - 16, y, 40, 25);
    } else {
        int side = button == NEXT ? 1 : -1;
        RECT bar = {x + side * 20 - 2, y - 18, x + side * 20 + 3, y + 18};
        triangle(dc, x - side * 20, y, side * 20, 18);
        triangle(dc, x, y, side * 20, 18);
        FillRect(dc, &bar, brush);
    }
    SelectObject(dc, before);
    DeleteObject(brush);
}

// 순정이 앨범 그림을 받지 않아, 곡마다 색이 달라지는 음표 그림을 대신 그린다.
static void cover(HANDLE dc)
{
    static const unsigned colors[] = {COLOR(196, 78, 92), COLOR(214, 128, 54), COLOR(58, 150, 112),
                                      COLOR(52, 124, 190), COLOR(118, 92, 196), COLOR(176, 82, 150)};
    static const RECT area = {40, 84, 264, 308}, stem1 = {126, 150, 135, 232}, stem2 = {182, 140, 191, 222};
    static const RECT head1 = {98, 214, 136, 246}, head2 = {154, 204, 192, 236};
    POINT beam[4] = {{126, 150}, {191, 138}, {191, 160}, {126, 172}};
    unsigned hash = 0, ink = state.linked ? WHITE : DIM;
    const WCHAR *text = state.title;
    HANDLE brush = CreateSolidBrush(ink), before;
    while (*text) hash = hash * 31 + *text++;
    box(dc, &area, state.linked ? colors[hash % 6] : PANEL, 24);
    before = SelectObject(dc, brush);
    FillRect(dc, &stem1, brush);
    FillRect(dc, &stem2, brush);
    Polygon(dc, beam, 4);
    SelectObject(dc, before);
    DeleteObject(brush);
    box(dc, &head1, ink, 32);
    box(dc, &head2, ink, 32);
}

static WCHAR *add_number(WCHAR *text, int value, int two_digits)
{
    if (value > 9 || two_digits) *text++ = (WCHAR)(L'0' + value / 10 % 10);
    *text++ = (WCHAR)(L'0' + value % 10);
    return text;
}

static void clock(HANDLE dc)
{
    static const RECT bar = {0, 336, 800, 480}, time_area = {40, 344, 420, 472}, date_area = {440, 344, 760, 472};
    static const WCHAR days[] = L"일월화수목금토";
    WCHAR time[8] = {0}, date[24] = {0}, *text;
    const WCHAR *part;
    text = add_number(time, now.hour % 12 ? now.hour % 12 : 12, 0);
    *text++ = L':';
    add_number(text, now.minute, 1);
    text = add_number(date, now.month, 0);
    for (part = L"월 "; *part; ) *text++ = *part++;
    text = add_number(text, now.day, 0);
    for (part = L"일 "; *part; ) *text++ = *part++;
    *text++ = days[now.weekday % 7];
    for (part = now.hour < 12 ? L"요일  오전" : L"요일  오후"; *part; ) *text++ = *part++;
    box(dc, &bar, COLOR(20, 26, 36), 0);
    write_text(dc, clock_font, time, time_area, WHITE, DT_LEFT);
    write_text(dc, small_font, date, date_area, SOFT, DT_RIGHT);
}

static void draw(HANDLE dc)
{
    RECT dot = {40, 32, 58, 50}, name = {72, 22, 460, 60}, title = {284, 96, 770, 150}, artist = {284, 156, 770, 194};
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
        box(dc, &buttons[button], pressed == button ? PRESSED : color, 20);
        if (button != FOLD) icon(dc, button, state.linked ? WHITE : DIM);
    }
    write_text(dc, small_font, L"순정 전화", buttons[FOLD], WHITE, DT_CENTER);
    cover(dc);
    clock(dc);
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
    case WM_TIMER:  // 스스로 맨 위로 올라가지 않는다. 후방카메라나 경고를 덮을 수 있다
        if (wparam == WATCH) {
            watch(window);
            return 0;
        }
        release(window);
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
    read_clock();
    clock_font = make_font(96, FW_BOLD);
    large_font = make_font(38, FW_BOLD);
    small_font = make_font(24, FW_BOLD);  // 보통 굵기는 순정 글꼴에서 빈칸이 지나치게 넓다
    kind.procedure = on_message;
    kind.instance = instance;
    kind.name = L"I30MEDIA";
    RegisterClassW(&kind);
    window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"I30MEDIA", L"I30MEDIA", WS_POPUP,
                             folded_place.left, folded_place.top, folded_place.right - folded_place.left,
                             folded_place.bottom - folded_place.top, 0, 0, instance, 0);
    OutputDebugStringW(window ? L"[MEDIA] window ok" : L"[MEDIA] window failed");
    SetTimer(window, REFRESH, REFRESH, 0);
    SetTimer(window, WATCH, WATCH, 0);
    while (GetMessageW(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
