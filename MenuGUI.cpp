// MenuGUI.cpp - Graphical main menu built with the plain Win32 API.
// No extra libraries or linker settings are needed: user32 is linked by default and
// gdi32.dll is loaded at run time (MinGW's default link line does not include -lgdi32).
#include "MenuGUI.h"

#ifndef _WIN32
// ---------------------------------------------------------------------------
// Non-Windows builds: no GUI, the program falls back to the text menu.
// ---------------------------------------------------------------------------
namespace MenuGUI {
    bool available()    { return false; }
    int  showMainMenu() { return 0; }
}

#else
// ---------------------------------------------------------------------------
// Windows implementation
// ---------------------------------------------------------------------------
#include <windows.h>

#ifndef ODS_NOFOCUSRECT
#define ODS_NOFOCUSRECT 0x0200
#endif
#ifndef IDC_HAND
#define IDC_HAND MAKEINTRESOURCEA(32649)
#endif

namespace {

// ---- gdi32 functions, loaded at run time so no extra linker option is needed ----
struct Gdi {
    decltype(&::CreateFontA)            CreateFontA;
    decltype(&::GetDeviceCaps)          GetDeviceCaps;
    decltype(&::CreateSolidBrush)       CreateSolidBrush;
    decltype(&::CreatePen)              CreatePen;
    decltype(&::DeleteObject)           DeleteObject;
    decltype(&::SelectObject)           SelectObject;
    decltype(&::GetStockObject)         GetStockObject;
    decltype(&::CreateCompatibleDC)     CreateCompatibleDC;
    decltype(&::CreateCompatibleBitmap) CreateCompatibleBitmap;
    decltype(&::DeleteDC)               DeleteDC;
    decltype(&::BitBlt)                 BitBlt;
    decltype(&::SetBkMode)              SetBkMode;
    decltype(&::SetTextColor)           SetTextColor;
    decltype(&::RoundRect)              RoundRect;
    decltype(&::GetTextMetricsA)        GetTextMetricsA;
};
Gdi G;

bool loadGdi() {
    static int state = 0;                          // 0 = not tried, 1 = ok, -1 = failed
    if (state != 0) return state > 0;
    HMODULE m = LoadLibraryA("gdi32.dll");
    bool ok = (m != 0);
#define LOAD_GDI(fn) if (ok) { G.fn = (decltype(G.fn))(void*)GetProcAddress(m, #fn); ok = (G.fn != 0); }
    LOAD_GDI(CreateFontA)  LOAD_GDI(GetDeviceCaps)  LOAD_GDI(CreateSolidBrush)  LOAD_GDI(CreatePen)
    LOAD_GDI(DeleteObject) LOAD_GDI(SelectObject)   LOAD_GDI(GetStockObject)    LOAD_GDI(CreateCompatibleDC)
    LOAD_GDI(CreateCompatibleBitmap) LOAD_GDI(DeleteDC) LOAD_GDI(BitBlt)        LOAD_GDI(SetBkMode)
    LOAD_GDI(SetTextColor) LOAD_GDI(RoundRect)      LOAD_GDI(GetTextMetricsA)
#undef LOAD_GDI
    state = ok ? 1 : -1;
    return ok;
}

enum Category { CAT_PRODUCT = 0, CAT_STOCK = 1, CAT_REPORT = 2, CAT_EXIT = 3 };

struct Item {
    int         choice;     // same number as the old text menu (0 = Save and Exit)
    const char* label;
    const char* hint;
    Category    cat;
};

// Creation order = Tab order. The last entry is the Save and Exit button.
const Item kItems[] = {
    {  1, "Add Product",         "Register a new product",            CAT_PRODUCT },
    {  2, "Update Product",      "Edit name, price, level or stock", CAT_PRODUCT },
    {  3, "Delete Product",      "Remove a product from the list",    CAT_PRODUCT },
    {  4, "Search Product",      "Find by ID or by name",             CAT_PRODUCT },
    {  5, "Display / Sort",      "View list, sort by ID, name, qty", CAT_PRODUCT },
    {  6, "Stock-In",            "Add received stock",                CAT_STOCK   },
    {  7, "Stock-Out",           "Remove issued stock",               CAT_STOCK   },
    {  8, "Inventory Report",    "Stock levels and total value",      CAT_REPORT  },
    {  9, "Low-Stock Report",    "Products at or below reorder level", CAT_REPORT },
    { 10, "Transaction History", "All products or a single product",  CAT_REPORT  },
    {  0, "Save and Exit",       "",                                  CAT_EXIT    }
};
const int kItemCount = sizeof(kItems) / sizeof(kItems[0]);

const int ID_BASE = 100;                         // control id = ID_BASE + choice

const COLORREF COL_BG     = RGB(243, 244, 246);
const COLORREF COL_HEADER = RGB(30, 58, 95);
const COLORREF COL_TEXT   = RGB(55, 65, 81);
const COLORREF COL_MUTED  = RGB(107, 114, 128);

struct Layout {
    int  W, H, hdrH;
    int  colX[2];
    int  secY[3];       // section heading positions
    int  secW, secH;
    int  noteY, noteH;
    RECT btn[11];       // indexed by choice number
};

// ---- state of the one menu window ----
Layout  L;
double  g_scale    = 1.0;
int     g_dpi      = 96;
int     g_choice   = -1;
HWND    g_hwnd     = 0;
HWND    g_hover    = 0;
WNDPROC g_oldBtn   = 0;
bool    g_havePos  = false;
int     g_posX     = 0, g_posY = 0;
HFONT   g_fTitle = 0, g_fSub = 0, g_fSection = 0, g_fLabel = 0, g_fHint = 0, g_fNote = 0;

int px(int n) { return (int)(n * g_scale + 0.5); }

HFONT makeFont(int pt, bool bold) {
    return G.CreateFontA(-MulDiv(pt, g_dpi, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                       FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS,
                       "Segoe UI");
}

void initDpi() {
    static bool done = false;
    if (!done) {
        done = true;
        typedef BOOL (WINAPI *DpiFn)(void);
        HMODULE u = GetModuleHandleA("user32.dll");
        DpiFn fn = u ? (DpiFn)(void*)GetProcAddress(u, "SetProcessDPIAware") : 0;
        if (fn) fn();                            // crisp text on high-DPI screens
    }
    HDC dc = GetDC(0);
    g_dpi  = dc ? G.GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(0, dc);
    if (g_dpi < 96) g_dpi = 96;
    g_scale = g_dpi / 96.0;
}

void colorsFor(Category c, COLORREF& base, COLORREF& hover, COLORREF& press) {
    switch (c) {
        case CAT_PRODUCT: base = RGB(37, 99, 235);  hover = RGB(59, 130, 246); press = RGB(29, 78, 216); break;
        case CAT_STOCK:   base = RGB(22, 163, 74);  hover = RGB(34, 197, 94);  press = RGB(21, 128, 61); break;
        case CAT_REPORT:  base = RGB(124, 58, 237); hover = RGB(139, 92, 246); press = RGB(109, 40, 217); break;
        default:          base = RGB(220, 38, 38);  hover = RGB(239, 68, 68);  press = RGB(185, 28, 28); break;
    }
}

const Item* itemForId(int id) {
    for (int i = 0; i < kItemCount; ++i)
        if (ID_BASE + kItems[i].choice == id) return &kItems[i];
    return 0;
}

void computeLayout() {
    const int M = px(24), COLW = px(250), GUT = px(20), SEC = px(30);
    const int BH = px(50), GAP = px(10), TOP = px(20), EXITH = px(52);
    L.hdrH = px(96);
    L.secW = COLW; L.secH = SEC;
    L.colX[0] = M;
    L.colX[1] = M + COLW + GUT;
    L.W = 2 * M + 2 * COLW + GUT;

    int y0   = L.hdrH + TOP;
    int colH = SEC + 5 * (BH + GAP) + GAP + SEC - GAP;     // right column height
    int LBH  = (colH - SEC - 4 * GAP) / 5;                 // left buttons stretch to match

    // left column: product management (choices 1-5)
    L.secY[0] = y0;
    for (int i = 0; i < 5; ++i) {
        RECT& r = L.btn[1 + i];
        r.left = L.colX[0]; r.right = r.left + COLW;
        r.top  = y0 + SEC + i * (LBH + GAP); r.bottom = r.top + LBH;
    }
    // right column: stock transactions (6-7), then reports (8-10)
    L.secY[1] = y0;
    for (int i = 0; i < 2; ++i) {
        RECT& r = L.btn[6 + i];
        r.left = L.colX[1]; r.right = r.left + COLW;
        r.top  = y0 + SEC + i * (BH + GAP); r.bottom = r.top + BH;
    }
    L.secY[2] = y0 + SEC + 2 * (BH + GAP) + GAP;
    for (int i = 0; i < 3; ++i) {
        RECT& r = L.btn[8 + i];
        r.left = L.colX[1]; r.right = r.left + COLW;
        r.top  = L.secY[2] + SEC + i * (BH + GAP); r.bottom = r.top + BH;
    }
    // Save and Exit (full width) + note
    int exitTop = y0 + colH + px(20);
    L.btn[0].left = M; L.btn[0].right = L.W - M;
    L.btn[0].top  = exitTop; L.btn[0].bottom = exitTop + EXITH;
    L.noteY = L.btn[0].bottom + px(10);
    L.noteH = px(22);
    L.H     = L.noteY + L.noteH + px(14);
}

void fillRect(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = G.CreateSolidBrush(c);
    FillRect(dc, &r, b);
    G.DeleteObject(b);
}

// Brings a window to the foreground even when another process currently owns it.
void bringToFront(HWND h) {
    if (!h) return;
    HWND  fg       = GetForegroundWindow();
    DWORD fgThread = fg ? GetWindowThreadProcessId(fg, 0) : 0;
    DWORD me       = GetCurrentThreadId();
    bool  attached = (fgThread != 0 && fgThread != me) && AttachThreadInput(me, fgThread, TRUE);
    SetForegroundWindow(h);
    BringWindowToTop(h);
    if (attached) AttachThreadInput(me, fgThread, FALSE);
}

void focusConsole() {
    HWND c = GetConsoleWindow();
    if (!c) return;
    HWND root = GetAncestor(c, GA_ROOTOWNER);      // Windows Terminal hosts the console
    if (root) c = root;
    if (IsIconic(c)) ShowWindow(c, SW_RESTORE);
    bringToFront(c);
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------
void paintWindow(HWND h) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);

    HDC     mem = G.CreateCompatibleDC(hdc);
    HBITMAP bmp = G.CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = G.SelectObject(mem, bmp);

    fillRect(mem, rc, COL_BG);
    RECT hdr = { 0, 0, rc.right, L.hdrH };
    fillRect(mem, hdr, COL_HEADER);
    G.SetBkMode(mem, TRANSPARENT);

    // title block
    RECT t = { px(24), px(16), rc.right - px(24), px(54) };
    G.SelectObject(mem, g_fTitle);
    G.SetTextColor(mem, RGB(255, 255, 255));
    DrawTextA(mem, "Inventory and Stock Management System", -1, &t,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    RECT s = { px(24), px(54), rc.right - px(24), px(82) };
    G.SelectObject(mem, g_fSub);
    G.SetTextColor(mem, RGB(191, 208, 232));
    DrawTextA(mem, "Choose an option to get started", -1, &s,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    // section headings
    static const char* names[3]  = { "PRODUCT MANAGEMENT", "STOCK TRANSACTIONS", "REPORTS" };
    static const Category cats[3] = { CAT_PRODUCT, CAT_STOCK, CAT_REPORT };
    int xs[3] = { L.colX[0], L.colX[1], L.colX[1] };
    G.SelectObject(mem, g_fSection);
    G.SetTextColor(mem, COL_TEXT);
    for (int i = 0; i < 3; ++i) {
        COLORREF base, hov, prs;
        colorsFor(cats[i], base, hov, prs);
        RECT bar = { xs[i], L.secY[i] + px(6), xs[i] + px(4), L.secY[i] + L.secH - px(6) };
        fillRect(mem, bar, base);
        RECT tx = { xs[i] + px(12), L.secY[i], xs[i] + L.secW, L.secY[i] + L.secH };
        DrawTextA(mem, names[i], -1, &tx, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    }

    // footer note
    RECT n = { 0, L.noteY, rc.right, L.noteY + L.noteH };
    G.SelectObject(mem, g_fNote);
    G.SetTextColor(mem, COL_MUTED);
    DrawTextA(mem, "Actions run in the console window. Data is saved when you choose Save and Exit.",
              -1, &n, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

    G.BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    G.SelectObject(mem, old);
    G.DeleteObject(bmp);
    G.DeleteDC(mem);
    EndPaint(h, &ps);
}

void drawButton(const DRAWITEMSTRUCT* d) {
    const Item* it = itemForId((int)d->CtlID);
    if (!it) return;

    COLORREF base, hov, prs;
    colorsFor(it->cat, base, hov, prs);
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool hover   = (d->hwndItem == g_hover);
    bool focus   = (d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT);
    COLORREF fill = pressed ? prs : (hover ? hov : base);

    HDC  dc = d->hDC;
    RECT rc = d->rcItem;
    fillRect(dc, rc, COL_BG);                      // square corners behind the rounded shape

    HBRUSH br = G.CreateSolidBrush(fill);
    HPEN   pn = G.CreatePen(PS_SOLID, 1, fill);
    HGDIOBJ ob = G.SelectObject(dc, br);
    HGDIOBJ op = G.SelectObject(dc, pn);
    G.RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, px(14), px(14));
    G.SelectObject(dc, ob);
    G.SelectObject(dc, op);
    G.DeleteObject(br);
    G.DeleteObject(pn);

    if (focus) {                                   // keyboard focus outline
        HPEN fp = G.CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HGDIOBJ o1 = G.SelectObject(dc, fp);
        HGDIOBJ o2 = G.SelectObject(dc, G.GetStockObject(NULL_BRUSH));
        G.RoundRect(dc, rc.left + px(4), rc.top + px(4), rc.right - px(4), rc.bottom - px(4), px(10), px(10));
        G.SelectObject(dc, o1);
        G.SelectObject(dc, o2);
        G.DeleteObject(fp);
    }

    G.SetBkMode(dc, TRANSPARENT);
    int  off     = pressed ? 1 : 0;
    bool hasHint = it->hint[0] != '\0';
    UINT hAlign  = hasHint ? DT_LEFT : DT_CENTER;
    int  pad     = px(16);

    TEXTMETRICA tm1, tm2;
    G.SelectObject(dc, g_fLabel); G.GetTextMetricsA(dc, &tm1);
    G.SelectObject(dc, g_fHint);  G.GetTextMetricsA(dc, &tm2);
    int total = hasHint ? tm1.tmHeight + tm2.tmHeight + px(1) : tm1.tmHeight;
    int y     = rc.top + ((rc.bottom - rc.top) - total) / 2 + off;

    G.SelectObject(dc, g_fLabel);
    G.SetTextColor(dc, RGB(255, 255, 255));
    RECT lr = { rc.left + pad + off, y, rc.right - pad + off, y + tm1.tmHeight };
    DrawTextA(dc, it->label, -1, &lr, hAlign | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

    if (hasHint) {
        G.SelectObject(dc, g_fHint);
        G.SetTextColor(dc, RGB(226, 234, 255));
        RECT hr = { rc.left + pad + off, y + tm1.tmHeight + px(1), rc.right - pad + off, y + total };
        DrawTextA(dc, it->hint, -1, &hr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
}

// ---------------------------------------------------------------------------
// Buttons: hover highlight + hand cursor (subclass of the standard BUTTON class)
// ---------------------------------------------------------------------------
LRESULT CALLBACK ButtonProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_MOUSEMOVE:
            if (g_hover != h) {
                HWND prev = g_hover;
                g_hover = h;
                if (prev) InvalidateRect(prev, 0, FALSE);
                InvalidateRect(h, 0, FALSE);
                TRACKMOUSEEVENT te;
                te.cbSize = sizeof(te); te.dwFlags = TME_LEAVE; te.hwndTrack = h; te.dwHoverTime = 0;
                TrackMouseEvent(&te);
            }
            break;
        case WM_MOUSELEAVE:
            if (g_hover == h) { g_hover = 0; InvalidateRect(h, 0, FALSE); }
            break;
        case WM_SETCURSOR:
            SetCursor(LoadCursorA(0, IDC_HAND));
            return TRUE;
    }
    return CallWindowProcA(g_oldBtn, h, m, w, l);
}

void createButtons(HWND parent) {
    HINSTANCE inst = GetModuleHandleA(0);
    for (int i = 0; i < kItemCount; ++i) {
        const RECT& r = L.btn[kItems[i].choice];
        HWND b = CreateWindowExA(0, "BUTTON", kItems[i].label,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                 r.left, r.top, r.right - r.left, r.bottom - r.top,
                                 parent, (HMENU)(INT_PTR)(ID_BASE + kItems[i].choice), inst, 0);
        if (!b) continue;
        WNDPROC prev = (WNDPROC)SetWindowLongPtrA(b, GWLP_WNDPROC, (LONG_PTR)ButtonProc);
        if (!g_oldBtn) g_oldBtn = prev;
    }
}

LRESULT CALLBACK MenuProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_CREATE:
            createButtons(h);
            return 0;
        case WM_ERASEBKGND:
            return 1;                               // everything is painted in WM_PAINT
        case WM_PAINT:
            paintWindow(h);
            return 0;
        case WM_DRAWITEM:
            drawButton((const DRAWITEMSTRUCT*)l);
            return TRUE;
        case WM_COMMAND:
            if (HIWORD(w) == BN_CLICKED) {
                int id = LOWORD(w);
                if (id >= ID_BASE && id <= ID_BASE + 10) g_choice = id - ID_BASE;
            }
            return 0;
        case WM_CLOSE:
            g_choice = 0;                           // X button = Save and Exit
            return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

} // anonymous namespace

namespace MenuGUI {

bool available() { return loadGdi(); }   // false -> text menu is used

int showMainMenu() {
    if (!loadGdi()) return 0;
    initDpi();
    computeLayout();

    static bool registered = false;
    HINSTANCE inst = GetModuleHandleA(0);
    if (!registered) {
        WNDCLASSEXA wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.lpfnWndProc   = MenuProc;
        wc.hInstance     = inst;
        wc.hCursor       = LoadCursorA(0, IDC_ARROW);
        wc.hIcon         = LoadIconA(0, IDI_APPLICATION);
        wc.hIconSm       = LoadIconA(0, IDI_APPLICATION);
        wc.lpszClassName = "InventoryMenuWindow";
        if (!RegisterClassExA(&wc)) return 0;
        registered = true;
    }

    g_fTitle   = makeFont(17, true);
    g_fSub     = makeFont(10, false);
    g_fSection = makeFont(9,  true);
    g_fLabel   = makeFont(12, true);
    g_fHint    = makeFont(9,  false);
    g_fNote    = makeFont(9,  false);

    // window size = client size + frame
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT  wr    = { 0, 0, L.W, L.H };
    AdjustWindowRect(&wr, style, FALSE);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;

    if (!g_havePos) {                               // first time: centre on the work area
        RECT wa;
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
        g_posX = wa.left + ((wa.right - wa.left) - ww) / 2;
        g_posY = wa.top  + ((wa.bottom - wa.top) - wh) / 2;
    }

    g_choice = -1;
    g_hover  = 0;
    g_hwnd   = CreateWindowExA(0, "InventoryMenuWindow", "Inventory and Stock Management System",
                               style, g_posX, g_posY, ww, wh, 0, 0, inst, 0);
    if (!g_hwnd) return 0;

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    bringToFront(g_hwnd);

    MSG msg;
    while (g_choice < 0) {
        if (GetMessageA(&msg, 0, 0, 0) <= 0) { g_choice = 0; break; }

        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {   // Enter presses the focused button
            HWND f = GetFocus();
            if (f && GetParent(f) == g_hwnd) {
                int id = GetDlgCtrlID(f);
                if (id >= ID_BASE && id <= ID_BASE + 10) { g_choice = id - ID_BASE; continue; }
            }
        }
        if (!IsDialogMessageA(g_hwnd, &msg)) {       // Tab / arrow-key navigation
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }

    int result = g_choice;
    RECT cur;
    if (GetWindowRect(g_hwnd, &cur)) { g_posX = cur.left; g_posY = cur.top; g_havePos = true; }

    focusConsole();                                 // hand the keyboard to the console for the action
    DestroyWindow(g_hwnd);
    g_hwnd = 0;
    g_hover = 0;

    HFONT fonts[6] = { g_fTitle, g_fSub, g_fSection, g_fLabel, g_fHint, g_fNote };
    for (int i = 0; i < 6; ++i) if (fonts[i]) G.DeleteObject(fonts[i]);
    g_fTitle = g_fSub = g_fSection = g_fLabel = g_fHint = g_fNote = 0;
    return result;
}

} // namespace MenuGUI

#endif // _WIN32
