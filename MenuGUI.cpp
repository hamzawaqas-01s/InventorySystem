// MenuGUI.cpp - Complete graphical interface built with the plain Win32 API.
//
// No extra libraries or linker settings are needed: user32 is linked by default, while
// gdi32.dll and comctl32.dll are loaded at run time (MinGW's default link line does not
// include -lgdi32 / -lcomctl32).
//
// Layout: a coloured sidebar (the main menu) on the left, and on the right a form for the
// selected option with a table underneath that shows the products / results / report.
// All business rules stay in Inventory, ProductList and TransactionLog.
#include "MenuGUI.h"

#ifndef _WIN32
// ---------------------------------------------------------------------------
// Non-Windows builds: no GUI, the program falls back to the text menu.
// ---------------------------------------------------------------------------
namespace MenuGUI {
    bool available() { return false; }
    void run(Inventory&, const std::string&) {}
}

#else
// ---------------------------------------------------------------------------
// Windows implementation
// ---------------------------------------------------------------------------
#include <windows.h>
#include <commctrl.h>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "Inventory.h"
#include "InputUtils.h"

#ifndef ODS_NOFOCUSRECT
#define ODS_NOFOCUSRECT 0x0200
#endif
#ifndef IDC_HAND
#define IDC_HAND MAKEINTRESOURCEA(32649)
#endif

namespace {

// ---------------------------------------------------------------------------
// gdi32 functions, loaded at run time so no extra linker option is needed
// ---------------------------------------------------------------------------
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
    decltype(&::SetBkColor)             SetBkColor;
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
    LOAD_GDI(SetBkColor)   LOAD_GDI(SetTextColor)   LOAD_GDI(RoundRect)         LOAD_GDI(GetTextMetricsA)
#undef LOAD_GDI
    state = ok ? 1 : -1;
    return ok;
}

// comctl32 is only needed for the table (ListView) control.
bool loadCommonControls() {
    static int state = 0;
    if (state != 0) return state > 0;
    HMODULE m = LoadLibraryA("comctl32.dll");
    typedef BOOL (WINAPI *InitFn)(const INITCOMMONCONTROLSEX*);
    InitFn fn = m ? (InitFn)(void*)GetProcAddress(m, "InitCommonControlsEx") : 0;
    bool ok = false;
    if (fn) {
        INITCOMMONCONTROLSEX ic;
        ic.dwSize = sizeof(ic);
        ic.dwICC  = ICC_LISTVIEW_CLASSES;
        ok = (fn(&ic) != 0);
    }
    state = ok ? 1 : -1;
    return ok;
}

// ---------------------------------------------------------------------------
// Look and feel
// ---------------------------------------------------------------------------
enum Category { CAT_PRODUCT = 0, CAT_STOCK = 1, CAT_REPORT = 2, CAT_EXIT = 3, CAT_GRAY = 4 };

const COLORREF COL_BG      = RGB(243, 244, 246);
const COLORREF COL_SIDEBAR = RGB(30, 58, 95);
const COLORREF COL_SIDE_HV = RGB(48, 84, 130);
const COLORREF COL_TEXT    = RGB(55, 65, 81);
const COLORREF COL_TITLE   = RGB(17, 24, 39);
const COLORREF COL_MUTED   = RGB(107, 114, 128);
const COLORREF COL_SIDE_MU = RGB(148, 170, 200);
const COLORREF COL_OK      = RGB(21, 128, 61);
const COLORREF COL_ERR     = RGB(185, 28, 28);
const COLORREF COL_INFO    = RGB(55, 65, 81);
const COLORREF COL_LABEL   = RGB(30, 64, 175);

void colorsFor(Category c, COLORREF& base, COLORREF& hover, COLORREF& press) {
    switch (c) {
        case CAT_PRODUCT: base = RGB(37, 99, 235);  hover = RGB(59, 130, 246); press = RGB(29, 78, 216); break;
        case CAT_STOCK:   base = RGB(22, 163, 74);  hover = RGB(34, 197, 94);  press = RGB(21, 128, 61); break;
        case CAT_REPORT:  base = RGB(124, 58, 237); hover = RGB(139, 92, 246); press = RGB(109, 40, 217); break;
        case CAT_GRAY:    base = RGB(107, 114, 128); hover = RGB(129, 136, 150); press = RGB(75, 85, 99); break;
        default:          base = RGB(220, 38, 38);  hover = RGB(239, 68, 68);  press = RGB(185, 28, 28); break;
    }
}

// ---------------------------------------------------------------------------
// Menu items (same numbers as the old text menu; 0 = Save and Exit)
// ---------------------------------------------------------------------------
struct Nav {
    int         choice;
    const char* label;
    Category    cat;
    const char* title;
    const char* subtitle;
};

// Creation order = Tab order. The last entry is the Save and Exit button.
const Nav kNav[] = {
    {  1, "Add Product",         CAT_PRODUCT, "Add Product",         "Register a new product in the inventory." },
    {  2, "Update Product",      CAT_PRODUCT, "Update Product",      "Type a product ID (or click a row below), choose what to change and enter the new value." },
    {  3, "Delete Product",      CAT_PRODUCT, "Delete Product",      "Type a product ID (or click a row below) to remove that product." },
    {  4, "Search Product",      CAT_PRODUCT, "Search Product",      "Find products by ID (linear or binary search) or by name." },
    {  5, "Display / Sort",      CAT_PRODUCT, "Display / Sort Products", "View all products, optionally sorted by ID, name or quantity." },
    {  6, "Stock-In",            CAT_STOCK,   "Stock-In",            "Type a product ID (or click a row below) and enter the units received." },
    {  7, "Stock-Out",           CAT_STOCK,   "Stock-Out",           "Type a product ID (or click a row below) and enter the units issued." },
    {  8, "Inventory Report",    CAT_REPORT,  "Inventory Report",    "Stock level, value and status of every product." },
    {  9, "Low-Stock Report",    CAT_REPORT,  "Low-Stock Report",    "Products at or below their reorder level." },
    { 10, "Transaction History", CAT_REPORT,  "Transaction History", "Every stock movement, or the movements of one product." },
    {  0, "Save and Exit",       CAT_EXIT,    "",                    "" }
};
const int kNavCount = sizeof(kNav) / sizeof(kNav[0]);

const Nav* navFor(int choice) {
    for (int i = 0; i < kNavCount; ++i) if (kNav[i].choice == choice) return &kNav[i];
    return 0;
}

