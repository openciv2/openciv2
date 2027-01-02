/*
 * The start screen of the desktop versions (docs/EXTRAS.md, "The start
 * screen"): before the game, HD Graphics or Classic Graphics, each starting
 * the game so, kept in CIV.INI ([OpenCiv2] Graphics=) for the next time,
 * when Enter starts the one chosen last.  Classic Graphics where the game
 * folder lacks the original's pictures asks for the player's copy first
 * (plat_add_original: the set-up's); without one, this screen again.  The
 * browser's page has its own (src/web/main.js: showStart), with the same
 * texts; Android none: only HD graphics there (docs/ANDROID.md).  On a plain
 * ground, none of the HD art: the player may not want it.
 *
 * Shown where the program asks for it (CIV2_START_SCREEN: port_main.c), but
 * not where the start is decided already: --graphics=hd or =classic, --hd,
 * --new, --load= and the like, a bot, a replay, CIV2_CLASSIC, Settings'
 * Restart now.  (--graphics=classic without the original's pictures: the
 * copy asked for at once; none given, this screen.)  In a replay
 * with CIV2_TEST_START_SCREEN=1 (harness/extras/x-start-screen.txt):
 * nothing is written.
 */
#include "plat.h"
#include "hd.h"

#define PANEL_W 440
#define BUTTON_H 58
#define GAP 10
#define HEAD_H 54

/* Colours: the game's own dialogs'. */
#define C_DESK RGB(59, 50, 36)
#define C_FACE RGB(191, 191, 191)
#define C_LIGHT RGB(223, 223, 223)
#define C_WHITE RGB(245, 245, 245)
#define C_SHADE RGB(123, 123, 123)
#define C_DARK RGB(67, 67, 67)
#define C_TEXT RGB(16, 16, 16)
#define C_DIM RGB(72, 72, 72)

enum { S_HD, S_CLASSIC, S_QUIT, S_COUNT };

static struct {
    HWND wnd;
    HFONT title, button, note;
    int at, pressed, chosen;            /* the button Enter takes; held down (-1); taken (-1) */
    int bare;                           /* the ground alone (--graphics=classic's questions over it) */
} S;

static int on(const char *name)
{
    const char *v = getenv(name);
    return v && *v && *v != '0';
}

static int given(const char *name)
{
    const char *v = getenv(name);
    return v && *v;
}

/* --graphics=classic (setup.c, main.c), the original's pictures missing */
static int classic_to_find(void)
{
    const char *v = getenv("CIV2_GRAPHICS_ARG");
    return v && !strcasecmp(v, "classic") && plat_hd_forced;
}

int start_screen_wanted(void)
{
    if (plat_replay)
        return on("CIV2_TEST_START_SCREEN");
    return on("CIV2_START_SCREEN") && !on("CIV2_RESTARTED") &&
           ((!given("CIV2_HD_ARG") && !given("CIV2_HD")) || classic_to_find()) &&
           !given("CIV2_START") && !given("CIV2_BOT") && !given("CIV2_CLASSIC") && !given("CIV2_TEST_QUIT_AT_MENU") &&
           !plat_fast;
}

static HFONT font(const char *face, int px, int bold)
{
    LOGFONTA lf;
    memset(&lf, 0, sizeof lf);
    lf.lfHeight = -px;
    lf.lfWeight = bold ? 700 : 400;
    snprintf(lf.lfFaceName, sizeof lf.lfFaceName, "%s", face);
    return CreateFontIndirectA(&lf);
}

static void fill(HDC hdc, int x, int y, int w, int h, COLORREF c)
{
    RECT r;
    HBRUSH b = CreateSolidBrush(c);
    SetRect(&r, x, y, x + w, y + h);
    FillRect(hdc, &r, b);
    DeleteObject(b);
}

