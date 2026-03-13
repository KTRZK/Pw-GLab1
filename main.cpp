/*
 * SpinDisc - obracajaca sie tarcza  (WinAPI C++)
 * Kliknij lub nacisnij Space aby zakrecic.
 */

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cmath>
#include <ctime>

 /* ---- stale ---- */
static const double PI = 3.14159265358979323846;
static const int    WIN_W = 420;
static const int    WIN_H = 480;
static const int    CX = WIN_W / 2;       /* srodek tarczy X */
static const int    CY = WIN_H / 2 - 20;  /* srodek tarczy Y */
static const int    R_DISC = 170;             /* promien tarczy  */
static const int    N_SLOTS = 12;              /* liczba segmentow */
static const UINT_PTR TIMER_SPIN = 1;

/* ---- stan animacji ---- */
static double g_angle = 0.0;   /* aktualny kat obrotu (radiany) */
static double g_angle_start = 0.0;
static double g_angle_target = 0.0;
static bool   g_spinning = false;
static int    g_frame = 0;
static int    g_tot_frames = 0;

/* ================================================================== */
/*  Rysowanie                                                          */
/* ================================================================== */

static void DrawDisc(HDC dc)
{
    double slot_angle = 2.0 * PI / N_SLOTS;

    /* -- segmenty tarczy -- */
    for (int i = 0; i < N_SLOTS; i++) {
        double a0 = g_angle + i * slot_angle;
        double a1 = a0 + slot_angle;

        /* naprzemienne kolory segmentow */
        COLORREF col = (i % 2 == 0) ? RGB(60, 100, 180) : RGB(40, 70, 130);
        HBRUSH br = CreateSolidBrush(col);
        HPEN   pn = CreatePen(PS_SOLID, 2, RGB(200, 210, 230));
        HGDIOBJ ob = SelectObject(dc, br);
        HGDIOBJ op = SelectObject(dc, pn);

        /* wielokat przyblizajacy wycinek */
        const int STEPS = 20;
        POINT pts[STEPS + 3];
        pts[0].x = CX;
        pts[0].y = CY;
        for (int s = 0; s <= STEPS; s++) {
            double a = a0 + s * slot_angle / STEPS;
            pts[s + 1].x = (LONG)(CX + R_DISC * cos(a));
            pts[s + 1].y = (LONG)(CY + R_DISC * sin(a));
        }
        Polygon(dc, pts, STEPS + 2);

        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(pn);
        DeleteObject(br);

        /* -- numer segmentu -- */
        double mid = a0 + slot_angle * 0.5;
        int tx = (int)(CX + (R_DISC * 0.65) * cos(mid));
        int ty = (int)(CY + (R_DISC * 0.65) * sin(mid));

        wchar_t buf[4];
        wsprintfW(buf, L"%d", i);

        HFONT fnt = CreateFontW(20, 0, 0, 0, FW_BOLD,
            FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Arial");
        HGDIOBJ of = SelectObject(dc, fnt);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(220, 230, 255));

        SIZE sz;
        GetTextExtentPoint32W(dc, buf, lstrlenW(buf), &sz);
        TextOutW(dc, tx - sz.cx / 2, ty - sz.cy / 2,
            buf, lstrlenW(buf));

        SelectObject(dc, of);
        DeleteObject(fnt);
    }

    /* -- zewnetrzny obramek -- */
    {
        HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH);
        HPEN   pn = CreatePen(PS_SOLID, 4, RGB(150, 170, 210));
        HGDIOBJ ob = SelectObject(dc, nb);
        HGDIOBJ op = SelectObject(dc, pn);
        Ellipse(dc, CX - R_DISC, CY - R_DISC,
            CX + R_DISC, CY + R_DISC);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(pn);
    }

    /* -- srodkowy punkt -- */
    {
        HBRUSH br = CreateSolidBrush(RGB(220, 225, 240));
        HPEN   pn = CreatePen(PS_SOLID, 2, RGB(100, 120, 170));
        HGDIOBJ ob = SelectObject(dc, br);
        HGDIOBJ op = SelectObject(dc, pn);
        Ellipse(dc, CX - 10, CY - 10, CX + 10, CY + 10);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(pn);
        DeleteObject(br);
    }

    /* -- wskaznik (trojkat na gorze) -- */
    {
        POINT tri[3];
        tri[0].x = CX;       tri[0].y = CY - R_DISC - 8;
        tri[1].x = CX - 10;  tri[1].y = CY - R_DISC - 24;
        tri[2].x = CX + 10;  tri[2].y = CY - R_DISC - 24;
        HBRUSH br = CreateSolidBrush(RGB(220, 80, 60));
        HPEN   pn = CreatePen(PS_SOLID, 1, RGB(160, 40, 20));
        HGDIOBJ ob = SelectObject(dc, br);
        HGDIOBJ op = SelectObject(dc, pn);
        Polygon(dc, tri, 3);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(pn);
        DeleteObject(br);
    }
}