// ---------------------------------------------------------------------------
// Control ids
// ---------------------------------------------------------------------------
enum {
    ID_NAV     = 100,              // nav button id = ID_NAV + choice (100..110)
    ID_F1      = 201,              // form fields (edits / combo boxes)
    ID_F2, ID_F3, ID_F4, ID_F5,
    ID_ACT1    = 300,              // primary action button
    ID_ACT2    = 301,              // secondary action button (Clear)
    ID_STATUS  = 310,
    ID_INFO    = 311,
    ID_TABLE   = 320,
    ID_SUMMARY = 321
};

const int BASE_W = 1020, BASE_H = 660, SIDE_W = 230;     // design size at 100% scale

// ---------------------------------------------------------------------------
// State of the one application window
// ---------------------------------------------------------------------------
Inventory* g_inv      = 0;
HWND       g_hwnd     = 0;
HWND       g_hover    = 0;
WNDPROC    g_oldBtn   = 0;
bool       g_quit     = false;
int        g_page     = 0;
double     g_scale    = 1.0;
int        g_dpi      = 96;       // used for font sizes (already includes the fit factor)
int        g_cx = 0, g_cw = 0;    // content area left edge / width (pixels)
int        g_clientH  = 0;
RECT       g_navRect[11];
int        g_capY[3];
HWND       g_nav[11];
std::vector<HWND> g_ctrls;        // controls of the current page
HWND       g_hStatus = 0, g_hInfo = 0, g_hTable = 0, g_hSummary = 0, g_hNewLbl = 0;
int        g_statusKind = 2;      // 0 = ok (green), 1 = error (red), 2 = information
HBRUSH     g_bgBrush = 0;
HFONT      g_fUi = 0, g_fUiB = 0, g_fTitle = 0, g_fSub = 0, g_fSection = 0, g_fNav = 0,
           g_fBrand = 0, g_fBtn = 0;

typedef std::vector<std::string> Row;
typedef std::vector<Row>         Rows;

int S(int n) { return (int)(n * g_scale + 0.5); }