/* A frame as the game's: two pixels, raised (light above) or sunken. */
static void bevel(HDC hdc, const RECT *r, int raised)
{
    COLORREF a1 = raised ? C_WHITE : C_DARK, a2 = raised ? C_LIGHT : C_SHADE;
    COLORREF b1 = raised ? C_DARK : C_WHITE, b2 = raised ? C_SHADE : C_LIGHT;
    int w = r->right - r->left, h = r->bottom - r->top;
    fill(hdc, r->left, r->top, w, 1, a1);
    fill(hdc, r->left, r->top, 1, h, a1);
    fill(hdc, r->left + 1, r->top + 1, w - 2, 1, a2);
    fill(hdc, r->left + 1, r->top + 1, 1, h - 2, a2);
    fill(hdc, r->left, r->bottom - 1, w, 1, b1);
    fill(hdc, r->right - 1, r->top, 1, h, b1);
    fill(hdc, r->left + 1, r->bottom - 2, w - 2, 1, b2);
    fill(hdc, r->right - 2, r->top + 1, 1, h - 2, b2);
}

static void text(HDC hdc, HFONT f, const char *s, RECT r, COLORREF c, UINT flags)
{
    SelectObject(hdc, f);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, c);
    DrawTextA(hdc, s, -1, &r, flags | DT_NOPREFIX);
}

static int panel_h(void)
{
    return HEAD_H + 2 * (BUTTON_H + GAP) + 34 + GAP;
}

static RECT button_rect(int i)
{
    RECT r;
    int x = (screen_w - PANEL_W) / 2, y = (screen_h - panel_h()) / 2 + HEAD_H;
    if (i == S_QUIT)
        SetRect(&r, x + PANEL_W / 2 - 60, y + 2 * (BUTTON_H + GAP), x + PANEL_W / 2 + 60, y + 2 * (BUTTON_H + GAP) + 28);
    else
        SetRect(&r, x + 16, y + i * (BUTTON_H + GAP), x + PANEL_W - 16, y + i * (BUTTON_H + GAP) + BUTTON_H);
    return r;
}