static void PaintWindow(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rc;
    GetClientRect(hwnd, &rc);

    /* podwojne buforowanie - brak migotania */
    HDC     mdc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);

    /* tlo */
    HBRUSH bgbr = CreateSolidBrush(RGB(25, 30, 45));
    FillRect(mdc, &rc, bgbr);
    DeleteObject(bgbr);

    DrawDisc(mdc);

    /* podpowiedz */
    if (!g_spinning) {
        HFONT fnt = CreateFontW(15, 0, 0, 0, FW_NORMAL,
            FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        HGDIOBJ of = SelectObject(mdc, fnt);
        SetBkMode(mdc, TRANSPARENT);
        SetTextColor(mdc, RGB(90, 100, 130));
        RECT tr;
        tr.left = 0; tr.top = rc.bottom - 36;
        tr.right = rc.right; tr.bottom = rc.bottom - 12;
        DrawTextW(mdc, L"Click or press Space to spin",
            -1, &tr, DT_CENTER | DT_SINGLELINE);
        SelectObject(mdc, of);
        DeleteObject(fnt);
    }

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mdc, 0, 0, SRCCOPY);

    SelectObject(mdc, old);
    DeleteObject(bmp);
    DeleteDC(mdc);

    EndPaint(hwnd, &ps);
}

/* ================================================================== */
/*  Logika obrotu                                                      */
/* ================================================================== */

static double ease_out(double t)
{
    double u = 1.0 - t;
    return 1.0 - u * u * u * u;
}

static void StartSpin(HWND hwnd)
{
    if (g_spinning) return;

    srand((unsigned)(time(nullptr) ^ GetTickCount()));

    /* losowy kat docelowy + kilka pelnych obrotow */
    int extra_turns = 3 + rand() % 4;
    double random_offset = (rand() % 1000) / 1000.0 * 2.0 * PI;
    g_angle_start = g_angle;
    g_angle_target = g_angle + extra_turns * 2.0 * PI + random_offset;

    g_frame = 0;
    g_tot_frames = 120 + rand() % 80;   /* ~2-3 sekundy przy 60fps */
    g_spinning = true;

    SetTimer(hwnd, TIMER_SPIN, 1000 / 60, nullptr);
}

/* ================================================================== */
/*  Procedura okna                                                     */
/* ================================================================== */

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg,
    WPARAM wp, LPARAM lp)
{
    switch (msg) {

    case WM_PAINT:
        PaintWindow(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_LBUTTONDOWN:
        StartSpin(hwnd);
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_SPACE)
            StartSpin(hwnd);
        return 0;

    case WM_TIMER:
        if (wp == TIMER_SPIN && g_spinning) {
            g_frame++;
            double t = (double)g_frame / g_tot_frames;
            if (t >= 1.0) {
                t = 1.0;
                g_spinning = false;
                KillTimer(hwnd, TIMER_SPIN);
            }
            g_angle = g_angle_start +
                (g_angle_target - g_angle_start) * ease_out(t);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ================================================================== */
/*  WinMain                                                            */
/* ================================================================== */

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE,
    LPWSTR, int nShow)
{
    /* rejestracja klasy okna */
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(25, 30, 45));
    wc.lpszClassName = L"SpinDiscWnd";
    RegisterClassExW(&wc);

    /* rozmiar okna uwzgledniajacy ramke */
    DWORD style = WS_OVERLAPPED | WS_CAPTION |
        WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr;
    wr.left = 0; wr.top = 0;
    wr.right = WIN_W; wr.bottom = WIN_H;
    AdjustWindowRectEx(&wr, style, FALSE, 0);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;

    HWND hwnd = CreateWindowExW(0, L"SpinDiscWnd", L"SpinDisc",
        style,
        sx, sy,
        wr.right - wr.left,
        wr.bottom - wr.top,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    MSG m;
    ZeroMemory(&m, sizeof(m));
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    return (int)m.wParam;
}