HFONT makeFont(int pt, bool bold) {
    return G.CreateFontA(-MulDiv(pt, g_dpi, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                         FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS,
                         "Segoe UI");
}

const DWORD WIN_STYLE = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;

void computeScale() {
    static bool dpiSet = false;
    if (!dpiSet) {
        dpiSet = true;
        typedef BOOL (WINAPI *DpiFn)(void);
        HMODULE u = GetModuleHandleA("user32.dll");
        DpiFn fn = u ? (DpiFn)(void*)GetProcAddress(u, "SetProcessDPIAware") : 0;
        if (fn) fn();                                // crisp text on high-DPI screens
    }
    HDC dc  = GetDC(0);
    int dpi = dc ? G.GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(0, dc);
    if (dpi < 96) dpi = 96;
    double s = dpi / 96.0;

    // never let the window be bigger than the screen's work area
    RECT wa; SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    RECT fr = { 0, 0, 0, 0 };
    AdjustWindowRect(&fr, WIN_STYLE, FALSE);
    double sw = ((wa.right - wa.left) - (fr.right - fr.left) - 8) / (double)BASE_W;
    double sh = ((wa.bottom - wa.top) - (fr.bottom - fr.top) - 8) / (double)BASE_H;
    if (s > sw) s = sw;
    if (s > sh) s = sh;
    if (s < 0.6) s = 0.6;
    g_scale = s;
    g_dpi   = (int)(96 * s + 0.5);
}

void computeLayout() {
    g_cx      = S(SIDE_W + 28);
    g_cw      = S(BASE_W - SIDE_W - 56);
    g_clientH = S(BASE_H);

    int bx = S(12), bw = S(SIDE_W - 24), bh = S(38), step = S(42);
    int y = S(92);
    g_capY[0] = y;  y += S(22);
    for (int c = 1; c <= 5; ++c)  { RECT r = { bx, y, bx + bw, y + bh }; g_navRect[c] = r; y += step; }
    y += S(8);
    g_capY[1] = y;  y += S(22);
    for (int c = 6; c <= 7; ++c)  { RECT r = { bx, y, bx + bw, y + bh }; g_navRect[c] = r; y += step; }
    y += S(8);
    g_capY[2] = y;  y += S(22);
    for (int c = 8; c <= 10; ++c) { RECT r = { bx, y, bx + bw, y + bh }; g_navRect[c] = r; y += step; }
    int ey = g_clientH - S(60);
    RECT er = { bx, ey, bx + bw, ey + S(44) };
    g_navRect[0] = er;
}

void fillRect(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = G.CreateSolidBrush(c);
    FillRect(dc, &r, b);
    G.DeleteObject(b);
}

void drawText(HDC dc, HFONT f, COLORREF col, const char* text, int l, int t, int r, int b, UINT fmt) {
    RECT rc = { l, t, r, b };
    G.SelectObject(dc, f);
    G.SetTextColor(dc, col);
    DrawTextA(dc, text, -1, &rc, fmt | DT_NOPREFIX);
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

// ---------------------------------------------------------------------------
// Small helpers: status line, text fields, number parsing
// ---------------------------------------------------------------------------
void setStatus(int kind, const std::string& msg) {
    g_statusKind = kind;
    if (g_hStatus) {
        SetWindowTextA(g_hStatus, msg.c_str());
        InvalidateRect(g_hStatus, 0, TRUE);
    }
}
void statusOk  (const std::string& m) { setStatus(0, m); }
void statusFail(const std::string& m) { setStatus(1, m); }
void statusInfo(const std::string& m) { setStatus(2, m); }

void setSummary(const std::string& s) { if (g_hSummary) SetWindowTextA(g_hSummary, s.c_str()); }

std::string getText(int id) {
    char buf[512];
    buf[0] = '\0';
    GetDlgItemTextA(g_hwnd, id, buf, (int)sizeof(buf));
    return InputUtils::trim(buf);
}
void setText(int id, const char* s) { SetDlgItemTextA(g_hwnd, id, s); }
int  comboIndex(int id) { return (int)SendDlgItemMessageA(g_hwnd, id, CB_GETCURSEL, 0, 0); }
void focusField(int id) { HWND h = GetDlgItem(g_hwnd, id); if (h) SetFocus(h); }

bool getInt(int id, const char* label, long long& v, std::string& msg) {
    std::string s = getText(id);
    if (s.empty()) { msg = std::string(label) + " is required."; return false; }
    if (!InputUtils::parseInteger(s, v)) { msg = std::string(label) + " must be a whole number (digits only)."; return false; }
    return true;
}
bool getDouble(int id, const char* label, double& v, std::string& msg) {
    std::string s = getText(id);
    if (s.empty()) { msg = std::string(label) + " is required."; return false; }
    if (!InputUtils::parseDouble(s, v)) { msg = std::string(label) + " must be a number such as 12.50."; return false; }
    return true;
}

std::string fmt2(double v) {
    std::ostringstream o;
    o << std::fixed << std::setprecision(2) << v;
    return o.str();
}
std::string numStr(long long v) { std::ostringstream o; o << v; return o.str(); }

const char* statusOf(const Product& p) {
    if (p.isOutOfStock()) return "OUT OF STOCK";
    if (p.isLowStock())   return "LOW STOCK";
    return "In stock";
}
int rowCode(const Product& p) { return p.isOutOfStock() ? 2 : (p.isLowStock() ? 1 : 0); }

// ---------------------------------------------------------------------------
// Table (ListView)
// ---------------------------------------------------------------------------
struct Col { const char* title; int width; bool right; };
enum TableKind { TK_PRODUCTS, TK_REPORT, TK_HISTORY };

HWND createTable(int x, int y, int w, int h, TableKind kind) {
    if (!loadCommonControls()) return 0;
    HWND t = CreateWindowExA(WS_EX_CLIENTEDGE, "SysListView32", "",
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                             x, y, w, h, g_hwnd, (HMENU)(INT_PTR)ID_TABLE, GetModuleHandleA(0), 0);
    if (!t) return 0;
    g_ctrls.push_back(t);
    SendMessageA(t, WM_SETFONT, (WPARAM)g_fUi, TRUE);
    SendMessageA(t, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

    std::vector<Col> cols;
    if (kind == TK_PRODUCTS) {
        Col c[] = { {"ID", 70, false}, {"Name", 230, false}, {"Qty", 80, true},
                    {"Unit Price", 100, true}, {"Reorder", 80, true}, {"Status", 120, false} };
        cols.assign(c, c + 6);
    } else if (kind == TK_REPORT) {
        Col c[] = { {"ID", 70, false}, {"Name", 210, false}, {"Qty", 70, true},
                    {"Unit Price", 100, true}, {"Stock Value", 110, true}, {"Status", 120, false} };
        cols.assign(c, c + 6);
    } else {
        Col c[] = { {"Txn ID", 60, false}, {"Date / Time", 150, false}, {"Prod ID", 65, false},
                    {"Product Name", 180, false}, {"Type", 90, false}, {"Change", 70, true}, {"Balance", 75, true} };
        cols.assign(c, c + 7);
    }
    for (size_t i = 0; i < cols.size(); ++i) {
        LVCOLUMNA lc;
        ZeroMemory(&lc, sizeof(lc));
        lc.mask    = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
        lc.fmt     = cols[i].right ? LVCFMT_RIGHT : LVCFMT_LEFT;
        lc.cx      = S(cols[i].width);
        lc.pszText = (LPSTR)cols[i].title;
        lc.iSubItem = (int)i;
        SendMessageA(t, LVM_INSERTCOLUMNA, (WPARAM)i, (LPARAM)&lc);
    }
    return t;
}

void tableFill(const Rows& rows, const std::vector<int>& codes) {
    if (!g_hTable) return;
    SendMessageA(g_hTable, WM_SETREDRAW, FALSE, 0);
    SendMessageA(g_hTable, LVM_DELETEALLITEMS, 0, 0);
    for (size_t i = 0; i < rows.size(); ++i) {
        LVITEMA it;
        ZeroMemory(&it, sizeof(it));
        it.mask     = LVIF_TEXT | LVIF_PARAM;
        it.iItem    = (int)i;
        it.iSubItem = 0;
        it.pszText  = (LPSTR)rows[i][0].c_str();
        it.lParam   = (i < codes.size()) ? codes[i] : 0;
        SendMessageA(g_hTable, LVM_INSERTITEMA, 0, (LPARAM)&it);
        for (size_t j = 1; j < rows[i].size(); ++j) {
            LVITEMA sub;
            ZeroMemory(&sub, sizeof(sub));
            sub.iSubItem = (int)j;
            sub.pszText  = (LPSTR)rows[i][j].c_str();
            SendMessageA(g_hTable, LVM_SETITEMTEXTA, (WPARAM)i, (LPARAM)&sub);
        }
    }
    SendMessageA(g_hTable, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hTable, 0, TRUE);
}

void tableClear() {
    Rows r; std::vector<int> c;
    tableFill(r, c);
}

// A product table (also used for search results and the low-stock report).
void showProducts(const std::vector<const Product*>& items) {
    Rows rows; std::vector<int> codes;
    for (size_t i = 0; i < items.size(); ++i) {
        const Product& p = *items[i];
        Row r;
        r.push_back(numStr(p.id));
        r.push_back(p.name);
        r.push_back(numStr(p.quantity));
        r.push_back(fmt2(p.price));
        r.push_back(numStr(p.reorderLevel));
        r.push_back(statusOf(p));
        rows.push_back(r);
        codes.push_back(rowCode(p));
    }
    tableFill(rows, codes);
    setSummary(numStr((long long)items.size()) + " product(s) listed.");
}

void showAllProducts() {
    if (g_inv->products().empty()) {
        tableClear();
        setSummary("The inventory is empty. Add a product to get started.");
        return;
    }
    showProducts(g_inv->products().toVector());
}

void showInventoryReport() {
    if (g_inv->products().empty()) {
        tableClear();
        setSummary("");
        statusInfo("The inventory is empty. No report to generate.");
        return;
    }
    Rows rows; std::vector<int> codes;
    int lowCount = 0, outCount = 0;
    long long units = 0;
    double totalValue = 0.0;
    for (const ProductNode* n = g_inv->products().head(); n; n = n->next) {
        const Product& p = n->data;
        double value = p.quantity * p.price;
        Row r;
        r.push_back(numStr(p.id));
        r.push_back(p.name);
        r.push_back(numStr(p.quantity));
        r.push_back(fmt2(p.price));
        r.push_back(fmt2(value));
        r.push_back(statusOf(p));
        rows.push_back(r);
        codes.push_back(rowCode(p));
        units += p.quantity;
        totalValue += value;
        if (p.isOutOfStock()) ++outCount;
        if (p.isLowStock())   ++lowCount;
    }
    tableFill(rows, codes);
    std::ostringstream o;
    o << "Total products        : " << g_inv->products().size() << "\r\n"
      << "Total units in stock  : " << units << "\r\n"
      << "Total inventory value : " << fmt2(totalValue) << "\r\n"
      << "Low-stock products    : " << lowCount << " (of which out of stock: " << outCount << ")";
    setSummary(o.str());
}

void showLowStock() {
    std::vector<const Product*> low;
    for (const ProductNode* n = g_inv->products().head(); n; n = n->next)
        if (n->data.isLowStock()) low.push_back(&n->data);
    if (low.empty()) {
        tableClear();
        setSummary("");
        statusOk("No low-stock products found. All items are sufficiently stocked.");
        return;
    }
    showProducts(low);
    statusInfo("These products are at or below their reorder level (quantity <= reorder level).");
}

void showHistory(int productId) {      // productId 0 = all
    Rows rows; std::vector<int> codes;
    for (const TxnNode* n = g_inv->transactions().head(); n; n = n->next) {
        const Transaction& t = n->data;
        if (productId > 0 && t.productId != productId) continue;
        char buf[32];
        time_t ts = t.timestamp;
        struct tm tmv;
#if defined(_MSC_VER)
        localtime_s(&tmv, &ts);
#else
        tmv = *std::localtime(&ts);
#endif
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
        Row r;
        r.push_back(numStr(t.txnId));
        r.push_back(buf);
        r.push_back(numStr(t.productId));
        r.push_back(t.productName);
        r.push_back(txnTypeToString(t.type));
        r.push_back((t.change > 0 ? "+" : "") + numStr(t.change));
        r.push_back(numStr(t.balanceAfter));
        rows.push_back(r);
        codes.push_back(0);
    }
    tableFill(rows, codes);
    if (rows.empty()) setSummary("No transactions recorded.");
    else              setSummary(numStr((long long)rows.size()) + " transaction(s) listed.");
}

// ---------------------------------------------------------------------------
// Creating the controls of a page
// ---------------------------------------------------------------------------
HWND mk(const char* cls, const char* text, DWORD style, DWORD ex,
        int x, int y, int w, int h, int id, HFONT f) {
    HWND c = CreateWindowExA(ex, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                             g_hwnd, (HMENU)(INT_PTR)id, GetModuleHandleA(0), 0);
    if (c) {
        SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
        g_ctrls.push_back(c);
    }
    return c;
}

HWND addLabel(const char* text, int x, int y, int w) {
    return mk("STATIC", text, SS_LEFT | SS_NOPREFIX, 0, x, y + S(4), w, S(22), 0, g_fUi);
}
HWND addEdit(int id, int x, int y, int w, int maxChars) {
    HWND e = mk("EDIT", "", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, x, y, w, S(26), id, g_fUi);
    if (e) SendMessageA(e, EM_SETLIMITTEXT, (WPARAM)maxChars, 0);
    return e;
}
HWND addCombo(int id, int x, int y, int w, const char* const* items, int count) {
    HWND c = mk("COMBOBOX", "", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, 0, x, y, w, S(220), id, g_fUi);
    if (c) {
        for (int i = 0; i < count; ++i) SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)items[i]);
        SendMessageA(c, CB_SETCURSEL, 0, 0);
    }
    return c;
}

LRESULT CALLBACK ButtonProc(HWND h, UINT m, WPARAM w, LPARAM l);

HWND addButton(int id, const char* text, int x, int y, int w, Category cat) {
    HWND b = mk("BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, 0, x, y, w, S(32), id, g_fBtn);
    if (b) {
        SetWindowLongPtrA(b, GWLP_USERDATA, (LONG_PTR)cat);
        SetWindowLongPtrA(b, GWLP_WNDPROC, (LONG_PTR)ButtonProc);
    }
    return b;
}

// Status line + table + summary below the form. 'formBottom' is where the form ends.
void layoutBelow(int formBottom, int summaryH, TableKind kind) {
    int y = formBottom + S(6);
    g_hStatus = mk("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, g_cx, y, g_cw, S(40), ID_STATUS, g_fUiB);
    int tableTop    = y + S(46);
    int tableBottom = g_clientH - S(24) - summaryH - S(6);
    g_hTable   = createTable(g_cx, tableTop, g_cw, tableBottom - tableTop, kind);
    g_hSummary = mk("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, g_cx, tableBottom + S(6), g_cw, summaryH, ID_SUMMARY, g_fUi);
}

void clearPage() {
    g_hover = 0;
    for (size_t i = 0; i < g_ctrls.size(); ++i) DestroyWindow(g_ctrls[i]);
    g_ctrls.clear();
    g_hStatus = g_hInfo = g_hTable = g_hSummary = g_hNewLbl = 0;
}

void refreshInfo();                    // product line next to the ID field

void buildPage() {
    const int X = g_cx, rowH = S(38);
    int y = S(92);
    int focus = ID_F1;
    TableKind kind = TK_PRODUCTS;
    int summaryH = S(26);

    switch (g_page) {
    case 1: {   // Add
        int e1 = X + S(120), l2 = X + S(380), e2 = X + S(505);
        addLabel("Product ID",    X, y,              S(115)); addEdit(ID_F1, e1, y,              S(200), 12);
        addLabel("Product name",  X, y + rowH,       S(115)); addEdit(ID_F2, e1, y + rowH,       S(200), 60);
        addLabel("Quantity",      X, y + 2 * rowH,   S(115)); addEdit(ID_F3, e1, y + 2 * rowH,   S(200), 12);
        addLabel("Unit price",    l2, y,             S(120)); addEdit(ID_F4, e2, y,              S(200), 16);
        addLabel("Reorder level", l2, y + rowH,      S(120)); addEdit(ID_F5, e2, y + rowH,       S(200), 12);
        addButton(ID_ACT1, "Add Product", e2,           y + 2 * rowH - S(3), S(120), CAT_PRODUCT);
        addButton(ID_ACT2, "Clear",       e2 + S(130),  y + 2 * rowH - S(3), S(70),  CAT_GRAY);
        y += 3 * rowH;
        break; }
    case 2: {   // Update
        static const char* const fields[] = { "Name", "Price", "Reorder level", "Quantity (stock correction)" };
        addLabel("Product ID", X, y, S(115)); addEdit(ID_F1, X + S(120), y, S(120), 12);
        g_hInfo = mk("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, X + S(255), y + S(4), g_cw - S(255), S(22), ID_INFO, g_fUiB);
        addLabel("Field to update", X, y + rowH, S(115)); addCombo(ID_F2, X + S(120), y + rowH, S(260), fields, 4);
        g_hNewLbl = addLabel("New name", X, y + 2 * rowH, S(115));
        addEdit(ID_F3, X + S(120), y + 2 * rowH, S(260), 60);
        addButton(ID_ACT1, "Update Product", X + S(395), y + 2 * rowH - S(3), S(150), CAT_PRODUCT);
        y += 3 * rowH;
        break; }
    case 3: {   // Delete
        addLabel("Product ID", X, y, S(115)); addEdit(ID_F1, X + S(120), y, S(120), 12);
        g_hInfo = mk("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, X + S(255), y + S(4), g_cw - S(255), S(22), ID_INFO, g_fUiB);
        addButton(ID_ACT1, "Delete Product", X + S(120), y + rowH - S(3), S(150), CAT_EXIT);
        y += 2 * rowH;
        break; }
    case 4: {   // Search
        static const char* const methods[] = { "By ID - Linear search", "By ID - Binary search",
                                               "By name (partial, case-insensitive)" };
        addLabel("Search method", X, y, S(115)); addCombo(ID_F1, X + S(120), y, S(300), methods, 3);
        addLabel("Search value",  X, y + rowH, S(115)); addEdit(ID_F2, X + S(120), y + rowH, S(300), 60);
        addButton(ID_ACT1, "Search", X + S(435), y + rowH - S(3), S(110), CAT_PRODUCT);
        y += 2 * rowH;
        break; }
    case 5: {   // Display / Sort
        static const char* const sorts[]  = { "Current order", "Product ID", "Name", "Quantity" };
        static const char* const orders[] = { "Ascending", "Descending" };
        addLabel("Sort by", X, y, S(60));  addCombo(ID_F1, X + S(65), y, S(170), sorts, 4);
        addLabel("Order", X + S(255), y, S(50)); addCombo(ID_F2, X + S(310), y, S(150), orders, 2);
        addButton(ID_ACT1, "Show", X + S(475), y - S(3), S(100), CAT_PRODUCT);
        y += rowH;
        break; }
    case 6: case 7: {   // Stock-in / Stock-out
        addLabel("Product ID", X, y, S(115)); addEdit(ID_F1, X + S(120), y, S(120), 12);
        g_hInfo = mk("STATIC", "", SS_LEFT | SS_NOPREFIX, 0, X + S(255), y + S(4), g_cw - S(255), S(22), ID_INFO, g_fUiB);
        addLabel(g_page == 6 ? "Quantity to add" : "Quantity to remove", X, y + rowH, S(115));
        addEdit(ID_F2, X + S(120), y + rowH, S(120), 12);
        addButton(ID_ACT1, g_page == 6 ? "Stock In" : "Stock Out", X + S(255), y + rowH - S(3), S(140), CAT_STOCK);
        y += 2 * rowH;
        break; }
    case 8:     // Inventory report
        kind = TK_REPORT; summaryH = S(88); focus = 0;
        break;
    case 9:     // Low-stock report
        focus = 0;
        break;
    case 10: {  // Transaction history
        static const char* const modes[] = { "All transactions", "One product" };
        kind = TK_HISTORY;
        addLabel("Show", X, y, S(45)); addCombo(ID_F1, X + S(50), y, S(190), modes, 2);
        addLabel("Product ID", X + S(260), y, S(90));
        HWND e = addEdit(ID_F2, X + S(355), y, S(110), 12);
        if (e) EnableWindow(e, FALSE);
        addButton(ID_ACT1, "Show", X + S(480), y - S(3), S(100), CAT_REPORT);
        y += rowH;
        break; }
    }

    layoutBelow(y, summaryH, kind);
    if (focus) focusField(focus);
}

// Fills the table for a freshly opened page.
void loadPage() {
    switch (g_page) {
        case 1: case 2: case 3: case 5: case 6: case 7: showAllProducts(); break;
        case 4:  tableClear(); setSummary(""); break;
        case 8:  showInventoryReport(); break;
        case 9:  showLowStock(); break;
        case 10: showHistory(0); break;
    }
}

void switchPage(int page) {
    g_page = page;
    clearPage();
    buildPage();
    loadPage();
    for (int c = 0; c <= 10; ++c) if (g_nav[c]) InvalidateRect(g_nav[c], 0, FALSE);
    InvalidateRect(g_hwnd, 0, FALSE);
}

// ---------------------------------------------------------------------------
// Actions (same rules and messages as the console handlers)
// ---------------------------------------------------------------------------
void refreshInfo() {
    if (!g_hInfo) return;
    std::string s = getText(ID_F1), out;
    long long id;
    if (s.empty())                              out = "";
    else if (!InputUtils::parseInteger(s, id))  out = "Enter a whole number.";
    else {
        const Product* p = g_inv->findProduct(id);
        if (!p) out = "No product with this ID.";
        else    out = p->name + "   |   Qty: " + numStr(p->quantity) + "   |   Price: " + fmt2(p->price)
                    + "   |   Reorder: " + numStr(p->reorderLevel);
    }
    SetWindowTextA(g_hInfo, out.c_str());
}

std::string notFound(long long id) { return "Product with ID " + numStr(id) + " was not found."; }

void actAdd() {
    long long id, qty, reorder; double price; std::string name, msg;
    if (!getInt(ID_F1, "Product ID", id, msg))      { statusFail(msg); focusField(ID_F1); return; }
    if (!g_inv->checkNewId(id, msg))                { statusFail(msg); focusField(ID_F1); return; }
    name = getText(ID_F2);
    if (!Inventory::checkName(name, msg))           { statusFail(msg); focusField(ID_F2); return; }
    if (!getInt(ID_F3, "Quantity", qty, msg))       { statusFail(msg); focusField(ID_F3); return; }
    if (!Inventory::checkQuantity(qty, msg))        { statusFail(msg); focusField(ID_F3); return; }
    if (!getDouble(ID_F4, "Unit price", price, msg)){ statusFail(msg); focusField(ID_F4); return; }
    if (!Inventory::checkPrice(price, msg))         { statusFail(msg); focusField(ID_F4); return; }
    if (!getInt(ID_F5, "Reorder level", reorder, msg)) { statusFail(msg); focusField(ID_F5); return; }
    if (!Inventory::checkReorder(reorder, msg))     { statusFail(msg); focusField(ID_F5); return; }
    if (g_inv->addProduct(id, name, qty, price, reorder, msg)) {
        for (int f = ID_F1; f <= ID_F5; ++f) setText(f, "");
        showAllProducts();
        statusOk(msg);
        focusField(ID_F1);
    } else statusFail(msg);
}

void actClearAdd() {
    for (int f = ID_F1; f <= ID_F5; ++f) setText(f, "");
    statusInfo("");
    focusField(ID_F1);
}

void actUpdate() {
    if (g_inv->products().empty()) { statusFail("The inventory is empty. Nothing to update."); return; }
    long long id; std::string msg;
    if (!getInt(ID_F1, "Product ID", id, msg)) { statusFail(msg); focusField(ID_F1); return; }
    if (!g_inv->findProduct(id))               { statusFail(notFound(id)); focusField(ID_F1); return; }
    bool done = false;
    switch (comboIndex(ID_F2)) {
        case 0: done = g_inv->updateName(id, getText(ID_F3), msg); break;
        case 1: { double v;    if (!getDouble(ID_F3, "New price", v, msg))         { statusFail(msg); return; }
                  done = g_inv->updatePrice(id, v, msg); break; }
        case 2: { long long v; if (!getInt(ID_F3, "New reorder level", v, msg))    { statusFail(msg); return; }
                  done = g_inv->updateReorderLevel(id, v, msg); break; }
        case 3: { long long v; if (!getInt(ID_F3, "Corrected quantity", v, msg))   { statusFail(msg); return; }
                  done = g_inv->updateQuantity(id, v, msg); break; }
        default: statusFail("Please choose the field to update."); return;
    }
    if (done) { setText(ID_F3, ""); showAllProducts(); refreshInfo(); statusOk(msg); }
    else      statusFail(msg);
}

void actDelete() {
    if (g_inv->products().empty()) { statusFail("The inventory is empty. Nothing to delete."); return; }
    long long id; std::string msg;
    if (!getInt(ID_F1, "Product ID", id, msg)) { statusFail(msg); focusField(ID_F1); return; }
    const Product* p = g_inv->findProduct(id);
    if (!p) { g_inv->deleteProduct(id, msg); statusFail(msg); focusField(ID_F1); return; }
    std::string q = "Delete product " + numStr(id) + " (" + p->name + ")?\n\nThis cannot be undone.";
    if (MessageBoxA(g_hwnd, q.c_str(), "Confirm delete", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
        statusInfo("Deletion cancelled.");
        return;
    }
    if (g_inv->deleteProduct(id, msg)) { setText(ID_F1, ""); showAllProducts(); statusOk(msg); focusField(ID_F1); }
    else statusFail(msg);
}

void actSearch() {
    if (g_inv->products().empty()) {
        tableClear(); setSummary("");
        statusFail("The inventory is empty. Nothing to search.");
        return;
    }
    int method = comboIndex(ID_F1);
    if (method == 0 || method == 1) {
        long long id; int steps = 0; std::string msg;
        if (!getInt(ID_F2, "Product ID", id, msg)) { statusFail(msg); focusField(ID_F2); return; }
        const Product* p = 0;
        if (id >= 1 && id <= Inventory::MAX_ID)
            p = (method == 0) ? g_inv->products().linearSearchById((int)id, steps)
                              : g_inv->products().binarySearchById((int)id, steps);
        const char* algo = (method == 0) ? "Linear" : "Binary";
        if (p) {
            showProducts(std::vector<const Product*>(1, p));
            statusOk(std::string(algo) + " search: product found after " + numStr(steps) + " comparison(s).");
        } else {
            tableClear(); setSummary("");
            statusFail("Product with ID " + numStr(id) + " was not found (" + algo + " search, "
                       + numStr(steps) + " comparison(s)).");
        }
    } else {
        std::string key = getText(ID_F2);
        if (key.empty()) { statusFail("Please enter a name or part of a name."); focusField(ID_F2); return; }
        std::vector<const Product*> found = g_inv->products().searchByName(key);
        if (found.empty()) {
            tableClear(); setSummary("");
            statusFail("No product name matches '" + key + "'.");
        } else {
            showProducts(found);
            statusOk(numStr((long long)found.size()) + " product(s) match '" + key + "'.");
        }
    }
}

void actDisplay() {
    if (g_inv->products().empty()) {
        tableClear(); setSummary("");
        statusFail("The inventory is empty. No products to display or sort.");
        return;
    }
    int field = comboIndex(ID_F1);
    if (field > 0) {
        bool asc = (comboIndex(ID_F2) == 0);
        g_inv->sortProducts((SortField)field, asc);          // 1 = ID, 2 = Name, 3 = Quantity
        static const char* const names[] = { "", "Product ID", "Name", "Quantity" };
        statusOk(std::string("Sorted by ") + names[field] + (asc ? " (ascending)." : " (descending)."));
    } else statusInfo("Showing all products in their current order.");
    showAllProducts();
}

void actStock(bool stockIn) {
    if (g_inv->products().empty()) { statusFail("The inventory is empty. Add a product first."); return; }
    long long id, qty; std::string msg;
    if (!getInt(ID_F1, "Product ID", id, msg)) { statusFail(msg); focusField(ID_F1); return; }
    if (!g_inv->findProduct(id))               { statusFail(notFound(id)); focusField(ID_F1); return; }
    if (!getInt(ID_F2, stockIn ? "Quantity to add" : "Quantity to remove", qty, msg)) {
        statusFail(msg); focusField(ID_F2); return;
    }
    bool done = stockIn ? g_inv->stockIn(id, qty, msg) : g_inv->stockOut(id, qty, msg);
    if (done) { setText(ID_F2, ""); showAllProducts(); refreshInfo(); statusOk(msg); focusField(ID_F2); }
    else      { statusFail(msg); focusField(ID_F2); }
}

void actHistory() {
    if (comboIndex(ID_F1) == 0) { showHistory(0); statusInfo("Showing all transactions."); return; }
    long long id; std::string msg;
    if (!getInt(ID_F2, "Product ID", id, msg)) { statusFail(msg); focusField(ID_F2); return; }
    if (id < 1 || id > Inventory::MAX_ID)      { statusFail("Invalid product ID."); focusField(ID_F2); return; }
    showHistory((int)id);
    statusInfo("Showing transactions of product " + numStr(id) + ".");
}

void doAction(int act) {
    switch (g_page) {
        case 1:  if (act == ID_ACT1) actAdd(); else actClearAdd(); break;
        case 2:  actUpdate(); break;
        case 3:  actDelete(); break;
        case 4:  actSearch(); break;
        case 5:  actDisplay(); break;
        case 6:  actStock(true); break;
        case 7:  actStock(false); break;
        case 10: actHistory(); break;
    }
}

// Typing in the ID field / changing a combo box.
void onFieldEvent(int id, int code) {
    if (id == ID_F1 && code == EN_CHANGE) {
        if (g_page == 2 || g_page == 3 || g_page == 6 || g_page == 7) refreshInfo();
    } else if (id == ID_F2 && code == CBN_SELCHANGE && g_page == 2) {
        static const char* const labels[] = { "New name", "New price", "New reorder level", "Corrected quantity" };
        int i = comboIndex(ID_F2);
        if (g_hNewLbl && i >= 0 && i < 4) SetWindowTextA(g_hNewLbl, labels[i]);
        setText(ID_F3, "");
    } else if (id == ID_F1 && code == CBN_SELCHANGE && g_page == 10) {
        HWND e = GetDlgItem(g_hwnd, ID_F2);
        if (e) EnableWindow(e, comboIndex(ID_F1) == 1);
    }
}

void onNav(int choice) {
    if (choice == 0) { g_quit = true; return; }
    if (choice != g_page) switchPage(choice);
    else                  focusField(ID_F1);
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
    RECT sb = { 0, 0, S(SIDE_W), rc.bottom };
    fillRect(mem, sb, COL_SIDEBAR);
    G.SetBkMode(mem, TRANSPARENT);

    // sidebar: brand + section captions
    drawText(mem, g_fBrand, RGB(255, 255, 255), "Inventory", S(20), S(18), S(SIDE_W - 10), S(50),
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    drawText(mem, g_fSub, COL_SIDE_MU, "Stock Management System", S(20), S(50), S(SIDE_W - 10), S(74),
             DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    static const char* const caps[3] = { "PRODUCT MANAGEMENT", "STOCK TRANSACTIONS", "REPORTS" };
    for (int i = 0; i < 3; ++i)
        drawText(mem, g_fSection, COL_SIDE_MU, caps[i], S(20), g_capY[i], S(SIDE_W - 10), g_capY[i] + S(22),
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    // content: page title + subtitle
    const Nav* nv = navFor(g_page);
    if (nv) {
        drawText(mem, g_fTitle, COL_TITLE, nv->title, g_cx, S(16), rc.right - S(28), S(52),
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER);
        drawText(mem, g_fSub, COL_MUTED, nv->subtitle, g_cx, S(52), rc.right - S(28), S(76),
                 DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    }

    G.BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    G.SelectObject(mem, old);
    G.DeleteObject(bmp);
    G.DeleteDC(mem);
    EndPaint(h, &ps);
}

void drawButton(const DRAWITEMSTRUCT* d) {
    HDC  dc = d->hDC;
    RECT rc = d->rcItem;
    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool hover   = (d->hwndItem == g_hover);
    bool focus   = (d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT);
    int  id      = (int)d->CtlID;
    bool isNav   = (id >= ID_NAV && id <= ID_NAV + 10);

    char label[128];
    GetWindowTextA(d->hwndItem, label, (int)sizeof(label));

    Category cat;
    if (isNav) { const Nav* n = navFor(id - ID_NAV); cat = n ? n->cat : CAT_PRODUCT; }
    else       cat = (Category)GetWindowLongPtrA(d->hwndItem, GWLP_USERDATA);
    COLORREF base, hov, prs;
    colorsFor(cat, base, hov, prs);

    // sidebar buttons: flat on the sidebar colour, filled when active / hovered
    bool active  = isNav && (id - ID_NAV == g_page);
    bool filled  = !isNav || active || cat == CAT_EXIT || hover || pressed;
    COLORREF fill;
    if (!isNav)                   fill = pressed ? prs : (hover ? hov : base);
    else if (cat == CAT_EXIT)     fill = pressed ? prs : (hover ? hov : base);
    else if (active)              fill = base;
    else                          fill = COL_SIDE_HV;

    fillRect(dc, rc, isNav ? COL_SIDEBAR : COL_BG);
    if (filled) {
        HBRUSH br = G.CreateSolidBrush(fill);
        HPEN   pn = G.CreatePen(PS_SOLID, 1, fill);
        HGDIOBJ ob = G.SelectObject(dc, br);
        HGDIOBJ op = G.SelectObject(dc, pn);
        G.RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, S(12), S(12));
        G.SelectObject(dc, ob);
        G.SelectObject(dc, op);
        G.DeleteObject(br);
        G.DeleteObject(pn);
    }
    if (focus) {                                    // keyboard focus outline
        HPEN fp = G.CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HGDIOBJ o1 = G.SelectObject(dc, fp);
        HGDIOBJ o2 = G.SelectObject(dc, G.GetStockObject(NULL_BRUSH));
        G.RoundRect(dc, rc.left + S(3), rc.top + S(3), rc.right - S(3), rc.bottom - S(3), S(8), S(8));
        G.SelectObject(dc, o1);
        G.SelectObject(dc, o2);
        G.DeleteObject(fp);
    }

    G.SetBkMode(dc, TRANSPARENT);
    int off = pressed ? 1 : 0;
    if (isNav && cat != CAT_EXIT) {
        drawText(dc, g_fNav, RGB(255, 255, 255), label, rc.left + S(18) + off, rc.top + off,
                 rc.right - S(8), rc.bottom + off, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    } else {
        drawText(dc, isNav ? g_fNav : g_fBtn, RGB(255, 255, 255), label, rc.left + off, rc.top + off,
                 rc.right + off, rc.bottom + off, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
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

void createNavButtons(HWND parent) {
    HINSTANCE inst = GetModuleHandleA(0);
    for (int i = 0; i < kNavCount; ++i) {
        int c = kNav[i].choice;
        const RECT& r = g_navRect[c];
        HWND b = CreateWindowExA(0, "BUTTON", kNav[i].label,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                 r.left, r.top, r.right - r.left, r.bottom - r.top,
                                 parent, (HMENU)(INT_PTR)(ID_NAV + c), inst, 0);
        if (!b) continue;
        g_nav[c] = b;
        WNDPROC prev = (WNDPROC)SetWindowLongPtrA(b, GWLP_WNDPROC, (LONG_PTR)ButtonProc);
        if (!g_oldBtn) g_oldBtn = prev;
    }
}

LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_CREATE:
            g_hwnd = h;
            createNavButtons(h);
            return 0;
        case WM_ERASEBKGND:
            return 1;                                // everything is painted in WM_PAINT
        case WM_PAINT:
            paintWindow(h);
            return 0;
        case WM_DRAWITEM:
            drawButton((const DRAWITEMSTRUCT*)l);
            return TRUE;
        case WM_CTLCOLORSTATIC: {
            HDC  dc = (HDC)w;
            HWND c  = (HWND)l;
            COLORREF col = COL_TEXT;
            if (c == g_hStatus)
                col = (g_statusKind == 0) ? COL_OK : (g_statusKind == 1 ? COL_ERR : COL_INFO);
            else if (c == g_hInfo)
                col = COL_LABEL;
            G.SetTextColor(dc, col);
            G.SetBkColor(dc, COL_BG);
            return (LRESULT)g_bgBrush;
        }
        case WM_NOTIFY: {
            const NMHDR* nh = (const NMHDR*)l;
            if (nh->idFrom == ID_TABLE && nh->code == LVN_ITEMCHANGED) {
                const NMLISTVIEW* nm = (const NMLISTVIEW*)l;
                if ((nm->uChanged & LVIF_STATE) && (nm->uNewState & LVIS_SELECTED) && nm->iItem >= 0 &&
                    (g_page == 2 || g_page == 3 || g_page == 6 || g_page == 7)) {
                    char buf[64];
                    buf[0] = '\0';
                    LVITEMA li;
                    ZeroMemory(&li, sizeof(li));
                    li.iSubItem   = 0;
                    li.pszText    = buf;
                    li.cchTextMax = (int)sizeof(buf);
                    SendMessageA(g_hTable, LVM_GETITEMTEXTA, (WPARAM)nm->iItem, (LPARAM)&li);
                    setText(ID_F1, buf);                     // also refreshes the product line
                }
                return 0;
            }
            if (nh->idFrom == ID_TABLE && nh->code == NM_CUSTOMDRAW) {
                NMLVCUSTOMDRAW* cd = (NMLVCUSTOMDRAW*)l;
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    int code = (int)cd->nmcd.lItemlParam;           // 2 = out of stock, 1 = low stock
                    if (code == 2)      cd->clrText = RGB(185, 28, 28);
                    else if (code == 1) cd->clrText = RGB(180, 83, 9);
                    return CDRF_NEWFONT;
                }
                return CDRF_DODEFAULT;
            }
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(w), code = HIWORD(w);
            if (id >= ID_NAV && id <= ID_NAV + 10 && code == BN_CLICKED)         onNav(id - ID_NAV);
            else if ((id == ID_ACT1 || id == ID_ACT2) && code == BN_CLICKED)     doAction(id);
            else if (id == ID_F1 || id == ID_F2)                                 onFieldEvent(id, code);
            return 0;
        }
        case WM_CLOSE:
            g_quit = true;                           // X button = Save and Exit
            return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

// Enter key: press the focused button, or run the page's main action from a text field.
bool handleEnter() {
    HWND f = GetFocus();
    if (!f || GetParent(f) != g_hwnd) return false;
    int id = GetDlgCtrlID(f);
    if (id >= ID_NAV && id <= ID_NAV + 10) { onNav(id - ID_NAV); return true; }
    if (id == ID_ACT1 || id == ID_ACT2)    { doAction(id); return true; }
    if (g_page == 1 && id >= ID_F1 && id < ID_F5) { focusField(id + 1); return true; }   // Add form: next field
    if (id >= ID_F1 && id <= ID_F5)        { doAction(ID_ACT1); return true; }
    return false;
}

} // anonymous namespace

namespace MenuGUI {

bool available() { return loadGdi() && loadCommonControls(); }   // false -> text menu is used

void run(Inventory& inv, const std::string& welcome) {
    if (!available()) return;
    g_inv  = &inv;
    g_quit = false;
    g_page = 0;
    g_hover = 0;
    for (int i = 0; i < 11; ++i) g_nav[i] = 0;

    computeScale();
    computeLayout();

    HINSTANCE inst = GetModuleHandleA(0);
    WNDCLASSEXA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = MainProc;
    wc.hInstance     = inst;
    wc.hCursor       = LoadCursorA(0, IDC_ARROW);
    wc.hIcon         = LoadIconA(0, IDI_APPLICATION);
    wc.hIconSm       = LoadIconA(0, IDI_APPLICATION);
    wc.lpszClassName = "InventoryMainWindow";
    if (!RegisterClassExA(&wc)) return;

    g_bgBrush = G.CreateSolidBrush(COL_BG);
    g_fUi      = makeFont(10, false);
    g_fUiB     = makeFont(10, true);
    g_fTitle   = makeFont(17, true);
    g_fSub     = makeFont(10, false);
    g_fSection = makeFont(8,  true);
    g_fNav     = makeFont(11, true);
    g_fBrand   = makeFont(18, true);
    g_fBtn     = makeFont(10, true);

    RECT  wr = { 0, 0, S(BASE_W), S(BASE_H) };
    AdjustWindowRect(&wr, WIN_STYLE, FALSE);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    RECT wa; SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    int px = wa.left + ((wa.right - wa.left) - ww) / 2;
    int py = wa.top  + ((wa.bottom - wa.top) - wh) / 2;

    HWND win = CreateWindowExA(0, "InventoryMainWindow", "Inventory and Stock Management System",
                               WIN_STYLE, px, py, ww, wh, 0, 0, inst, 0);
    if (win) {
        ShowWindow(win, SW_SHOW);
        UpdateWindow(win);
        bringToFront(win);

        switchPage(5);                               // start on the product list
        if (!welcome.empty()) statusInfo(welcome);

        MSG msg;
        while (!g_quit && GetMessageA(&msg, 0, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN && handleEnter()) continue;
            if (!IsDialogMessageA(g_hwnd, &msg)) {   // Tab / arrow-key navigation
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
        }
        DestroyWindow(win);
    }

    HFONT fonts[8] = { g_fUi, g_fUiB, g_fTitle, g_fSub, g_fSection, g_fNav, g_fBrand, g_fBtn };
    for (int i = 0; i < 8; ++i) if (fonts[i]) G.DeleteObject(fonts[i]);
    g_fUi = g_fUiB = g_fTitle = g_fSub = g_fSection = g_fNav = g_fBrand = g_fBtn = 0;
    if (g_bgBrush) { G.DeleteObject(g_bgBrush); g_bgBrush = 0; }
    g_hwnd = 0;
    g_ctrls.clear();
}

} // namespace MenuGUI

#endif // _WIN32