static void paint(HDC hdc)
{
    static const char *const names[S_COUNT] = {"web.hd", "web.classic", "setup.quit"};
    static const char *const notes[S_COUNT] = {"web.hd_note", "web.classic_note", NULL};
    RECT r, t;
    int i, x = (screen_w - PANEL_W) / 2, y = (screen_h - panel_h()) / 2;
    fill(hdc, 0, 0, screen_w, screen_h, C_DESK);
    if (S.bare)
        return;
    SetRect(&r, x, y, x + PANEL_W, y + panel_h());
    fill(hdc, x, y, PANEL_W, panel_h(), C_FACE);
    bevel(hdc, &r, 1);
    SetRect(&t, x + 1, y + 7, x + PANEL_W + 1, y + HEAD_H - 5);
    text(hdc, S.title, "OpenCiv2", t, C_WHITE, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    OffsetRect(&t, -1, -1);
    text(hdc, S.title, "OpenCiv2", t, C_DARK, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    for (i = 0; i < S_COUNT; i++) {
        int down = S.pressed == i;
        r = button_rect(i);
        if (i == S.at)                  /* (Enter's) */
            fill(hdc, r.left - 2, r.top - 2, r.right - r.left + 4, r.bottom - r.top + 4, RGB(0, 0, 0));
        fill(hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, C_FACE);
        bevel(hdc, &r, !down);
        if (down)
            OffsetRect(&r, 1, 1);
        t = r;
        if (notes[i]) {
            t.top += 7;
            t.bottom = t.top + 26;
            text(hdc, S.button, extras_text(names[i]), t, C_TEXT, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
            t.top = t.bottom;
            t.bottom = r.bottom - 4;
            text(hdc, S.note, extras_text(notes[i]), t, C_DIM, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        } else
            text(hdc, S.note, extras_text(names[i]), t, C_TEXT, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    }
}

static int hit(LPARAM lp)
{
    POINT p;
    int i;
    p.x = (short)LOWORD(lp);
    p.y = (short)HIWORD(lp);
    for (i = 0; i < S_COUNT; i++) {
        RECT r = button_rect(i);
        if (PtInRect(&r, p))
            return i;
    }
    return -1;
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(h, &ps);
        paint(hdc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if ((S.pressed = hit(lp)) >= 0) {
            S.at = S.pressed;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (S.pressed >= 0) {
            if (hit(lp) == S.pressed)
                S.chosen = S.pressed;
            S.pressed = -1;
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_RETURN: case VK_SPACE:
            S.chosen = S.at;
            break;
        case VK_ESCAPE:
            S.chosen = S_QUIT;
            break;
        case VK_UP: case VK_LEFT:
            S.at = (S.at + S_COUNT - 1) % S_COUNT;
            break;
        case VK_DOWN: case VK_RIGHT:
            S.at = (S.at + 1) % S_COUNT;
            break;
        case VK_TAB:
            S.at = (S.at + (GetKeyState(VK_SHIFT) < 0 ? S_COUNT - 1 : 1)) % S_COUNT;
            break;
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_CLOSE:
        S.chosen = S_QUIT;
        return 0;
    }
    return DefWindowProcA(h, m, wp, lp);
}

/* Until a button is taken. */
static int ask(void)
{
    MSG msg;
    int w = screen_w, h = screen_h;
    S.chosen = S.pressed = -1;
    InvalidateRect(S.wnd, NULL, FALSE);
    while (S.chosen < 0) {
        if (!GetMessageA(&msg, 0, 0, 0))
            return S_QUIT;              /* (the program closed) */
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
        if (w != screen_w || h != screen_h) {   /* (the desktop follows the program's window) */
            w = screen_w;
            h = screen_h;
            MoveWindow(S.wnd, 0, 0, w, h, TRUE);
        }
    }
    return S.chosen;
}

/* (after gdi_init, wnd_init and resources_init; the planes are this
   screen's own until hd_init) */
int start_screen_run(int scale)
{
    static int registered;
    char value[32] = "";
    int was, now = -1, flag = !plat_replay && classic_to_find();
    if (!registered) {
        WNDCLASSA wc;
        memset(&wc, 0, sizeof wc);
        wc.lpfnWndProc = proc;
        wc.lpszClassName = "OpenCiv2Start";
        wc.hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW);
        RegisterClassA(&wc);
        registered = 1;
    }
    memset(&S, 0, sizeof S);
    hd_start_init(scale);
    if (!plat_replay)
        plat_profile_string("CIV.INI", "OpenCiv2", "Graphics", value, sizeof value);
    was = plat_graphics_hd(value);
    S.bare = flag;
    S.at = was || plat_hd_forced ? S_HD : S_CLASSIC;
    S.title = font("Times New Roman", 32, 1);
    S.button = font("Times New Roman", 22, 1);
    S.note = font("Times New Roman", 16, 0);
    S.wnd = CreateWindowExA(0, "OpenCiv2Start", "OpenCiv2", WS_POPUP, 0, 0, screen_w, screen_h, 0, 0, 0, NULL);
    ShowWindow(S.wnd, SW_SHOW);
    SetFocus(S.wnd);
    UpdateWindow(S.wnd);
    plat_log(flag ? "start screen: --graphics=classic, the original's files asked for\n" : "start screen: shown\n");
    while (now < 0) {
        int c = flag ? S_CLASSIC : ask();
        if (c == S_HD)
            now = 1;
        else if (c == S_QUIT)
            break;
        else if (!plat_hd_forced)
            now = 0;
        else if (plat_add_original() > 0) {
            plat_hd_forced = 0;
            now = 0;
        } else if (flag) {              /* (not given: the choice here, as without the flag) */
            flag = S.bare = 0;
            unsetenv("CIV2_HD_ARG");
            unsetenv("CIV2_GRAPHICS_ARG");
            plat_log("start screen: shown\n");
        }
    }
    if (now >= 0 && now != was && !flag && !plat_replay)
        WritePrivateProfileStringA("OpenCiv2", "Graphics", now ? "HD" : "Classic", "CIV.INI");
    plat_log("start screen: %s\n", now < 0 ? "quit" : now ? "HD graphics" : "Classic graphics");
    DestroyWindow(S.wnd);
    DeleteObject(S.title);
    DeleteObject(S.button);
    DeleteObject(S.note);
    return now;
}
