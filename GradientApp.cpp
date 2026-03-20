// =============================================================================
//  GradientApp.cpp
//  WinAPI desktop application - two color pickers drawing a gradient.
//
//  How to use in Visual Studio:
//    1. Create a new project: "Windows Desktop Application" (or "Win32 Project")
//    2. Replace the generated .cpp file content with this file
//    3. Build and run (F5)
//
//  All required libraries are pulled in via #pragma comment(lib, ...) below.
//  No extra linker settings are needed.
// =============================================================================

// ---- Required libraries (linked automatically by the compiler) --------------
//
//  #pragma comment(lib, "...") tells the linker to include a .lib file
//  as if it had been added manually in Project -> Properties -> Linker -> Input.
//  This is a Microsoft-specific extension supported by MSVC and compatible
//  compilers (clang-cl), so it works in every Visual Studio project.

#pragma comment(lib, "user32.lib")   // Core WinAPI: windows, messages, controls
#pragma comment(lib, "gdi32.lib")    // GDI: drawing, brushes, device contexts
#pragma comment(lib, "comdlg32.lib") // Common dialogs: ChooseColor

// ---- System headers ---------------------------------------------------------

#define WIN32_LEAN_AND_MEAN          // Exclude rarely used parts of windows.h
#include <windows.h>                 // Core WinAPI header (user32, gdi32 types)
#include <commdlg.h>                 // CHOOSECOLOR, ChooseColorA

// ---- Control identifiers ----------------------------------------------------
//
//  Every child control (button, edit box, etc.) inside a window needs a unique
//  integer ID so WM_COMMAND can tell which control sent the notification.
//  Values > 100 are chosen to avoid collisions with system-reserved IDs.

#define IDC_BTN_LEFT   101   // "Pick left color" button
#define IDC_BTN_RIGHT  102   // "Pick right color" button

// ---- Layout constants -------------------------------------------------------

constexpr int BTN_W     = 160;                     // Button width  (pixels)
constexpr int BTN_H     = 40;                      // Button height (pixels)
constexpr int MARGIN    = 10;                      // Gap around buttons (pixels)
constexpr int TOOLBAR_H = BTN_H + 2 * MARGIN;     // Total height of bottom bar

// ---- Global application state -----------------------------------------------
//
//  Kept global because both WinMain and WndProc need access to these values.

COLORREF g_colorLeft    = RGB(220,  50,  50);  // Left  gradient color (default: red)
COLORREF g_colorRight   = RGB( 50,  50, 220);  // Right gradient color (default: blue)
COLORREF g_customColors[16] = {};              // ChooseColor: 16 custom color slots
HWND     g_hwndMain     = nullptr;             // Handle to the main window

// ---- Forward declarations ---------------------------------------------------

void    DrawGradient(HDC hdc, const RECT& rc, COLORREF clrLeft, COLORREF clrRight);
bool    PickColor(HWND hwndOwner, COLORREF& colorInOut);
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// =============================================================================
//  WinMain
//  Application entry point for a Windows (non-console) executable.
//
//  Parameters:
//    hInstance  - handle identifying this running instance of the .exe
//    hPrevInst  - always NULL in Win32 (legacy Win16 concept, ignored)
//    lpCmdLine  - command-line arguments as a single ANSI string
//    nCmdShow   - how to display the window (normal, minimized, maximized...)
// =============================================================================
int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE /*hPrevInst*/,
    LPSTR     /*lpCmdLine*/,
    int        nCmdShow)
{
    // -------------------------------------------------------------------------
    //  Step 1 - Register the window class
    //
    //  A window class is a template that describes properties shared by all
    //  windows of the same type: the message handler, icon, cursor, background
    //  color, etc.  It must be registered before any window of that class
    //  can be created.
    //
    //  We use the ANSI variants (WNDCLASSEXA / RegisterClassExA) throughout
    //  to avoid any Unicode / code-page encoding issues.
    // -------------------------------------------------------------------------
    const char* CLASS_NAME = "GradientAppClass";

    WNDCLASSEXA wc   = {};                           // Zero-initialize the struct
    wc.cbSize        = sizeof(wc);                   // Required: struct size
    wc.style         = CS_HREDRAW | CS_VREDRAW;      // Redraw entire window on resize
    wc.lpfnWndProc   = WndProc;                      // Our message handler
    wc.hInstance     = hInstance;                    // Owner of this class
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW); // Default arrow cursor
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); // System gray background
    wc.lpszClassName = CLASS_NAME;                   // Unique name for this class

    if (!RegisterClassExA(&wc))
    {
        MessageBoxA(nullptr, "Window class registration failed!", "Error", MB_ICONERROR);
        return 1;
    }

    // -------------------------------------------------------------------------
    //  Step 2 - Create the main window
    //
    //  CreateWindowExA allocates the window, sends WM_CREATE to WndProc,
    //  and returns a HWND handle.  The window is not yet visible at this point.
    // -------------------------------------------------------------------------
    g_hwndMain = CreateWindowExA(
        0,                          // Extended window style (none extra)
        CLASS_NAME,                 // Class registered above
        "Gradient - Pick Colors",   // Title bar caption (plain ASCII)
        WS_OVERLAPPEDWINDOW,        // Standard window with title, border, menu box
        CW_USEDEFAULT,              // X position: let the system decide
        CW_USEDEFAULT,              // Y position: let the system decide
        800,                        // Initial width  (pixels)
        500,                        // Initial height (pixels)
        nullptr,                    // No parent window (this is the top-level)
        nullptr,                    // No application menu
        hInstance,                  // Owner instance
        nullptr                     // No extra creation data (lpCreateParams)
    );

    if (!g_hwndMain)
    {
        MessageBoxA(nullptr, "Failed to create the main window!", "Error", MB_ICONERROR);
        return 1;
    }

    // Make the window visible and request an initial WM_PAINT
    ShowWindow(g_hwndMain, nCmdShow);
    UpdateWindow(g_hwndMain);

    // -------------------------------------------------------------------------
    //  Step 3 - Message loop
    //
    //  GetMessageA blocks until a message is available, then fills the MSG
    //  struct.  Returns 0 when WM_QUIT is received (i.e. PostQuitMessage was
    //  called), which breaks the loop and ends the application.
    //
    //  TranslateMessage: converts WM_KEYDOWN + WM_KEYUP into WM_CHAR so that
    //  text-input controls work correctly.
    //
    //  DispatchMessageA: routes the message to the window's WndProc.
    // -------------------------------------------------------------------------
    MSG msg = {};
    while (GetMessageA(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    // msg.wParam holds the exit code passed to PostQuitMessage
    return static_cast<int>(msg.wParam);
}

// =============================================================================
//  WndProc - window message procedure
//
//  Every event that concerns our window (mouse clicks, key presses, paint
//  requests, size changes, close button...) arrives here as a message.
//  We handle the ones we care about and forward the rest to DefWindowProcA.
// =============================================================================
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    // -------------------------------------------------------------------------
    //  WM_CREATE
    //  Sent once, synchronously inside CreateWindowExA, before the window
    //  becomes visible.  This is the right place to create child controls.
    //
    //  lParam points to a CREATESTRUCT that carries hInstance and other info
    //  supplied to CreateWindowExA.
    // -------------------------------------------------------------------------
    case WM_CREATE:
    {
        // Retrieve the instance handle from the creation parameters
        HINSTANCE hInst = reinterpret_cast<CREATESTRUCT*>(lParam)->hInstance;

        // ---- Left color button ----------------------------------------------
        //
        //  CreateWindowExA with the pre-defined class name "BUTTON" creates a
        //  standard Win32 push button.
        //
        //  Styles used:
        //    WS_CHILD      - child control; only visible inside its parent
        //    WS_VISIBLE    - shown right away (no need to call ShowWindow)
        //    BS_PUSHBUTTON - standard clickable button appearance
        //
        //  The HMENU parameter doubles as the control ID for child windows.
        //  We cast our integer constant to HMENU as required by the API.
        //
        //  Exact position is set in WM_SIZE (the window size is unknown here).
        CreateWindowExA(
            0,
            "BUTTON",
            "Color: Left",               // Button label (ASCII)
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            MARGIN, 0,                   // Temporary position; corrected in WM_SIZE
            BTN_W, BTN_H,
            hwnd,
            reinterpret_cast<HMENU>(IDC_BTN_LEFT),
            hInst,
            nullptr
        );

        // ---- Right color button ---------------------------------------------
        CreateWindowExA(
            0,
            "BUTTON",
            "Color: Right",              // Button label (ASCII)
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0,                        // Temporary position; corrected in WM_SIZE
            BTN_W, BTN_H,
            hwnd,
            reinterpret_cast<HMENU>(IDC_BTN_RIGHT),
            hInst,
            nullptr
        );

        return 0; // 0 = creation continues normally; -1 would abort it
    }

    // -------------------------------------------------------------------------
    //  WM_SIZE
    //  Sent whenever the window is resized (including the first time it is
    //  displayed).  We reposition the buttons here so they stay anchored to
    //  the bottom-left and bottom-right corners regardless of window size.
    //
    //  lParam encodes the new client area dimensions:
    //    LOWORD(lParam) = new client width
    //    HIWORD(lParam) = new client height
    // -------------------------------------------------------------------------
    case WM_SIZE:
    {
        int clientW = LOWORD(lParam);
        int clientH = HIWORD(lParam);

        // Top edge of the toolbar strip at the bottom of the window
        int barTop = clientH - TOOLBAR_H;

        // Vertical center of buttons within the toolbar
        int btnY = barTop + MARGIN;

        // Reposition left button (anchored to left edge)
        HWND hBtnLeft = GetDlgItem(hwnd, IDC_BTN_LEFT);
        SetWindowPos(
            hBtnLeft, nullptr,
            MARGIN, btnY, BTN_W, BTN_H,
            SWP_NOZORDER  // Keep Z-order unchanged
        );

        // Reposition right button (anchored to right edge)
        HWND hBtnRight = GetDlgItem(hwnd, IDC_BTN_RIGHT);
        SetWindowPos(
            hBtnRight, nullptr,
            clientW - BTN_W - MARGIN, btnY, BTN_W, BTN_H,
            SWP_NOZORDER
        );

        // Invalidate the whole client area so WM_PAINT redraws the gradient
        // at the new size.  TRUE = erase background before painting.
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    }

    // -------------------------------------------------------------------------
    //  WM_COMMAND
    //  Sent when the user interacts with a menu item, accelerator key, or a
    //  child control.  For buttons:
    //    LOWORD(wParam) = control ID (IDC_BTN_LEFT or IDC_BTN_RIGHT)
    //    HIWORD(wParam) = notification code (BN_CLICKED = 0 means button click)
    // -------------------------------------------------------------------------
    case WM_COMMAND:
    {
        WORD ctrlId = LOWORD(wParam);
        WORD notif  = HIWORD(wParam);

        if (notif == BN_CLICKED)
        {
            if (ctrlId == IDC_BTN_LEFT)
            {
                // Open color picker; update g_colorLeft if user clicks OK
                if (PickColor(hwnd, g_colorLeft))
                {
                    // Schedule a full repaint to show the new gradient
                    InvalidateRect(hwnd, nullptr, TRUE);
                }
            }
            else if (ctrlId == IDC_BTN_RIGHT)
            {
                // Open color picker; update g_colorRight if user clicks OK
                if (PickColor(hwnd, g_colorRight))
                {
                    InvalidateRect(hwnd, nullptr, TRUE);
                }
            }
        }
        return 0;
    }

    // -------------------------------------------------------------------------
    //  WM_PAINT
    //  Sent when part (or all) of the client area needs to be redrawn.
    //  All GDI drawing MUST be enclosed between BeginPaint and EndPaint.
    //
    //  BeginPaint  - prepares the DC, fills PAINTSTRUCT, hides the update region
    //  EndPaint    - releases the DC, validates the painted region
    // -------------------------------------------------------------------------
    case WM_PAINT:
    {
        PAINTSTRUCT ps  = {};
        HDC         hdc = BeginPaint(hwnd, &ps);

        // Retrieve current client area dimensions
        RECT clientRect = {};
        GetClientRect(hwnd, &clientRect);

        // ---- 1. Gradient area (everything above the toolbar) ----------------
        RECT gradRect    = clientRect;
        gradRect.bottom -= TOOLBAR_H;   // Stop just above the button bar

        DrawGradient(hdc, gradRect, g_colorLeft, g_colorRight);

        // ---- 2. Toolbar background ------------------------------------------
        //  Fill the bottom strip with the system button-face color (gray).
        //  GetSysColorBrush returns a shared system brush - do NOT delete it.
        RECT barRect = clientRect;
        barRect.top  = clientRect.bottom - TOOLBAR_H;

        FillRect(hdc, &barRect, GetSysColorBrush(COLOR_BTNFACE));

        // ---- 3. Color preview strips ----------------------------------------
        //  Draw a thin colored bar above each button so the user can see the
        //  currently selected color without opening the dialog.

        int stripY = clientRect.bottom - TOOLBAR_H + 2;  // 2px below toolbar top
        int stripH = 5;                                   // Strip height in pixels

        // Left preview strip
        HBRUSH hBrLeft = CreateSolidBrush(g_colorLeft);
        RECT   rcLeft  = { MARGIN, stripY, MARGIN + BTN_W, stripY + stripH };
        FillRect(hdc, &rcLeft, hBrLeft);
        DeleteObject(hBrLeft);  // Every brush created with CreateSolidBrush
                                // MUST be freed with DeleteObject to avoid
                                // leaking GDI handles.

        // Right preview strip
        int    rightX   = clientRect.right - BTN_W - MARGIN;
        HBRUSH hBrRight = CreateSolidBrush(g_colorRight);
        RECT   rcRight  = { rightX, stripY, rightX + BTN_W, stripY + stripH };
        FillRect(hdc, &rcRight, hBrRight);
        DeleteObject(hBrRight);

        EndPaint(hwnd, &ps);
        return 0;
    }

    // -------------------------------------------------------------------------
    //  WM_ERASEBKGND
    //  Sent before WM_PAINT when the background needs to be erased.
    //  By returning 1 we tell Windows "we handled it ourselves", preventing
    //  the default white/gray flash that causes flickering on resize.
    //  (We repaint every pixel in WM_PAINT anyway, so erasing is unnecessary.)
    // -------------------------------------------------------------------------
    case WM_ERASEBKGND:
        return 1;

    // -------------------------------------------------------------------------
    //  WM_DESTROY
    //  Sent when the window has been removed from the screen.
    //  PostQuitMessage puts WM_QUIT into the message queue with the given exit
    //  code, which causes GetMessageA to return 0 and ends the loop in WinMain.
    // -------------------------------------------------------------------------
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    // -------------------------------------------------------------------------
    //  Default: let Windows handle all messages we are not interested in.
    // -------------------------------------------------------------------------
    default:
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

// =============================================================================
//  DrawGradient
//
//  Draws a horizontal linear gradient from clrLeft to clrRight on the given
//  device context (hdc), filling the rectangle rc.
//
//  Algorithm:
//    The rectangle is divided into (width) vertical 1-pixel strips.
//    For each strip at column x we compute a blend factor:
//
//        t = x / (width - 1)        where t in [0.0 , 1.0]
//
//    Each color channel is then interpolated independently:
//
//        R(t) = R_left + t * (R_right - R_left)
//        G(t) = G_left + t * (G_right - G_left)
//        B(t) = B_left + t * (B_right - B_left)
//
//    The strip is painted with CreateSolidBrush / FillRect and the brush is
//    immediately deleted to keep GDI handle usage constant.
//
//  Note on performance:
//    Creating and deleting a brush per pixel is not the fastest approach for
//    very wide windows, but it is the simplest and most readable WinAPI method.
//    An alternative is to use SetPixel or PatBlt with a single reused brush,
//    but that adds complexity without educational benefit here.
// =============================================================================
void DrawGradient(HDC hdc, const RECT& rc, COLORREF clrLeft, COLORREF clrRight)
{
    int width  = rc.right  - rc.left;
    int height = rc.bottom - rc.top;

    if (width <= 0 || height <= 0)
        return;  // Nothing to draw

    // Decompose both endpoint colors into their R, G, B components (0-255 each)
    int rL = GetRValue(clrLeft),  gL = GetGValue(clrLeft),  bL = GetBValue(clrLeft);
    int rR = GetRValue(clrRight), gR = GetGValue(clrRight), bR = GetBValue(clrRight);

    for (int x = 0; x < width; ++x)
    {
        // Blend factor: 0.0 at the left edge, 1.0 at the right edge
        double t = (width > 1) ? static_cast<double>(x) / (width - 1) : 0.0;

        // Linear interpolation for each channel
        int r = static_cast<int>(rL + t * (rR - rL));
        int g = static_cast<int>(gL + t * (gR - gL));
        int b = static_cast<int>(bL + t * (bR - bL));

        // Paint a 1-pixel-wide vertical strip with the computed color
        HBRUSH hBrush = CreateSolidBrush(RGB(r, g, b));

        RECT strip = {
            rc.left + x,      // left  edge of this strip
            rc.top,           // top   edge (same as gradient area top)
            rc.left + x + 1,  // right edge (exactly 1 pixel wide)
            rc.bottom         // bottom edge (same as gradient area bottom)
        };
        FillRect(hdc, &strip, hBrush);

        // Release the brush handle immediately after use.
        // Windows has a limited pool of GDI objects; leaking them slows the
        // entire system and can cause rendering failures in other applications.
        DeleteObject(hBrush);
    }
}

// =============================================================================
//  PickColor
//
//  Wraps the standard ChooseColorA dialog in a convenient interface.
//
//  The system dialog lets the user pick any RGB color visually.
//  Flags used:
//    CC_RGBINIT  - pre-select colorInOut as the starting color
//    CC_FULLOPEN - open with the full RGB/HSL editor visible by default
//    CC_ANYCOLOR - allow selection of colors outside the basic palette
//
//  Parameters:
//    hwndOwner  - parent window; the dialog is centered over it
//    colorInOut - input: initial color; output: chosen color (if OK clicked)
//
//  Returns:
//    true  - user clicked OK; colorInOut holds the new color
//    false - user clicked Cancel or closed the dialog; colorInOut unchanged
// =============================================================================
bool PickColor(HWND hwndOwner, COLORREF& colorInOut)
{
    CHOOSECOLORA cc  = {};           // Zero-initialize
    cc.lStructSize   = sizeof(cc);   // Required: struct size
    cc.hwndOwner     = hwndOwner;
    cc.lpCustColors  = g_customColors; // Persistent array; retains custom colors
                                       // between dialog invocations
    cc.rgbResult     = colorInOut;     // Pre-select the current color
    cc.Flags         = CC_RGBINIT | CC_FULLOPEN | CC_ANYCOLOR;

    if (ChooseColorA(&cc))
    {
        colorInOut = cc.rgbResult;   // Store the user's choice
        return true;
    }

    return false; // Cancelled; colorInOut is unchanged
}

// =============================================================================
//  END OF FILE
//
//  Message flow summary:
//
//   WinMain
//     +-- RegisterClassExA   (defines "GradientAppClass" template)
//     +-- CreateWindowExA    (allocates window, triggers WM_CREATE)
//     +-- ShowWindow         (makes window visible, triggers WM_PAINT)
//     +-- Message loop       (GetMessageA -> TranslateMessage -> DispatchMessageA)
//
//   WndProc
//     WM_CREATE   --> CreateWindowExA x2  (left and right BUTTON controls)
//     WM_SIZE     --> SetWindowPos x2     (reposition buttons to corners)
//                 --> InvalidateRect      (schedule repaint)
//     WM_COMMAND  --> BN_CLICKED          (left or right button clicked)
//                 --> PickColor           (open ChooseColorA dialog)
//                 --> InvalidateRect      (schedule repaint if color changed)
//     WM_PAINT    --> DrawGradient        (fill gradient area)
//                 --> FillRect x3         (toolbar bg + 2 color preview strips)
//     WM_ERASEBKGND --> return 1          (suppress default erase / flicker)
//     WM_DESTROY  --> PostQuitMessage(0)  (signal WinMain to exit)
//
//   DrawGradient  -- per-column linear RGB interpolation via FillRect
//   PickColor     -- thin wrapper around ChooseColorA
// =============================================================================
