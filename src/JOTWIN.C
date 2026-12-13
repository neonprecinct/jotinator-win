/*
 * JOTWIN.C - Jotinator for Windows, Notes Wiki System (Win16 user interface)
 *
 * A native 16-bit Windows 3.1 / 3.11 version of the DOS program
 * JOTINATR.EXE.  Main window: tool bar, Index (owner-drawn tree list) on
 * the left, the page on the right (rendered view, or a multiline EDIT
 * control in edit mode), status bar.  Notebook engine: NOTEBOOK.C.
 *
 * Copyright (c) 2026 Jotinator Project.  MIT License (see README.TXT).
 */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <dos.h>
#include <direct.h>
#include "JOTWIN.H"

#define EXPORT __export

/* ---------------------------------------------------------------- */
static HINSTANCE hInst;
static HWND hMain, hTool, hIndex, hView, hEdit, hStatus;
static HACCEL hAccel;
static HFONT fnt[6];            /* 0 text 1 bold 2 heading 3 underline 4 OEM 5 OEM underline */
static HFONT fEdit, fEditOem, fUI;
static int cw[6][256];
static int lineH, headH, oemH, fontH, uiH;
static int isc = 1;             /* bitmap scale (2 on big screens) */
static HBITMAP bmTools, bmMask;
static int splitx = -1, dragging;
static int editmode, focus = 1, tsel = -1;
static int vis[MAXN], nvis;
static int itemH;
static int inifail;
static char findstr_[80], sstr[80];
static char exedir[80];
int logging;
static int nosplash;
static FARPROC oldEditProc, oldListProc;
static HGLOBAL hEditSeg;
static int listclick;

#define COLOR_NAVY    RGB(0, 0, 128)
#define COLOR_MAG     RGB(128, 0, 128)
#define COLOR_GRAYT   RGB(128, 128, 128)
#define COLOR_DKRED   RGB(128, 0, 0)

static void update_all(void);
static void update_status(void);
static void rebuild_index(void);
static int  open_page(int n, int hist_);
static int  check_save(void);
static void do_command(int cmd);
static void layout_view(void);
static void enter_edit(unsigned caret);
static void leave_edit(void);
static void sync_edit(void);

/* ---------------------------------------------------------------- */
/* logging (/L): JOTWIN.LOG next to the EXE, used by the test suite   */
void jlog(char *a, char *b)
{
    char p[100], l[200];
    HFILE fh;
    if (!logging) return;
    strcpy(p, exedir); strcat(p, "JOTWIN.LOG");
    l[0] = 0; strncat(l, a, 90); if (b) strncat(l, b, 100); strcat(l, "\r\n");
    fh = _lopen(p, OF_WRITE);
    if (fh == HFILE_ERROR) fh = _lcreat(p, 0);
    if (fh == HFILE_ERROR) return;
    _llseek(fh, 0L, 2);
    _lwrite(fh, l, strlen(l));
    _lclose(fh);
}

/* ---------------------------------------------------------------- */
/* message boxes                                                     */
void ui_error(char *a, char *b)
{
    char t[300];
    strcpy(t, a);
    if (b) { strcat(t, "\n"); strncat(t, b, 200); }
    jlog("ERROR ", t);
    MessageBox(hMain, t, "Jotinator", MB_OK | MB_ICONEXCLAMATION);
}

int ui_yesno(char *a, char *b, int cancel)
{
    char t[300];
    int r;
    strcpy(t, a);
    if (b) { strcat(t, "\n"); strncat(t, b, 200); }
    r = MessageBox(hMain, t, "Jotinator", (cancel ? MB_YESNOCANCEL : MB_YESNO) | MB_ICONQUESTION);
    return r == IDYES ? 0 : r == IDNO ? 1 : 2;
}

static HCURSOR oldcur;
void ui_busy(int on)
{
    if (on) oldcur = SetCursor(LoadCursor(NULL, IDC_WAIT));
    else SetCursor(oldcur ? oldcur : LoadCursor(NULL, IDC_ARROW));
}

static void info(char *a, char *b)
{
    char t[300];
    strcpy(t, a);
    if (b) { strcat(t, "\n"); strncat(t, b, 200); }
    MessageBox(hMain, t, "Jotinator", MB_OK | MB_ICONINFORMATION);
}

/* ---------------------------------------------------------------- */
/* fonts                                                             */
static HFONT mkfont(int h, int weight, int under, char *face, int pitch, int charset)
{
    return CreateFont(-h, 0, 0, 0, weight, 0, (BYTE)under, 0, (BYTE)charset, OUT_DEFAULT_PRECIS,
                      CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, (BYTE)pitch, face);
}

static void make_fonts(void)
{
    HDC dc = GetDC(NULL);
    TEXTMETRIC tm;
    int pt, lpy, i, cx;
    HFONT of;
    cx = GetSystemMetrics(SM_CXSCREEN);
    lpy = GetDeviceCaps(dc, LOGPIXELSY);
    pt = (cx >= 1600) ? 12 : 10;
    if (cx >= 1600) isc = 2;
    fontH = MulDiv(pt, lpy, 72);
    fnt[0] = mkfont(fontH, FW_NORMAL, 0, "MS Sans Serif", VARIABLE_PITCH | FF_SWISS, ANSI_CHARSET);
    fnt[1] = mkfont(fontH, FW_BOLD, 0, "MS Sans Serif", VARIABLE_PITCH | FF_SWISS, ANSI_CHARSET);
    fnt[2] = mkfont(MulDiv(pt + 2, lpy, 72), FW_BOLD, 0, "Arial", VARIABLE_PITCH | FF_SWISS, ANSI_CHARSET);
    fnt[3] = mkfont(fontH, FW_NORMAL, 1, "MS Sans Serif", VARIABLE_PITCH | FF_SWISS, ANSI_CHARSET);
    fnt[4] = mkfont(fontH, FW_NORMAL, 0, "Terminal", FIXED_PITCH | FF_MODERN, OEM_CHARSET);
    fnt[5] = mkfont(fontH, FW_NORMAL, 1, "Terminal", FIXED_PITCH | FF_MODERN, OEM_CHARSET);
    fEdit = mkfont(fontH, FW_NORMAL, 0, "Courier New", FIXED_PITCH | FF_MODERN, ANSI_CHARSET);
    fEditOem = mkfont(fontH, FW_NORMAL, 0, "Terminal", FIXED_PITCH | FF_MODERN, OEM_CHARSET);
    fUI = fnt[0];
    for (i = 0; i < 6; i++) {
        of = SelectObject(dc, fnt[i]);
        GetCharWidth(dc, 0, 255, cw[i]);
        GetTextMetrics(dc, &tm);
        /* GetCharWidth includes the overhang of synthesized bold; text runs advance without it */
        if (tm.tmOverhang) { int c; for (c = 0; c < 256; c++) cw[i][c] -= tm.tmOverhang; }
        if (i == 0) lineH = tm.tmHeight + tm.tmExternalLeading + 1;
        if (i == 2) headH = tm.tmHeight + tm.tmExternalLeading + 4;
        if (i == 4) oemH = tm.tmHeight + tm.tmExternalLeading;
        SelectObject(dc, of);
    }
    if (oemH > lineH) lineH = oemH;
    uiH = lineH;
    itemH = lineH + 2;
    if (itemH < 16 * isc + 2) itemH = 16 * isc + 2;
    ReleaseDC(NULL, dc);
}

static void free_fonts(void)
{
    int i;
    for (i = 0; i < 6; i++) if (fnt[i]) DeleteObject(fnt[i]);
    if (fEdit) DeleteObject(fEdit);
    if (fEditOem) DeleteObject(fEditOem);
}

/* ---------------------------------------------------------------- */
/* 3D drawing helpers (Windows 3.1 style)                            */
static void hline(HDC dc, int x1, int x2, int y, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, 1, c), o = SelectObject(dc, p);
    MoveTo(dc, x1, y); LineTo(dc, x2, y);
    SelectObject(dc, o); DeleteObject(p);
}

static void vline(HDC dc, int x, int y1, int y2, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, 1, c), o = SelectObject(dc, p);
    MoveTo(dc, x, y1); LineTo(dc, x, y2);
    SelectObject(dc, o); DeleteObject(p);
}

static void fillrect(HDC dc, RECT *r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, r, b);
    DeleteObject(b);
}

/* sunken (in=1) or raised frame inside r, width w */
static void frame3d(HDC dc, RECT *r, int in, int w)
{
    COLORREF hi = GetSysColor(COLOR_BTNHIGHLIGHT), sh = GetSysColor(COLOR_BTNSHADOW);
    COLORREF a = in ? sh : hi, b = in ? hi : sh;
    int i;
    for (i = 0; i < w; i++) {
        hline(dc, r->left + i, r->right - 1 - i, r->top + i, a);
        vline(dc, r->left + i, r->top + i, r->bottom - 1 - i, a);
        hline(dc, r->left + i, r->right - i, r->bottom - 1 - i, b);
        vline(dc, r->right - 1 - i, r->top + i, r->bottom - 1 - i, b);
    }
}

/* draw cell i of the image strip at x,y (transparent via the mask) */
static void draw_image(HDC dc, int i, int x, int y)
{
    HDC m = CreateCompatibleDC(dc);
    HBITMAP o;
    COLORREF otc = SetTextColor(dc, RGB(0, 0, 0)), obk = SetBkColor(dc, RGB(255, 255, 255));
    int s = 16 * isc;
    o = SelectObject(m, bmMask);
    StretchBlt(dc, x, y, s, s, m, i * 16, 0, 16, 16, SRCAND);
    SelectObject(m, bmTools);
    StretchBlt(dc, x, y, s, s, m, i * 16, 0, 16, 16, SRCPAINT);
    SelectObject(m, o);
    DeleteDC(m);
    SetTextColor(dc, otc); SetBkColor(dc, obk);
}

/* ---------------------------------------------------------------- */
/* page view: layout of the text into display rows                   */
typedef struct { unsigned s, e; unsigned char head, pad; } ROW;
#define MAXROWS 10000
static HGLOBAL hrows;
static ROW far *rows;
static int nrows, toprow, rowsfull;
static unsigned vla = NOPOS, vlb = NOPOS;        /* selected link       */
static unsigned hla = NOPOS, hlb = NOPOS;        /* highlighted match   */
static unsigned vcur;                            /* view "cursor"       */
static int boxw, bulw;
#define MARGIN (fontH / 2 + 4)

static int fidx(int a)
{
    if (oemraw) return (a == A_LINK || a == A_NEWLINK) ? 5 : 4;
    if (a == A_HEAD) return 2;
    if (a == A_BOLD) return 1;
    if (a == A_LINK || a == A_NEWLINK) return 3;
    return 0;
}

/* width of character ch at offset off of the styled line in lbuf */
static int cwid(int off, int ch)
{
    int a = off < MAXL ? lat[off] : A_TEXT;
    if (chkpos >= 0 && off == chkpos) return boxw;
    if (chkpos >= 0 && (off == chkpos + 1 || off == chkpos + 2)) return 0;
    if (off == bulletpos) return bulw;
    if ((a == A_MARK || a == A_LMARK) && !oemraw) return 0;   /* markup hidden in the view */
    return cw[fidx(a)][(unsigned char)ch];
}

static unsigned cache_ls = NOPOS;
static void style_at(unsigned ls)
{
    int n;
    if (ls == cache_ls) return;
    n = copyline(ls, lineend(ls));
    styleline(n);
    cache_ls = ls;
}

static int view_width(void)
{
    RECT r;
    GetClientRect(hView, &r);
    return r.right - 2 * MARGIN;
}

static int view_height(void)
{
    RECT r;
    GetClientRect(hView, &r);
    return r.bottom - 4;
}

static int rowh(int r) { return rows[r].head ? headH : lineH; }

static void addrow(unsigned s, unsigned e, int head)
{
    if (nrows >= MAXROWS) { rowsfull = 1; return; }
    rows[nrows].s = s; rows[nrows].e = e; rows[nrows].head = (unsigned char)head;
    nrows++;
}

static int maxtop(void)
{
    int h = view_height(), r = nrows, y = 0;
    while (r > 0 && y + rowh(r - 1) <= h) { y += rowh(r - 1); r--; }
    return r;
}

static void set_scroll(void)
{
    int m = maxtop();
    if (toprow > m) toprow = m;
    if (toprow < 0) toprow = 0;
    SetScrollRange(hView, SB_VERT, 0, m > 0 ? m : 0, FALSE);
    SetScrollPos(hView, SB_VERT, toprow, TRUE);
}

static void layout_view(void)
{
    unsigned p = 0, ls, le, rs, i, brk, lastsp;
    int avail, x, w, head;
    if (!hView || !rows) return;
    boxw = lineH - 2; bulw = (cw[0]['*'] > lineH / 2) ? cw[0]['*'] : lineH / 2;
    if (oemraw) { boxw = cw[4]['W'] * 3; bulw = cw[4]['*']; }
    avail = view_width();
    if (avail < 40) avail = 40;
    nrows = 0; rowsfull = 0; cache_ls = NOPOS;
    if (cur > 0) for (;;) {
        ls = p; le = lineend(p);
        style_at(ls);
        head = (le > ls && lat[0] == A_HEAD && !oemraw);
        rs = ls;
        do {
            x = 0; lastsp = NOPOS; i = rs;
            while (i < le) {
                w = cwid((int)(i - ls), buf[i]);
                if (x + w > avail && i > rs) break;
                x += w;
                if (buf[i] == ' ') lastsp = i + 1;
                i++;
            }
            if (i < le) brk = (lastsp != NOPOS && lastsp > rs) ? lastsp : i;
            else brk = le;
            addrow(rs, brk, head);
            rs = brk;
        } while (rs < le && !rowsfull);
        if (le >= tlen || rowsfull) break;
        p = le + 1;
    }
    set_scroll();
    InvalidateRect(hView, NULL, TRUE);
}

static int row_of(unsigned off)
{
    int lo = 0, hi = nrows - 1, m;
    if (nrows == 0) return 0;
    while (lo < hi) {
        m = (lo + hi + 1) / 2;
        if (rows[m].s <= off) lo = m; else hi = m - 1;
    }
    return lo;
}

static void ensure_visible(unsigned off)
{
    int r = row_of(off), h = view_height(), y = 0, k;
    if (r < toprow) toprow = r;
    else {
        for (k = toprow; k <= r && k < nrows; k++) y += rowh(k);
        if (y > h) {
            /* put the row about a third from the top */
            toprow = r; y = 0;
            while (toprow > 0 && y + rowh(toprow - 1) < h / 3) { toprow--; y += rowh(toprow); }
        }
    }
    set_scroll();
    InvalidateRect(hView, NULL, TRUE);
}

/* text offset at client point; -1 outside the text */
static long hit_test(int px, int py, int *onchk)
{
    int r = toprow, y = 2, x, w;
    unsigned i, ls;
    *onchk = 0;
    if (cur <= 0) return -1;
    while (r < nrows && y + rowh(r) <= py) { y += rowh(r); r++; }
    if (r >= nrows) return -1;
    ls = linestart(rows[r].s);
    style_at(ls);
    x = MARGIN;
    for (i = rows[r].s; i < rows[r].e; i++) {
        w = cwid((int)(i - ls), buf[i]);
        if (px < x + w) {
            if (chkpos >= 0 && (int)(i - ls) == chkpos) *onchk = 1;
            return (long)i;
        }
        x += w;
    }
    return (px < x + 4) ? (long)(rows[r].e) : -1;
}

/* ---------------------------------------------------------------- */
/* page view: painting                                               */
static void style_colors(int a, COLORREF *fg, COLORREF *bg, int *hasbg)
{
    *fg = GetSysColor(COLOR_WINDOWTEXT); *hasbg = 0;
    switch (a) {
    case A_LINK: *fg = COLOR_NAVY; break;
    case A_NEWLINK: *fg = COLOR_MAG; break;
    case A_MARK: *fg = COLOR_GRAYT; break;
    case A_HIL: *bg = RGB(255, 255, 0); *hasbg = 1; *fg = RGB(0, 0, 0); break;
    }
}

static void draw_checkbox(HDC dc, int x, int y, int h, int kind)
{
    int s = h - 4, t = y + (h - s) / 2 , l = x + 1;
    RECT r;
    HPEN p, o;
    if (s < 7) s = 7;
    r.left = l; r.top = t; r.right = l + s; r.bottom = t + s;
    fillrect(dc, &r, RGB(255, 255, 255));
    FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
    if (kind == A_CHKON) {
        p = CreatePen(PS_SOLID, 2, RGB(0, 128, 0)); o = SelectObject(dc, p);
        MoveTo(dc, l + 2, t + s / 2); LineTo(dc, l + s / 2 - 1, t + s - 3); LineTo(dc, l + s - 2, t + 2);
        SelectObject(dc, o); DeleteObject(p);
    } else if (kind == A_CHKX) {
        p = CreatePen(PS_SOLID, 1, COLOR_DKRED); o = SelectObject(dc, p);
        MoveTo(dc, l + 2, t + 2); LineTo(dc, l + s - 2, t + s - 2);
        MoveTo(dc, l + s - 3, t + 2); LineTo(dc, l + 1, t + s - 2);
        SelectObject(dc, o); DeleteObject(p);
    }
}

static void paint_view(HDC dc, RECT *upd)
{
    RECT cr, rr;
    int r, y, x, w, h, a, f, hasbg, inhl, lx1, lx2, crow;
    unsigned i, j, ls;
    COLORREF fg, bg, wbg = GetSysColor(COLOR_WINDOW);
    HFONT of = SelectObject(dc, fnt[0]);
    GetClientRect(hView, &cr);
    SetBkMode(dc, TRANSPARENT);
    if (cur <= 0) {
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        TextOut(dc, MARGIN, 4, "This notebook has no pages yet.", 31);
        TextOut(dc, MARGIN, 4 + 2 * lineH, "Press Ctrl+N to create the first page.", 38);
        SelectObject(dc, of);
        return;
    }
    y = 2;
    crow = row_of(vcur);
    for (r = toprow; r < nrows && y < cr.bottom; r++) {
        h = rowh(r);
        if (y + h < upd->top || y > upd->bottom) { y += h; continue; }
        ls = linestart(rows[r].s);
        style_at(ls);
        x = MARGIN; lx1 = lx2 = -1;
        for (i = rows[r].s; i < rows[r].e; ) {
            int off = (int)(i - ls);
            a = off < MAXL ? lat[off] : A_TEXT;
            inhl = (hla != NOPOS && i >= hla && i < hlb);
            if (vla != NOPOS && i >= vla && i < vlb) { if (lx1 < 0) lx1 = x; }
            if (chkpos >= 0 && off == chkpos && !oemraw) {
                draw_checkbox(dc, x, y, h, a);
                x += boxw; i += 1;
                continue;
            }
            if (chkpos >= 0 && (off == chkpos + 1 || off == chkpos + 2) && !oemraw) { i++; continue; }
            if (off == bulletpos && !oemraw) {
                HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_WINDOWTEXT)), ob = SelectObject(dc, b);
                int d = lineH / 4; if (d < 4) d = 4;
                Ellipse(dc, x + 1, y + (h - d) / 2, x + 1 + d, y + (h - d) / 2 + d);
                SelectObject(dc, ob); DeleteObject(b);
                x += bulw; i++;
                if (vla != NOPOS && i >= vla && i <= vlb) lx2 = x;
                continue;
            }
            /* a run of characters with the same style */
            f = fidx(a);
            j = i;
            while (j < rows[r].e) {
                int o2 = (int)(j - ls), a2 = o2 < MAXL ? lat[o2] : A_TEXT;
                int ih2 = (hla != NOPOS && j >= hla && j < hlb);
                if (a2 != a || ih2 != inhl) break;
                if (chkpos >= 0 && o2 >= chkpos && o2 <= chkpos + 2) break;
                if (o2 == bulletpos) break;
                if (vla != NOPOS && (j == vla || j == vlb) && j != i) break;
                j++;
            }
            if (j == i) j = i + 1;
            w = 0;
            { unsigned k; for (k = i; k < j; k++) w += cwid((int)(k - ls), buf[k]); }
            style_colors(a, &fg, &bg, &hasbg);
            if (inhl) { hasbg = 1; bg = GetSysColor(COLOR_HIGHLIGHT); fg = GetSysColor(COLOR_HIGHLIGHTTEXT); }
            if ((a == A_MARK || a == A_LMARK) && !oemraw) { i = j; continue; }
            if (hasbg) { rr.left = x; rr.right = x + w; rr.top = y; rr.bottom = y + h; fillrect(dc, &rr, bg); }
            SelectObject(dc, fnt[f]);
            SetTextColor(dc, fg);
            TextOut(dc, x, y + (h - (f == 2 ? headH - 4 : lineH - 1)) / 2, buf + i, j - i);
            x += w;
            if (vla != NOPOS && j > vla && i < vlb) lx2 = x;
            i = j;
        }
        if (vla == NOPOS && GetFocus() == hView && r == crow) {
            rr.left = MARGIN - 3; rr.right = cr.right - 2; rr.top = y; rr.bottom = y + h;
            DrawFocusRect(dc, &rr);                     /* the view cursor row */
        }
        if (lx1 >= 0 && lx2 > lx1 && GetFocus() == hView) {
            rr.left = lx1 - 1; rr.right = lx2 + 1; rr.top = y; rr.bottom = y + h;
            DrawFocusRect(dc, &rr);
        } else if (lx1 >= 0 && lx2 > lx1) {
            hline(dc, lx1, lx2, y + h - 1, COLOR_GRAYT);
        }
        y += h;
    }
    (void)wbg;
    SelectObject(dc, of);
}

/* ---------------------------------------------------------------- */
/* edit mode                                                         */
static unsigned crlf_of(unsigned off)        /* LF offset -> edit offset */
{
    unsigned i, k = off;
    for (i = 0; i < off && i < tlen; i++) if (buf[i] == '\n') k++;
    return k;
}

static unsigned edit_text(void)              /* edit text -> sbuf */
{
    unsigned n = (unsigned)SendMessage(hEdit, WM_GETTEXT, (WPARAM)BUFSZ, (LPARAM)(char far *)sbuf);
    sbuf[n] = 0;
    return n;
}

static unsigned edit_caret_lf(void)          /* caret as LF offset (after sync) */
{
    unsigned c = LOWORD(SendMessage(hEdit, EM_GETSEL, 0, 0L)), i, k = 0;
    unsigned n = edit_text();
    for (i = 0; i < c && i < n; i++) if (sbuf[i] != '\r') k++;
    return k;
}

static void sync_edit(void)
{
    unsigned n, i, k = 0;
    if (!editmode || !SendMessage(hEdit, EM_GETMODIFY, 0, 0L)) return;
    n = edit_text();
    for (i = 0; i < n && k < BUFSZ - 1; i++) if (sbuf[i] != '\r') buf[k++] = sbuf[i];
    tlen = k; buf[tlen] = 0;
    dirty = 1;
    SendMessage(hEdit, EM_SETMODIFY, FALSE, 0L);
}

static void enter_edit(unsigned caret)
{
    unsigned i, k = 0, lines = 0, c;
    if (cur <= 0 || editmode) return;
    for (i = 0; i < tlen; i++) if (buf[i] == '\n') lines++;
    if ((unsigned long)tlen + lines >= 0xFFE0uL) {
        ui_error("This page is too large for the editor (64 KB with CR LF);", "it can only be viewed.");
        return;
    }
    for (i = 0; i < tlen; i++) { if (buf[i] == '\n') sbuf[k++] = '\r'; sbuf[k++] = buf[i]; }
    sbuf[k] = 0;
    SendMessage(hEdit, WM_SETFONT, (WPARAM)(oemraw ? fEditOem : fEdit), 0L);
    SetWindowText(hEdit, sbuf);
    if ((unsigned)SendMessage(hEdit, WM_GETTEXTLENGTH, 0, 0L) != k) {
        SetWindowText(hEdit, "");
        ui_error("Not enough memory to edit this page.", 0);
        return;
    }
    SendMessage(hEdit, EM_SETMODIFY, FALSE, 0L);
    c = crlf_of(caret);
    SendMessage(hEdit, EM_SETSEL, 0, MAKELONG(c, c));
    editmode = 1; focus = 1;
    ShowWindow(hEdit, SW_SHOW);
    ShowWindow(hView, SW_HIDE);
    SetFocus(hEdit);
    jlog("EDIT on", 0);
    update_status();
}

static void leave_edit(void)
{
    unsigned c;
    if (!editmode) return;
    sync_edit();
    c = edit_caret_lf();
    editmode = 0;
    ShowWindow(hView, SW_SHOW);
    ShowWindow(hEdit, SW_HIDE);
    SetWindowText(hEdit, "");
    layout_view();
    vcur = c; vla = vlb = NOPOS;
    ensure_visible(c);
    if (focus == 1) SetFocus(hView);
    jlog("EDIT off", 0);
    update_status();
}

/* leave edit mode throwing the edit text away (after a discard) */
static void drop_edit(void)
{
    if (!editmode) return;
    SendMessage(hEdit, EM_SETMODIFY, FALSE, 0L);
    editmode = 0;
    ShowWindow(hView, SW_SHOW);
    ShowWindow(hEdit, SW_HIDE);
    SetWindowText(hEdit, "");
    if (focus == 1) SetFocus(hView);
}

static int is_modified(void)
{
    return dirty || (editmode && SendMessage(hEdit, EM_GETMODIFY, 0, 0L));
}

/* ---------------------------------------------------------------- */
/* pages                                                             */
static char pbuf[160];

static int save_now(void)
{
    int r;
    if (cur <= 0) return 1;
    sync_edit();
    r = save_page();
    rebuild_index();
    update_status();
    return r;
}

static int check_save(void)
{
    char m[90];
    int r;
    if (cur <= 0) return 1;
    sync_edit();
    if (!dirty) return 1;
    strcpy(m, "Page '"); strncat(m, nd[cur].title, 40); strcat(m, "' was modified.");
    r = ui_yesno(m, "Save the changes?", 1);
    if (r == 0) return save_now();
    if (r == 1) {
        jlog("DISCARD ", nd[cur].title);
        dirty = 0;
        drop_edit();
        if ((nd[cur].flags & F_FILE) && npath(cur, pbuf, 1) && loadpage(pbuf) == 0) { }
        layout_view();
        update_status();
        return 1;
    }
    return 0;
}

static void log_open(int n)
{
    char k[KEYLEN + 50];
    nkey(n, k); strcat(k, " | "); strcat(k, nd[n].title);
    jlog("OPEN ", k);
}

static int open_page(int n, int hist_)
{
    char body[TITLEN + 12];
    if (n <= 0 || !(nd[n].flags & F_USED)) return 0;
    if (n == cur) {
        if (hist_) hist_push(n);
        tsel = n; rebuild_index();
        return 1;
    }
    if (!check_save()) { tsel = cur; rebuild_index(); return 0; }
    drop_edit();
    if (!npath(n, pbuf, 1)) { ui_error("Path too long.", 0); return 0; }
    if (!(nd[n].flags & F_FILE) || loadpage(pbuf) != 0) {
        newbuffer();
        strcpy(body, "= "); strcat(body, nd[n].title); strcat(body, " =\n\n");
        buf_insert(0, body, strlen(body));
        dirty = 0;
    }
    cur = n; tsel = n;
    expand_to(n);
    if (hist_) hist_push(n);
    vla = vlb = hla = hlb = NOPOS; vcur = 0; toprow = 0;
    layout_view();
    rebuild_index();
    update_status();
    log_open(n);
    return 1;
}

static void focus_page(void)
{
    focus = 1;
    SetFocus(editmode ? hEdit : hView);
}

static void focus_index(void)
{
    focus = 0;
    SetFocus(hIndex);
}

static void follow_target(char *tgt)
{
    int n, created = 0;
    char t[100];
    strcpy(t, tgt);
    jlog("FOLLOW ", t);
    if (isexternal(t)) { setmsg("External link (not supported): ", t); update_status(); return; }
    n = resolve(t, cur, 0);
    if (n < 0) {
        if (!check_save()) return;
        n = resolve(t, cur, 1);
        if (n < 0) { rebuild_index(); return; }
        created = 1;
    }
    if (open_page(n, 1)) {
        focus_page();
        if (created) setmsg("New page created: ", nd[n].title);
        update_status();
    }
}

static void follow_link(void)
{
    unsigned p;
    if (cur <= 0) return;
    if (editmode) {
        sync_edit();
        p = edit_caret_lf();
    } else {
        p = (vla != NOPOS) ? vla : vcur;
        if (vla == NOPOS && nrows) {             /* no link selected: first link on the cursor row */
            int r = row_of(vcur);
            unsigned q;
            for (q = rows[r].s; q + 1 < rows[r].e; q++)
                if (buf[q] == '[' && buf[q + 1] == '[' && link_span(q + 2, 0, 0)) { p = q + 2; break; }
        }
    }
    if (!link_span(p, 0, 0)) {
        setmsg(editmode ? "The cursor is not on a [[link]]." : "Select a [[link]] first (click it, or use Left/Right).", 0);
        update_status();
        return;
    }
    follow_target(tbuf);
}

static void go_hist(int d)
{
    int n;
    while (hpos + d >= 0 && hpos + d < hcnt) {
        n = findkey(hist[hpos + d]);
        if (n > 0) {
            if (n != cur && !check_save()) return;
            hpos += d;
            open_page(n, 0);
            return;
        }
        _fmemmove(hist[hpos + d], hist[hpos + d + 1], (HMAX - 1 - (hpos + d)) * KEYLEN);
        hcnt--;
        if (d < 0) hpos--;
    }
    setmsg(d < 0 ? "No previous page." : "No next page.", 0);
    update_status();
}

/* select the next (dir 1) / previous (-1) link in the view */
static void next_link(int dir)
{
    unsigned p, a, b, start;
    if (cur <= 0 || tlen < 4) return;
    start = (vla != NOPOS) ? vla : vcur;
    if (vla == NOPOS && dir > 0 && start > 0) start--;
    p = start;
    for (;;) {
        if (dir > 0) { p++; if (p + 1 >= tlen) break; }
        else { if (p == 0) break; p--; }
        if (buf[p] == '[' && buf[p + 1] == '[' && link_span(p + 2, &a, &b) && a == p) {
            vla = a; vlb = b; vcur = a;
            ensure_visible(a);
            setmsg("Link: ", tbuf);
            update_status();
            return;
        }
    }
    setmsg(dir > 0 ? "No more links below." : "No more links above.", 0);
    update_status();
}

/* checkbox / bullet toggling on one line; returns 1 if changed */
static int toggle_line(char *s, int *n, int edit)
{
    int p = 0, i;
    char c;
    while (p < *n && s[p] == ' ') p++;
    if (p + 1 < *n && s[p] == '*' && s[p + 1] == ' ') {
        if (!(p + 2 < *n && s[p + 2] == '[')) {
            memmove(s + p + 4, s + p + 2, *n - p - 2);
            memcpy(s + p, "[ ] ", 4); *n += 2;
            return 1;
        }
        p += 2;
    }
    if (p + 2 < *n && s[p] == '[' && s[p + 2] == ']') {
        c = s[p + 1];
        if (c == ' ') c = '*'; else if (c == '*' || c == 'x' || c == '>') c = ' '; else return 0;
        s[p + 1] = c;
        return 1;
    }
    if (!edit) return 0;
    for (i = *n - 1; i >= p; i--) s[i + 4] = s[i];
    memcpy(s + p, "[ ] ", 4); *n += 4;
    return 1;
}

static void toggle_check(unsigned at)
{
    char ln[MAXL + 8];
    unsigned ls, le, c, n0;
    int n;
    if (cur <= 0) return;
    if (editmode) {
        unsigned tl = edit_text();
        c = LOWORD(SendMessage(hEdit, EM_GETSEL, 0, 0L));
        ls = c; while (ls > 0 && sbuf[ls - 1] != '\n') ls--;
        le = c; while (le < tl && sbuf[le] != '\r' && sbuf[le] != '\n') le++;
        if (le - ls > MAXL) return;
        n = (int)(le - ls); _fmemcpy(ln, sbuf + ls, n); n0 = n;
        if (!toggle_line(ln, &n, 1)) return;
        ln[n] = 0;
        SendMessage(hEdit, EM_SETSEL, 0, MAKELONG(ls, le));
        SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)ln);
        c = c + (n - n0);
        SendMessage(hEdit, EM_SETSEL, 0, MAKELONG(c, c));
        return;
    }
    ls = linestart(at); le = lineend(at);
    if (le - ls > MAXL) return;
    n = (int)(le - ls); _fmemcpy(ln, buf + ls, n);
    if (!toggle_line(ln, &n, 0)) { setmsg("No checkbox on this line.", 0); update_status(); return; }
    buf_delete(ls, le);
    buf_insert(ls, ln, n);
    save_now();
    layout_view();
    jlog("CHECK ", nd[cur].title);
}

/* ---------------------------------------------------------------- */
/* view window                                                       */
static unsigned hover = NOPOS;

/* move the view cursor (a row) by d rows, scrolling to keep it visible */
static void cursor_move(int d)
{
    int r, vis = view_height() / lineH;
    if (cur <= 0 || nrows == 0) return;
    r = row_of(vla != NOPOS ? vla : vcur);
    if (r < toprow || r >= toprow + vis) r = (d > 0) ? toprow : toprow + vis - 1;   /* cursor scrolled away */
    r += d;
    if (r < 0) r = 0;
    if (r >= nrows) r = nrows - 1;
    vcur = rows[r].s;
    vla = vlb = NOPOS;
    ensure_visible(vcur);
}

LRESULT CALLBACK EXPORT ViewProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    long off;
    int onchk, old;
    unsigned a, b;
    switch (m) {
    case WM_PAINT:
        dc = BeginPaint(hw, &ps);
        paint_view(dc, &ps.rcPaint);
        EndPaint(hw, &ps);
        return 0;
    case WM_SIZE:
        if (rows) {
            unsigned keep = (nrows && toprow < nrows) ? rows[toprow].s : 0;
            layout_view();
            toprow = row_of(keep);
            set_scroll();
        }
        return 0;
    case WM_VSCROLL:
        old = toprow;
        switch (wp) {
        case SB_LINEUP: toprow--; break;
        case SB_LINEDOWN: toprow++; break;
        case SB_PAGEUP: toprow -= view_height() / lineH - 1; break;
        case SB_PAGEDOWN: toprow += view_height() / lineH - 1; break;
        case SB_THUMBPOSITION: case SB_THUMBTRACK: toprow = LOWORD(lp); break;
        case SB_TOP: toprow = 0; break;
        case SB_BOTTOM: toprow = nrows; break;
        }
        set_scroll();
        if (toprow != old) InvalidateRect(hw, NULL, TRUE);
        return 0;
    case WM_SETFOCUS:
        focus = 1;
        InvalidateRect(hw, NULL, FALSE);
        update_status();
        return 0;
    case WM_KILLFOCUS:
        InvalidateRect(hw, NULL, FALSE);
        return 0;
    case WM_KEYDOWN:
        msg[0] = 0;
        switch (wp) {
        case VK_UP: cursor_move(-1); break;
        case VK_DOWN: cursor_move(1); break;
        case VK_PRIOR: cursor_move(-(view_height() / lineH - 1)); break;
        case VK_NEXT: cursor_move(view_height() / lineH - 1); break;
        case VK_HOME: cursor_move(-MAXROWS); break;
        case VK_END: cursor_move(MAXROWS); break;
        case VK_RIGHT: next_link(1); break;
        case VK_LEFT: next_link(-1); break;
        case VK_RETURN: follow_link(); break;
        case VK_BACK: go_hist(-1); break;
        case VK_INSERT: enter_edit(vla != NOPOS ? vla : (nrows ? rows[toprow].s : 0)); break;
        case VK_ESCAPE: vla = vlb = hla = hlb = NOPOS; InvalidateRect(hw, NULL, TRUE); break;
        default: return DefWindowProc(hw, m, wp, lp);
        }
        update_status();
        return 0;
    case WM_CHAR:
        if (wp == 'e' || wp == 'E' || wp == 'i' || wp == 'I') enter_edit(vla != NOPOS ? vla : (nrows ? rows[toprow].s : 0));
        else if (wp == ' ') toggle_check(vla != NOPOS ? vla : vcur);
        else if (wp > ' ' && wp < 256) { setmsg("View mode - press F2 or E to edit.", 0); update_status(); }
        return 0;
    case WM_LBUTTONDOWN:
        SetFocus(hw);
        msg[0] = 0;
        off = hit_test(LOWORD(lp), HIWORD(lp), &onchk);
        if (off < 0) { vla = vlb = NOPOS; InvalidateRect(hw, NULL, TRUE); update_status(); return 0; }
        vcur = (unsigned)off;
        if (onchk) { toggle_check(vcur); update_status(); return 0; }
        if (link_span(vcur, &a, &b)) {
            vla = a; vlb = b;
            InvalidateRect(hw, NULL, TRUE);
            if (wp & MK_CONTROL) { follow_target(tbuf); return 0; }
            setmsg("Link: ", tbuf);
            strcat(msg, "  (double-click to follow)");
        } else { vla = vlb = NOPOS; InvalidateRect(hw, NULL, TRUE); }
        update_status();
        return 0;
    case WM_LBUTTONDBLCLK:
        off = hit_test(LOWORD(lp), HIWORD(lp), &onchk);
        if (off >= 0 && !onchk && link_span((unsigned)off, &a, &b)) { vla = a; vlb = b; follow_target(tbuf); }
        return 0;
    case WM_MOUSEMOVE:
        off = hit_test(LOWORD(lp), HIWORD(lp), &onchk);
        if (off >= 0 && link_span((unsigned)off, &a, &b)) {
            if (hover != a) {
                hover = a;
                setmsg("Link: ", tbuf); strcat(msg, "  (double-click or Ctrl+click to follow)");
                update_status();
            }
        } else if (hover != NOPOS) { hover = NOPOS; msg[0] = 0; update_status(); }
        return 0;
    }
    return DefWindowProc(hw, m, wp, lp);
}

/* edit control subclass: Esc leaves edit mode, Enter continues lists */
static void edit_enter(void)
{
    unsigned n = edit_text(), pos, ls, le, p;
    DWORD sel = SendMessage(hEdit, EM_GETSEL, 0, 0L);
    char ind[100];
    int col = 0, pre = 0;
    pos = LOWORD(sel);
    if (HIWORD(sel) != pos) { SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)"\r\n"); return; }
    ls = pos; while (ls > 0 && sbuf[ls - 1] != '\n') ls--;
    le = pos; while (le < n && sbuf[le] != '\r' && sbuf[le] != '\n') le++;
    ind[col++] = '\r'; ind[col++] = '\n';
    for (p = ls; p < pos && col < 80 && sbuf[p] == ' '; p++) ind[col++] = ' ';
    if (p + 1 < le && sbuf[p] == '*' && sbuf[p + 1] == ' ') { pre = 2; ind[col++] = '*'; ind[col++] = ' '; }
    else if (p + 3 <= le && sbuf[p] == '[' && sbuf[p + 2] == ']' && (p + 3 == le || sbuf[p + 3] == ' ')) {
        pre = (p + 3 == le) ? 3 : 4;
        ind[col++] = '['; ind[col++] = ' '; ind[col++] = ']'; ind[col++] = ' ';
    }
    ind[col] = 0;
    if (pre && p + pre >= le && pos == le) {
        SendMessage(hEdit, EM_SETSEL, 0, MAKELONG(p, le));
        SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)"");
        return;
    }
    SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)ind);
}

LRESULT CALLBACK EXPORT EditSub(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) { PostMessage(hMain, WM_COMMAND, CM_VIEWESC, 0L); return 0; }
    if (m == WM_CHAR && wp == 27) return 0;
    if (m == WM_CHAR && wp == '\r') { edit_enter(); return 0; }
    if (m == WM_SETFOCUS) { focus = 1; }
    return CallWindowProc(oldEditProc, hw, m, wp, lp);
}

/* ---------------------------------------------------------------- */
/* Index pane: owner-drawn list box with tree lines                  */
static void build_vis(void)
{
    int n = nd[ROOT].child;
    nvis = 0;
    while (n > 0 && nvis < MAXN) {
        vis[nvis++] = n;
        if ((nd[n].flags & F_OPEN) && nd[n].child >= 0) { n = nd[n].child; continue; }
        while (n > 0 && nd[n].next < 0) n = nd[n].parent;
        if (n <= 0) break;
        n = nd[n].next;
    }
}

static int vis_index(int n)
{
    int i;
    for (i = 0; i < nvis; i++) if (vis[i] == n) return i;
    return -1;
}

static void rebuild_index(void)
{
    int i, top, si;
    if (!hIndex) return;
    build_vis();
    if (tsel > 0 && (nd[tsel].flags & F_USED)) {
        while ((si = vis_index(tsel)) < 0 && nd[tsel].parent > 0) tsel = nd[tsel].parent;
    } else si = -1;
    if (si < 0) { tsel = nvis ? vis[0] : -1; si = 0; }
    top = (int)SendMessage(hIndex, LB_GETTOPINDEX, 0, 0L);
    SendMessage(hIndex, WM_SETREDRAW, FALSE, 0L);
    SendMessage(hIndex, LB_RESETCONTENT, 0, 0L);
    for (i = 0; i < nvis; i++) SendMessage(hIndex, LB_ADDSTRING, 0, (LPARAM)(long)vis[i]);
    if (top > 0 && top < nvis) SendMessage(hIndex, LB_SETTOPINDEX, top, 0L);
    if (nvis) SendMessage(hIndex, LB_SETCURSEL, si, 0L);
    SendMessage(hIndex, WM_SETREDRAW, TRUE, 0L);
    InvalidateRect(hIndex, NULL, TRUE);
}

static int ind_w(void) { return 16 * isc + 3; }

static void dotv(HDC dc, int x, int y1, int y2)
{
    int y;
    for (y = y1 + ((y1 & 1) ? 1 : 0); y < y2; y += 2) SetPixel(dc, x, y, COLOR_GRAYT);
}

static void doth(HDC dc, int x1, int x2, int y)
{
    int x;
    for (x = x1 + ((x1 & 1) ? 1 : 0); x < x2; x += 2) SetPixel(dc, x, y, COLOR_GRAYT);
}

static void draw_index_item(DRAWITEMSTRUCT far *di)
{
    HDC dc = di->hDC;
    RECT rc = di->rcItem, tr;
    int n, d, k, a[MAXDEPTH + 4], x, cy, iw = ind_w(), ix, tx, sel;
    DWORD ext;
    HFONT of;
    if (di->itemID == (UINT)-1) return;
    n = (int)di->itemData;
    if (n <= 0 || n >= MAXN) return;
    fillrect(dc, &rc, GetSysColor(COLOR_WINDOW));
    d = depth(n) - 1;
    if (d > MAXDEPTH + 2) d = MAXDEPTH + 2;
    for (k = d, x = n; k >= 0 && x > 0; k--) { a[k] = x; x = nd[x].parent; }
    cy = (rc.top + rc.bottom) / 2;
    for (k = 0; k < d; k++)
        if (nd[a[k]].next >= 0) dotv(dc, rc.left + k * iw + iw / 2 + 2, rc.top, rc.bottom);
    x = rc.left + d * iw + iw / 2 + 2;
    if (!(d == 0 && n == nd[ROOT].child)) dotv(dc, x, rc.top, cy);
    if (nd[n].next >= 0) dotv(dc, x, cy, rc.bottom);
    doth(dc, x, x + iw / 2 + 2, cy);
    if (nd[n].child >= 0) {
        RECT b;
        int h = 4 + isc;
        b.left = x - h; b.right = x + h + 1; b.top = cy - h; b.bottom = cy + h + 1;
        fillrect(dc, &b, RGB(255, 255, 255));
        FrameRect(dc, &b, GetStockObject(BLACK_BRUSH));
        hline(dc, x - h + 2, x + h - 1, cy, RGB(0, 0, 0));
        if (!(nd[n].flags & F_OPEN)) vline(dc, x, cy - h + 2, cy + h - 1, RGB(0, 0, 0));
    }
    ix = rc.left + (d + 1) * iw + 2;
    draw_image(dc, nd[n].child >= 0 ? ((nd[n].flags & F_OPEN) ? 7 : 6) : 8, ix, cy - 8 * isc);
    tx = ix + 16 * isc + 4;
    of = SelectObject(dc, fnt[n == cur ? 1 : 0]);
    ext = GetTextExtent(dc, nd[n].title, strlen(nd[n].title));
    sel = (di->itemState & ODS_SELECTED) != 0;
    tr.left = tx - 2; tr.right = tx + LOWORD(ext) + 2; tr.top = rc.top + 1; tr.bottom = rc.bottom - 1;
    if (sel) fillrect(dc, &tr, GetSysColor(COLOR_HIGHLIGHT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(sel ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    TextOut(dc, tx, cy - HIWORD(ext) / 2, nd[n].title, strlen(nd[n].title));
    if ((di->itemState & ODS_FOCUS) && GetFocus() == hIndex) DrawFocusRect(dc, &tr);
    SelectObject(dc, of);
}

static int expander_hit(int idx, int px)
{
    int n, x, iw = ind_w();
    if (idx < 0 || idx >= nvis) return 0;
    n = vis[idx];
    if (nd[n].child < 0) return 0;
    x = (depth(n) - 1) * iw + iw / 2 + 2;
    return px >= x - 7 && px <= x + 7;
}

static void toggle_open(int n)
{
    if (n > 0 && nd[n].child >= 0) { nd[n].flags ^= F_OPEN; tsel = n; rebuild_index(); }
}

LRESULT CALLBACK EXPORT ListSub(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    LRESULT r;
    int idx;
    if (m == WM_LBUTTONDOWN) {
        idx = (int)SendMessage(hw, LB_GETTOPINDEX, 0, 0L) + HIWORD(lp) / itemH;
        if (expander_hit(idx, LOWORD(lp))) { SetFocus(hw); focus = 0; toggle_open(vis[idx]); return 0; }
        listclick = 1;
    }
    if (m == WM_LBUTTONUP) {
        r = CallWindowProc(oldListProc, hw, m, wp, lp);
        if (listclick) {
            listclick = 0;
            idx = (int)SendMessage(hw, LB_GETCURSEL, 0, 0L);
            if (idx >= 0 && idx < nvis) { tsel = vis[idx]; if (tsel != cur) open_page(tsel, 1); }
        }
        return r;
    }
    if (m == WM_SETFOCUS) { focus = 0; update_status(); }
    return CallWindowProc(oldListProc, hw, m, wp, lp);
}

static int index_key(int vk)
{
    int i = (int)SendMessage(hIndex, LB_GETCURSEL, 0, 0L), n, j;
    if (nvis == 0 || i < 0 || i >= nvis) return -1;
    n = vis[i];
    switch (vk) {
    case VK_RETURN: if (open_page(n, 1)) focus_page(); return -2;
    case VK_SPACE: open_page(n, 1); return -2;
    case VK_RIGHT: case VK_ADD:
        if (nd[n].child >= 0) {
            if (!(nd[n].flags & F_OPEN)) toggle_open(n);
            else if (vk == VK_RIGHT) { tsel = nd[n].child; rebuild_index(); }
        }
        return -2;
    case VK_LEFT: case VK_SUBTRACT:
        if (nd[n].child >= 0 && (nd[n].flags & F_OPEN)) toggle_open(n);
        else if (nd[n].parent > 0) { tsel = nd[n].parent; if (vk == VK_SUBTRACT) nd[tsel].flags &= ~F_OPEN; rebuild_index(); }
        return -2;
    case VK_MULTIPLY:
        for (j = n; j > 0; j = dfs_next(j)) { if (j != n && !isancestor(n, j)) break; nd[j].flags |= F_OPEN; }
        tsel = n; rebuild_index();
        return -2;
    case VK_DELETE: do_command(CM_DELETE); return -2;
    case VK_BACK: do_command(CM_BACK); return -2;
    }
    return -1;
}

static int index_char(int ch)
{
    int i = (int)SendMessage(hIndex, LB_GETCURSEL, 0, 0L), j, n;
    if (ch <= ' ' || ch >= 256 || nvis == 0) return -2;
    if (i < 0) i = 0;
    for (j = 1; j <= nvis; j++) {
        n = vis[(i + j) % nvis];
        if (upc((unsigned char)nd[n].title[0]) == upc(ch)) { tsel = n; return (i + j) % nvis; }
    }
    return -2;
}

/* ---------------------------------------------------------------- */
/* tool bar                                                          */
typedef struct { int cmd, img, gap; char *hint; } TBTN;
static TBTN tb[] = {
    { CM_BACK, 0, 0, "Back to the previous page (Alt+Left)" },
    { CM_FWD, 1, 0, "Forward (Alt+Right)" },
    { CM_NEWPAGE, 2, 1, "New page (Ctrl+N)" },
    { CM_SAVE, 3, 0, "Save the page (Ctrl+S)" },
    { CM_SEARCH, 4, 1, "Search the notebook (Ctrl+F)" },
    { CM_TODAY, 5, 1, "Today's journal page (Alt+D)" } };
#define NTB 6
static int tbdown = -1, tbin;

static void tb_rect(int i, RECT *r)
{
    int k, x = 6, bw = 16 * isc + 14, bh = 16 * isc + 10;
    for (k = 0; k <= i; k++) {
        if (tb[k].gap) x += 8;
        if (k == i) break;
        x += bw;
    }
    r->left = x; r->top = 3; r->right = x + bw; r->bottom = 3 + bh;
}

static int tb_height(void) { return 16 * isc + 17; }

static void tb_draw(HDC dc, int i, int down)
{
    RECT r, f;
    COLORREF hi = GetSysColor(COLOR_BTNHIGHLIGHT), sh = GetSysColor(COLOR_BTNSHADOW);
    int s = 16 * isc;
    tb_rect(i, &r);
    f = r; InflateRect(&f, -1, -1);
    fillrect(dc, &f, GetSysColor(COLOR_BTNFACE));
    /* black frame with cut corners */
    hline(dc, r.left + 1, r.right - 1, r.top, RGB(0, 0, 0));
    hline(dc, r.left + 1, r.right - 1, r.bottom - 1, RGB(0, 0, 0));
    vline(dc, r.left, r.top + 1, r.bottom - 1, RGB(0, 0, 0));
    vline(dc, r.right - 1, r.top + 1, r.bottom - 1, RGB(0, 0, 0));
    if (!down) {
        hline(dc, r.left + 1, r.right - 2, r.top + 1, hi); hline(dc, r.left + 1, r.right - 3, r.top + 2, hi);
        vline(dc, r.left + 1, r.top + 1, r.bottom - 2, hi); vline(dc, r.left + 2, r.top + 1, r.bottom - 3, hi);
        hline(dc, r.left + 1, r.right - 1, r.bottom - 2, sh); hline(dc, r.left + 2, r.right - 1, r.bottom - 3, sh);
        vline(dc, r.right - 2, r.top + 1, r.bottom - 1, sh); vline(dc, r.right - 3, r.top + 2, r.bottom - 1, sh);
        draw_image(dc, tb[i].img, r.left + (r.right - r.left - s) / 2, r.top + (r.bottom - r.top - s) / 2);
    } else {
        hline(dc, r.left + 1, r.right - 1, r.top + 1, sh);
        vline(dc, r.left + 1, r.top + 1, r.bottom - 1, sh);
        draw_image(dc, tb[i].img, r.left + (r.right - r.left - s) / 2 + 1, r.top + (r.bottom - r.top - s) / 2 + 1);
    }
}

static int tb_hit(int x, int y)
{
    int i;
    RECT r;
    POINT pt;
    pt.x = x; pt.y = y;
    for (i = 0; i < NTB; i++) { tb_rect(i, &r); if (PtInRect(&r, pt)) return i; }
    return -1;
}

LRESULT CALLBACK EXPORT ToolProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    RECT r;
    int i;
    switch (m) {
    case WM_PAINT:
        dc = BeginPaint(hw, &ps);
        GetClientRect(hw, &r);
        fillrect(dc, &r, GetSysColor(COLOR_BTNFACE));
        hline(dc, 0, r.right, 0, GetSysColor(COLOR_BTNHIGHLIGHT));
        hline(dc, 0, r.right, r.bottom - 1, RGB(0, 0, 0));
        hline(dc, 0, r.right, r.bottom - 2, GetSysColor(COLOR_BTNSHADOW));
        for (i = 0; i < NTB; i++) tb_draw(dc, i, i == tbdown && tbin);
        EndPaint(hw, &ps);
        return 0;
    case WM_LBUTTONDOWN:
        i = tb_hit(LOWORD(lp), HIWORD(lp));
        if (i >= 0) {
            tbdown = i; tbin = 1; SetCapture(hw);
            dc = GetDC(hw); tb_draw(dc, i, 1); ReleaseDC(hw, dc);
            setmsg(tb[i].hint, 0); update_status();
        }
        return 0;
    case WM_MOUSEMOVE:
        if (tbdown >= 0) {
            int in = (tb_hit(LOWORD(lp), HIWORD(lp)) == tbdown);
            if (in != tbin) { tbin = in; dc = GetDC(hw); tb_draw(dc, tbdown, in); ReleaseDC(hw, dc); }
        }
        return 0;
    case WM_LBUTTONUP:
        if (tbdown >= 0) {
            i = tbdown; tbdown = -1;
            ReleaseCapture();
            dc = GetDC(hw); tb_draw(dc, i, 0); ReleaseDC(hw, dc);
            if (tbin) PostMessage(hMain, WM_COMMAND, tb[i].cmd, 0L);
        }
        return 0;
    }
    return DefWindowProc(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- */
/* status bar                                                        */
static int sb_height(void) { return uiH + 10; }

static void sb_pane(HDC dc, int x1, int x2, int h, char *t, int center)
{
    RECT r;
    DWORD e;
    r.left = x1; r.right = x2; r.top = 4; r.bottom = h - 3;
    frame3d(dc, &r, 1, 1);
    InflateRect(&r, -2, -1);
    e = GetTextExtent(dc, t, strlen(t));
    ExtTextOut(dc, center && (int)LOWORD(e) < r.right - r.left ? (r.left + r.right - (int)LOWORD(e)) / 2 : r.left + 4,
               (r.top + r.bottom - (int)HIWORD(e)) / 2, ETO_CLIPPED, &r, t, strlen(t), NULL);
}

LRESULT CALLBACK EXPORT StatusProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    RECT r;
    HFONT of;
    char pg[40];
    int w, x1, x2, x3;
    if (m == WM_PAINT) {
        dc = BeginPaint(hw, &ps);
        GetClientRect(hw, &r);
        fillrect(dc, &r, GetSysColor(COLOR_BTNFACE));
        hline(dc, 0, r.right, 0, GetSysColor(COLOR_BTNSHADOW));
        hline(dc, 0, r.right, 1, GetSysColor(COLOR_BTNHIGHLIGHT));
        of = SelectObject(dc, fUI);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        w = r.right - 8;
        x1 = 4 + MulDiv(w, 23, 100); x2 = 4 + MulDiv(w, 50, 100); x3 = 4 + MulDiv(w, 77, 100);
        if (cur > 0) { strcpy(pg, "Page "); strcat(pg, fmtn(page_index(cur))); strcat(pg, " of "); strcat(pg, fmtn(npages())); }
        else strcpy(pg, "No page");
        if (msg[0]) sb_pane(dc, 4, x2 - 2, r.bottom, msg, 0);
        else {
            sb_pane(dc, 4, x1 - 2, r.bottom, editmode ? "Edit mode" : (oemraw && cur > 0 ? "View mode (DOS)" : "View mode"), 1);
            sb_pane(dc, x1 + 2, x2 - 2, r.bottom, pg, 1);
        }
        sb_pane(dc, x2 + 2, x3 - 2, r.bottom, cur <= 0 ? "" : is_modified() ? "Modified" : "Saved", 1);
        sb_pane(dc, x3 + 2, r.right - 4, r.bottom, "F1 Help", 1);
        SelectObject(dc, of);
        EndPaint(hw, &ps);
        return 0;
    }
    return DefWindowProc(hw, m, wp, lp);
}

static int last_mod = -1;
static void update_status(void)
{
    if (hStatus) InvalidateRect(hStatus, NULL, TRUE);
    last_mod = is_modified();
}

static void update_all(void)
{
    rebuild_index();
    layout_view();
    update_status();
}

/* ---------------------------------------------------------------- */
/* dialogs                                                           */
static int run_dialog(int id, FARPROC proc, HWND owner)
{
    FARPROC fp = MakeProcInstance(proc, hInst);
    int r = DialogBox(hInst, MAKEINTRESOURCE(id), owner ? owner : hMain, (DLGPROC)fp);
    FreeProcInstance(fp);
    return r;
}

static void center_dialog(HWND d)
{
    RECT rd, rp;
    HWND p = GetParent(d);
    int x, y, sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    GetWindowRect(d, &rd);
    if (p && IsWindowVisible(p)) GetWindowRect(p, &rp);
    else { rp.left = 0; rp.top = 0; rp.right = sx; rp.bottom = sy; }
    x = (rp.left + rp.right - (rd.right - rd.left)) / 2;
    y = (rp.top + rp.bottom - (rd.bottom - rd.top)) / 3;
    if (x + rd.right - rd.left > sx) x = sx - (rd.right - rd.left);
    if (y + rd.bottom - rd.top > sy) y = sy - (rd.bottom - rd.top);
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(d, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

/* --- one line of text */
static char *in_title, *in_prompt, *in_buf;
static int in_max;

BOOL CALLBACK EXPORT InputProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    (void)lp;
    if (m == WM_INITDIALOG) {
        SetWindowText(d, in_title);
        SetDlgItemText(d, IDC_PROMPT, in_prompt);
        SetDlgItemText(d, IDC_EDIT, in_buf);
        SendDlgItemMessage(d, IDC_EDIT, EM_LIMITTEXT, in_max, 0L);
        SendDlgItemMessage(d, IDC_EDIT, EM_SETSEL, 0, MAKELONG(0, 0x7FFF));
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        if (wp == IDOK) { GetDlgItemText(d, IDC_EDIT, in_buf, in_max + 1); EndDialog(d, 1); return TRUE; }
        if (wp == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}

static int ask_text_o(HWND owner, char *title, char *prompt, char *b, int max)
{
    int r;
    in_title = title; in_prompt = prompt; in_buf = b; in_max = max;
    r = run_dialog(IDD_INPUT, (FARPROC)InputProc, owner) == 1;
    if (r) { jlog("INPUT ", b); }
    return r;
}

static int ask_text(char *title, char *prompt, char *b, int max)
{
    return ask_text_o(hMain, title, prompt, b, max);
}

/* --- directory picker (works with the Windows 3.1 KERNEL/USER only) */
static char dp_path[80];

static void dp_fill(HWND d)
{
    struct find_t ft;
    char p[90];
    HWND lb = GetDlgItem(d, IDC_DIRS), cb = GetDlgItem(d, IDC_DRIVES);
    int i, k, sel = 0;
    char t[20];
    SetDlgItemText(d, IDC_CURDIR, dp_path);
    SendMessage(lb, WM_SETREDRAW, FALSE, 0L);
    SendMessage(lb, LB_RESETCONTENT, 0, 0L);
    if (strlen(dp_path) > 3) SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)"..");
    strcpy(p, dp_path); addsep(p); strcat(p, "*.*");
    if (_dos_findfirst(p, _A_SUBDIR | _A_HIDDEN | _A_SYSTEM, &ft) == 0) {
        do {
            if (!(ft.attrib & _A_SUBDIR) || ft.name[0] == '.') continue;
            SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)ft.name);
        } while (_dos_findnext(&ft) == 0);
    }
    SendMessage(lb, WM_SETREDRAW, TRUE, 0L);
    InvalidateRect(lb, NULL, TRUE);
    /* drives */
    if (SendMessage(cb, CB_GETCOUNT, 0, 0L) == 0) {
        for (i = 0; i < 26; i++) {
            k = GetDriveType(i);
            if (!k) continue;
            t[0] = (char)('A' + i); t[1] = ':'; t[2] = 0;
            strcat(t, k == DRIVE_REMOVABLE ? "  (removable)" : k == DRIVE_REMOTE ? "  (network)" : "");
            SendMessage(cb, CB_ADDSTRING, 0, (LPARAM)(char far *)t);
        }
    }
    k = (int)SendMessage(cb, CB_GETCOUNT, 0, 0L);
    for (i = 0; i < k; i++) {
        SendMessage(cb, CB_GETLBTEXT, i, (LPARAM)(char far *)t);
        if (t[0] == dp_path[0]) sel = i;
    }
    SendMessage(cb, CB_SETCURSEL, sel, 0L);
}

BOOL CALLBACK EXPORT DirProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    char t[90], nm[20], np[80];
    int i, l;
    if (m == WM_INITDIALOG) { dp_fill(d); center_dialog(d); return TRUE; }
    if (m != WM_COMMAND) return FALSE;
    switch (wp) {
    case IDC_DIRS:
        if (HIWORD(lp) != LBN_DBLCLK) return FALSE;
        i = (int)SendDlgItemMessage(d, IDC_DIRS, LB_GETCURSEL, 0, 0L);
        if (i < 0) return TRUE;
        SendDlgItemMessage(d, IDC_DIRS, LB_GETTEXT, i, (LPARAM)(char far *)nm);
        strcpy(t, dp_path);
        if (strcmp(nm, "..") == 0) {
            l = strlen(t);
            while (l > 3 && t[l - 1] != '\\') l--;
            if (l > 3) l--;
            t[l] = 0;
        } else { addsep(t); strcat(t, nm); }
        if (strlen(t) > 50) { ui_error("Path too long (at most 50 characters).", 0); return TRUE; }
        if (!direxists(t)) { ui_error("Cannot open the directory:", t); return TRUE; }
        strcpy(dp_path, t);
        dp_fill(d);
        return TRUE;
    case IDC_DRIVES:
        if (HIWORD(lp) != CBN_SELCHANGE) return FALSE;
        i = (int)SendDlgItemMessage(d, IDC_DRIVES, CB_GETCURSEL, 0, 0L);
        if (i < 0) return TRUE;
        SendDlgItemMessage(d, IDC_DRIVES, CB_GETLBTEXT, i, (LPARAM)(char far *)t);
        t[2] = '\\'; t[3] = 0;
        if (!direxists(t) || !fullpath_(t, np)) {
            ui_error("The drive is not ready:", t);
        } else {
            if (np[0] != dp_path[0] || 1) {
                char c[80];
                if (_getdcwd(t[0] - 'A' + 1, c, sizeof(c)) && direxists(c) && strlen(c) <= 50) { strupr_(c); strcpy(dp_path, c); }
                else strcpy(dp_path, t);
            }
        }
        dp_fill(d);
        return TRUE;
    case IDC_MKDIR:
        nm[0] = 0;
        if (!ask_text_o(d, "New Directory", "Name of the new directory (DOS 8.3 name):", nm, 12)) return TRUE;
        strcpy(t, dp_path); addsep(t); strcat(t, nm);
        if (!fullpath_(t, np)) { ui_error(pverr, t); return TRUE; }
        if (!direxists(np) && !mkdirs(np)) { ui_error("Unable to create the directory", np); return TRUE; }
        strcpy(dp_path, np);
        dp_fill(d);
        return TRUE;
    case IDOK: EndDialog(d, 1); return TRUE;
    case IDCANCEL: EndDialog(d, 0); return TRUE;
    }
    return FALSE;
}

/* browse from the path in edit control id of dialog d */
static void browse(HWND d, int id)
{
    char t[80], np[80];
    GetDlgItemText(d, id, t, sizeof(t));
    if (fullpath_(t, np) && direxists(np)) strcpy(dp_path, np);
    else if (fullpath_(t, np)) {
        int l = strlen(np);           /* closest existing parent */
        while (l > 3) {
            while (l > 3 && np[l - 1] != '\\') l--;
            if (l > 3) l--;
            np[l] = 0;
            if (direxists(np)) break;
        }
        strcpy(dp_path, direxists(np) ? np : "C:\\");
    } else strcpy(dp_path, root[0] ? root : "C:\\");
    if (run_dialog(IDD_DIRPICK, (FARPROC)DirProc, d) == 1) {
        SetDlgItemText(d, id, dp_path);
        jlog("BROWSE ", dp_path);
    }
}

/* --- New Notebook */
static char nbpath[64], nbtitle[TITLEN + 1];

BOOL CALLBACK EXPORT NewNbProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    (void)lp;
    if (m == WM_INITDIALOG) {
        SetDlgItemText(d, IDC_EDIT, nbpath);
        SetDlgItemText(d, IDC_EDIT2, nbtitle);
        SendDlgItemMessage(d, IDC_EDIT, EM_LIMITTEXT, 60, 0L);
        SendDlgItemMessage(d, IDC_EDIT2, EM_LIMITTEXT, TITLEN, 0L);
        SendDlgItemMessage(d, IDC_EDIT, EM_SETSEL, 0, MAKELONG(0, 0x7FFF));
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        if (wp == IDC_BROWSE) { browse(d, IDC_EDIT); return TRUE; }
        if (wp == IDOK) {
            GetDlgItemText(d, IDC_EDIT, nbpath, sizeof(nbpath));
            GetDlgItemText(d, IDC_EDIT2, nbtitle, sizeof(nbtitle));
            EndDialog(d, 1); return TRUE;
        }
        if (wp == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}

/* --- Open Notebook */
static char obpath[70];

BOOL CALLBACK EXPORT OpenNbProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    int i;
    if (m == WM_INITDIALOG) {
        SetDlgItemText(d, IDC_EDIT, obpath);
        SendDlgItemMessage(d, IDC_EDIT, EM_LIMITTEXT, 60, 0L);
        SendDlgItemMessage(d, IDC_EDIT, EM_SETSEL, 0, MAKELONG(0, 0x7FFF));
        for (i = 0; i < nrecent; i++) SendDlgItemMessage(d, IDC_LIST, LB_ADDSTRING, 0, (LPARAM)(char far *)recent[i]);
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        if (wp == IDC_BROWSE) { browse(d, IDC_EDIT); return TRUE; }
        if (wp == IDC_LIST) {
            i = (int)SendDlgItemMessage(d, IDC_LIST, LB_GETCURSEL, 0, 0L);
            if (i >= 0 && i < nrecent) SetDlgItemText(d, IDC_EDIT, recent[i]);
            if (HIWORD(lp) == LBN_DBLCLK && i >= 0) { GetDlgItemText(d, IDC_EDIT, obpath, sizeof(obpath)); EndDialog(d, 1); }
            return TRUE;
        }
        if (wp == IDOK) { GetDlgItemText(d, IDC_EDIT, obpath, sizeof(obpath)); EndDialog(d, 1); return TRUE; }
        if (wp == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}

/* --- list (search results, backlinks, move target) */
static char *ls_title, *ls_head;
static int ls_cnt, ls_sel;
static char *(*ls_get)(int);
static char itembuf[120];

BOOL CALLBACK EXPORT ListProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    int i, ts;
    if (m == WM_INITDIALOG) {
        SetWindowText(d, ls_title);
        SetDlgItemText(d, IDC_HEAD, ls_head);
        if (ls_title[0] == 'M') SetDlgItemText(d, IDOK, "&Move");
        ts = 100;
        SendDlgItemMessage(d, IDC_LIST, LB_SETTABSTOPS, 1, (LPARAM)(int far *)&ts);
        SendDlgItemMessage(d, IDC_LIST, WM_SETREDRAW, FALSE, 0L);
        for (i = 0; i < ls_cnt; i++) SendDlgItemMessage(d, IDC_LIST, LB_ADDSTRING, 0, (LPARAM)(char far *)ls_get(i));
        SendDlgItemMessage(d, IDC_LIST, WM_SETREDRAW, TRUE, 0L);
        SendDlgItemMessage(d, IDC_LIST, LB_SETCURSEL, ls_sel, 0L);
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND) {
        if ((wp == IDC_LIST && HIWORD(lp) == LBN_DBLCLK) || wp == IDOK) {
            i = (int)SendDlgItemMessage(d, IDC_LIST, LB_GETCURSEL, 0, 0L);
            EndDialog(d, i < 0 ? -1 : i);
            return TRUE;
        }
        if (wp == IDCANCEL) { EndDialog(d, -1); return TRUE; }
    }
    return FALSE;
}

static int list_dialog(char *title, char *head, int cnt, char *(*get)(int), int sel)
{
    int r;
    ls_title = title; ls_head = head; ls_cnt = cnt; ls_get = get; ls_sel = sel;
    r = run_dialog(IDD_LIST, (FARPROC)ListProc, hMain);
    { char t[80]; strcpy(t, title); strcat(t, " -> "); strcat(t, r < 0 ? "cancel" : fmtn(r)); jlog("LIST ", t); }
    return r;
}

static char *res_item(int i)
{
    strcpy(itembuf, nd[res[i].node].title);
    strcat(itembuf, "\t");
    strcat(itembuf, res[i].snip);
    return itembuf;
}

static char *mv_item(int i)
{
    int d, n = mvlist[i];
    itembuf[0] = 0;
    if (n == ROOT) { strcpy(itembuf, "(top level of the notebook)"); return itembuf; }
    for (d = depth(n); d > 1; d--) strcat(itembuf, "    ");
    strcat(itembuf, nd[n].title);
    return itembuf;
}

/* --- About */
BOOL CALLBACK EXPORT AboutProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    char t[200];
    DWORD fl = GetWinFlags();
    (void)lp;
    if (m == WM_INITDIALOG) {
        strcpy(t, "Notebook: "); strcat(t, root[0] ? root : "(none)");
        strcat(t, "\nPages: "); strcat(t, fmtn(npages()));
        strcat(t, "\nWindows mode: ");
        strcat(t, (fl & WF_ENHANCED) ? "386 Enhanced" : (fl & WF_STANDARD) ? "Standard" : "Real");
        strcat(t, "\nFree memory: "); strcat(t, fmtn((unsigned)(GetFreeSpace(0) / 1024L))); strcat(t, " KB");
        SetDlgItemText(d, IDC_ABOUTNB, t);
        {   /* name and organization typed into Setup */
            char nm[52], org[52];
            GetPrivateProfileString("Setup", "Name", "", nm, sizeof(nm), "JOTINATR.INI");
            GetPrivateProfileString("Setup", "Organization", "", org, sizeof(org), "JOTINATR.INI");
            if (nm[0]) { strcpy(t, "Licensed to: "); strcat(t, nm); if (org[0]) { strcat(t, "\n"); strcat(t, org); } }
            else strcpy(t, "Licensed to: (not installed with Setup)");
            SetDlgItemText(d, IDC_ABOUTUSER, t);
        }
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND && (wp == IDOK || wp == IDCANCEL)) { EndDialog(d, 1); return TRUE; }
    return FALSE;
}

/* --- Keys */
static char *helptext[] = {
    "Jotinator for Windows - Notes Wiki System",
    "",
    "WINDOW     left = Index (page tree), right = the page.",
    "           Tab or F6 switches between them.",
    "",
    "INDEX      Up/Down/PgUp/PgDn/Home/End  select a page",
    "           click or Enter = open   Space = open, stay in Index",
    "           Right or +  expand      Left or -  collapse / parent",
    "           *  expand all below     Del  delete page",
    "           a letter jumps to the next page starting with it",
    "           click a [+]/[-] box or double-click to expand/collapse",
    "PAGE VIEW  Up/Down/PgUp/PgDn/Home/End  scroll",
    "           Left/Right  previous/next link   Enter  follow it",
    "           double-click or Ctrl+click a [[link]] to follow it",
    "           click a checkbox (or Space) toggles it and saves",
    "           F2, E or Ins = edit    Backspace = back",
    "PAGE EDIT  type normally;  F2 or Esc = back to view",
    "           Ctrl+Enter follow link   Ctrl+T checkbox",
    "           Ctrl+L insert link       Ctrl+D insert date",
    "           Ctrl+X/C/V cut/copy/paste   Ctrl+Z undo",
    "ANYWHERE   Ctrl+S save   Ctrl+N new page   Ctrl+P new subpage",
    "           Ctrl+R rename   Ctrl+F search notebook   Ctrl+G find",
    "           F3 find next   Ctrl+B backlinks   F5 rescan notebook",
    "           Alt+Left/Right back/forward   Alt+Up parent page",
    "           Alt+Home home page   Alt+D today's journal page",
    "           Alt+N new notebook   Ctrl+O open notebook",
    "           Alt+1..Alt+4 recent notebooks   Alt+X or Ctrl+Q exit",
    "",
    "MARKUP     = Heading =        first line = page title",
    "           **bold**  __highlight__",
    "           * bullet item      [ ] open task  [*] done  [x] dropped",
    "           [[Page]]           link to a sibling (or any ancestor's",
    "                              child, searched upward)",
    "           [[Parent:Child]]   hierarchical link",
    "           [[:Top:Page]]      absolute link from the notebook root",
    "           [[+Sub]]           link to a subpage of this page",
    "           [[Page|label]]     link with a label",
    "           Links to pages that do not exist yet are purple;",
    "           following one creates the page.",
    "",
    "FILES      Each page is NAME.TXT (plain DOS text); its subpages",
    "           live in the directory NAME\\ beside it.  Titles map",
    "           to 8.3 names automatically (collisions get ~1, ~2..).",
    "           The same notebook works with the DOS JOTINATR.EXE.",
    "           Start: JOTWIN [/N] [notebook-directory]  (/N: no splash)",
    "           The 4 most recent notebooks are kept in JOTINATR.INI",
    "           in the Windows directory." };

BOOL CALLBACK EXPORT KeysProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    int i, n = sizeof(helptext) / sizeof(helptext[0]);
    unsigned k = 0;
    (void)lp;
    if (m == WM_INITDIALOG) {
        for (i = 0; i < n; i++) { _fstrcpy(sbuf + k, helptext[i]); k += strlen(helptext[i]); sbuf[k++] = '\r'; sbuf[k++] = '\n'; }
        sbuf[k] = 0;
        SendDlgItemMessage(d, IDC_EDIT, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), 0L);
        SetDlgItemText(d, IDC_EDIT, sbuf);
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND && (wp == IDOK || wp == IDCANCEL)) { EndDialog(d, 1); return TRUE; }
    return FALSE;
}

/* --- Welcome (no notebook found) */
static char wl_dflt[20];

BOOL CALLBACK EXPORT WelcomeProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    char t[60];
    (void)lp;
    if (m == WM_INITDIALOG) {
        strcpy(t, "&Use "); strcat(t, wl_dflt);
        SetDlgItemText(d, IDC_W_USE, t);
        strcpy(t, "Use "); strcat(t, wl_dflt); strcat(t, direxists(wl_dflt) ? " - open it" : " - create it");
        SetDlgItemText(d, IDC_NOTE, t);
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND && (wp == IDC_W_NEW || wp == IDC_W_OPEN || wp == IDC_W_USE || wp == IDCANCEL)) {
        EndDialog(d, wp); return TRUE;
    }
    return FALSE;
}

/* ---------------------------------------------------------------- */
/* notebooks                                                         */
static char welcome[] =
    "= Home =\r\n\r\nWelcome to your new Jotinator notebook.\r\n\r\n"
    "* Press F2 to edit this page and F1 for help.\r\n"
    "* Type a link such as [[My First Page]], press Esc, then double-click "
    "the link: the page is created and opened.\r\n"
    "* Ctrl+N creates a page, Ctrl+P a subpage, Alt+D today's journal page.\r\n";

static void rebuild_recent_menu(void)
{
    HMENU hm = GetSubMenu(GetMenu(hMain), 0);
    char t[80];
    int i;
    for (i = 0; i < NRECENT; i++) DeleteMenu(hm, CM_RECENT1 + i, MF_BYCOMMAND);
    for (i = 0; i < nrecent; i++) {
        t[0] = '&'; t[1] = (char)('1' + i); t[2] = ' '; t[3] = 0;
        strcat(t, recent[i]);
        strcat(t, "\tAlt+"); { char k[2]; k[0] = (char)('1' + i); k[1] = 0; strcat(t, k); }
        InsertMenu(hm, 3 + i, MF_BYPOSITION | MF_STRING, CM_RECENT1 + i, t);
    }
    if (nrecent == 0) InsertMenu(hm, 3, MF_BYPOSITION | MF_STRING | MF_GRAYED, CM_RECENT1, "(no recent notebooks)");
}

static void set_title(void)
{
    char t[100];
    strcpy(t, "Jotinator - ");
    strcat(t, root[0] ? root : "(no notebook)");
    SetWindowText(hMain, t);
}

static void switch_notebook(char *np)
{
    int c;
    char t[160];
    drop_edit();
    strcpy(root, np);
    scan_notebook();
    cur = -1; newbuffer();
    hpos = -1; hcnt = 0;
    if (nd[ROOT].child < 0) {
        strcpy(t, root); addsep(t); strcat(t, "HOME.TXT");
        if (writetext(t, welcome)) scan_notebook();
    }
    jlog("NOTEBOOK ", root);
    c = find_home();
    tsel = c;
    if (c > 0) open_page(c, 1);
    else update_all();
    inifail = 0;
    if (recent_add(root) && !ini_save()) inifail = 1;
    rebuild_recent_menu();
    set_title();
    setmsg("Notebook ", root);
    if (inifail) strcat(msg, " (recent list not saved: read-only?)");
    if (treefull) setmsg("Warning: notebook too large, some pages are not shown.", 0);
    update_status();
    { int i; for (i = 0; i < nrecent; i++) { char k[80]; strcpy(k, fmtn(i + 1)); strcat(k, "="); strcat(k, recent[i]); jlog("RECENT ", k); } }
}

static int load_notebook(char *p, int ask)
{
    char np[80], m[100];
    if (!fullpath_(p, np)) { ui_error(pverr, p); return 0; }
    if (!direxists(np)) {
        if (ask) {
            strcpy(m, "Notebook "); strcat(m, np); strcat(m, " does not exist.");
            if (ui_yesno(m, "Create it?", 0) != 0) return 0;
        }
        if (!mkdirs(np)) { ui_error("Unable to create the directory", np); return 0; }
    }
    switch_notebook(np);
    return 1;
}

static void do_openbook(void)
{
    char np[80], m[100];
    strcpy(obpath, root);
    if (run_dialog(IDD_OPENNB, (FARPROC)OpenNbProc, hMain) != 1) return;
    jlog("OPENNB ", obpath);
    if (!fullpath_(obpath, np)) { ui_error(pverr, obpath); return; }
    if (strcmp(np, root) == 0) { setmsg("Already open: ", np); return; }
    if (!direxists(np)) {
        strcpy(m, "Notebook "); strcat(m, np); strcat(m, " does not exist.");
        if (ui_yesno(m, "Create it?", 0) != 0) return;
        if (!check_save()) return;
        if (!mkdirs(np)) { ui_error("Unable to create the directory", np); return; }
    } else if (!check_save()) return;
    switch_notebook(np);
}

static void do_newbook(void)
{
    char np[80], body[220], hp[100];
    int i;
    struct find_t ft;
    if (!nbpath[0]) {
        unsigned dv; _dos_getdrive(&dv);
        nbpath[0] = root[0] ? root[0] : (char)('A' + dv - 1);
        strcpy(nbpath + 1, root[0] ? ":\\NOTES2" : ":\\NOTES");
    }
    if (!nbtitle[0]) strcpy(nbtitle, "Home");
    if (run_dialog(IDD_NEWNB, (FARPROC)NewNbProc, hMain) != 1) return;
    jlog("NEWNB ", nbpath);
    if (!fullpath_(nbpath, np)) { ui_error(pverr, nbpath); return; }
    if (strcmp(np, root) == 0) { setmsg("That notebook is already open: ", np); return; }
    if (direxists(np)) {
        strcpy(hp, np); addsep(hp); strcat(hp, "*.TXT");
        if (_dos_findfirst(hp, 0, &ft) == 0) {
            if (!check_save()) return;
            switch_notebook(np);
            setmsg("Directory already has pages - opened ", np);
            return;
        }
        if (!check_save()) return;
    } else {
        if (!check_save()) return;
        if (!mkdirs(np)) { ui_error("Unable to create the directory", np); return; }
    }
    for (i = 0; nbtitle[i]; i++)
        if (nbtitle[i] == ':' || nbtitle[i] == '[' || nbtitle[i] == ']' || nbtitle[i] == '|') nbtitle[i] = '-';
    while (nbtitle[0] == ' ') memmove(nbtitle, nbtitle + 1, strlen(nbtitle));
    if (!nbtitle[0]) strcpy(nbtitle, "Home");
    strcpy(body, "= "); strcat(body, nbtitle); strcat(body, " =\r\n\r\nHome page of the notebook ");
    strcat(body, np);
    strcat(body, ".\r\n\r\n* F2 edits this page, Ctrl+N creates a page, F1 shows help.\r\n");
    strcpy(hp, np); addsep(hp); strcat(hp, "HOME.TXT");
    if (!writetext(hp, body)) { ui_error("Unable to write the Home page (write-protected?)", hp); return; }
    switch_notebook(np);
    if (!inifail) setmsg("Created notebook ", np);
}

static void open_recent(int i)
{
    char p[64];
    if (i < 0 || i >= nrecent) { setmsg("No such recent notebook.", 0); return; }
    strcpy(p, recent[i]);
    jlog("RECENTOPEN ", p);
    if (strcmp(p, root) == 0) { setmsg("Already open: ", p); return; }
    if (!direxists(p)) {
        ui_error("This notebook no longer exists (or the drive is not ready)\nand was removed from the list:", p);
        recent_remove(i);
        ini_save();
        rebuild_recent_menu();
        return;
    }
    if (!check_save()) return;
    switch_notebook(p);
}

/* ---------------------------------------------------------------- */
/* page commands                                                     */
static void trim(char *t)
{
    int l;
    char *p = t;
    while (*p == ' ') p++;
    if (p != t) memmove(t, p, strlen(p) + 1);
    l = strlen(t);
    while (l > 0 && t[l - 1] == ' ') t[--l] = 0;
}

static int prepare_op(void)
{
    if (focus == 0 && tsel > 0 && tsel != cur) { if (!open_page(tsel, 1)) return 0; }
    return cur > 0;
}

static void do_newpage(int sub)
{
    char t[TITLEN + 30];
    int par, c;
    t[0] = 0;
    if (!ask_text(sub ? "New Subpage" : "New Page",
                  sub ? "Title of the new subpage:" : "Title of the new page (Parent:Child allowed):", t, TITLEN + 20))
        return;
    trim(t);
    if (!t[0]) return;
    if (!check_save()) return;
    par = (cur > 0) ? (sub ? cur : nd[cur].parent) : ROOT;
    if (strchr(t, ':') && !sub) {
        c = resolve(t, cur > 0 ? cur : 0, 1);
    } else {
        c = findchild(par, t, strlen(t));
        if (c >= 0) { open_page(c, 1); focus_page(); setmsg("Page already exists: ", nd[c].title); return; }
        c = create_page(par, t, 0);
    }
    if (c < 0) { rebuild_index(); return; }
    if (open_page(c, 1)) {
        enter_edit(tlen);
        setmsg("Created page ", nd[c].title);
    }
}

static void do_rename(void)
{
    char t[TITLEN + 1], old[TITLEN + 1], m[100];
    int c, r, upd, links;
    if (!prepare_op()) return;
    leave_edit();
    strcpy(old, nd[cur].title);
    strcpy(t, old);
    if (!ask_text("Rename Page", "New title:", t, TITLEN)) return;
    for (c = 0; t[c]; c++) if (t[c] == ':' || t[c] == '[' || t[c] == ']' || t[c] == '|') t[c] = '-';
    trim(t);
    if (!t[0] || strcmp(t, old) == 0) return;
    for (c = nd[nd[cur].parent].child; c >= 0; c = nd[c].next)
        if (c != cur && titleeq(nd[c].title, t, strlen(t))) { ui_error("A sibling page already has that title.", 0); return; }
    if (dirty && !save_now()) return;
    r = ui_yesno("Also update links in other pages that", "point to this page?", 1);
    if (r == 2) return;
    upd = (r == 0);
    ui_busy(1);
    rename_page(t, upd, &links);
    ui_busy(0);
    strcpy(m, "Renamed to '"); strncat(m, t, 40); strcat(m, "'");
    if (upd) { strcat(m, "; links updated: "); strcat(m, fmtn(links)); }
    jlog("RENAME ", m);
    vla = vlb = hla = hlb = NOPOS; toprow = 0;
    update_all();
    setmsg(m, 0);
}

static void do_delete(void)
{
    char m[100], m2[60];
    int k, n, fail, par;
    if (!prepare_op()) return;
    k = child_count(cur) - 1;
    strcpy(m, "Delete page '"); strncat(m, nd[cur].title, 40); strcat(m, "'");
    if (k) { strcat(m, " and its "); strcat(m, fmtn(k)); strcat(m, k == 1 ? " subpage?" : " subpages?"); }
    else strcat(m, "?");
    strcpy(m2, "This cannot be undone.");
    if (ui_yesno(m, m2, 0) != 0) return;
    drop_edit();
    dirty = 0;
    par = delete_page(&fail);
    n = (par > 0) ? par : find_home();
    tsel = n;
    if (n > 0) open_page(n, 1); else update_all();
    setmsg(fail ? "Some files could not be deleted." : "Page deleted.", 0);
}

static void do_move(void)
{
    int sel = 0, n, links;
    char head[80];
    if (!prepare_op()) return;
    leave_edit();
    build_movelist();
    strcpy(head, "Move '"); strncat(head, nd[cur].title, 40); strcat(head, "' under:");
    for (n = 0; n < nmv; n++) if (mvlist[n] == nd[cur].parent) sel = n;
    sel = list_dialog("Move Page", head, nmv, mv_item, sel);
    if (sel < 0 || mvlist[sel] == nd[cur].parent) return;
    if (dirty && !save_now()) return;
    ui_busy(1);
    n = move_page(mvlist[sel], &links);
    ui_busy(0);
    if (n) { hist_push(cur); tsel = cur; setmsg("Page moved; links updated: ", fmtn(links)); }
    update_all();
}

static void goto_result(int i, char *s)
{
    unsigned p, le, q, a, b;
    if (i < 0 || i >= nres) return;
    if (!open_page(res[i].node, 1)) return;
    p = line_offset(res[i].line);
    le = lineend(p);
    hla = hlb = vla = vlb = NOPOS;
    if (s) {
        q = search_text(s, p);
        if (q != NOPOS && q <= le) { hla = q; hlb = q + strlen(s); }
    } else if (link_span(p + res[i].off + 2, &a, &b)) { vla = a; vlb = b; }
    vcur = p;
    ensure_visible(p);
    focus_page();
}

static void do_search(void)
{
    char head[100], l[100];
    int sel;
    if (!ask_text("Search Notebook", "Search all pages for:", sstr, 60)) return;
    if (!sstr[0]) return;
    sync_edit();
    ui_busy(1);
    do_search_scan(sstr);
    ui_busy(0);
    strcpy(l, sstr); strcat(l, " -> "); strcat(l, fmtn(nres)); jlog("SEARCH ", l);
    if (nres == 0) { info("No matches found for:", sstr); return; }
    strcpy(head, fmtn(nres)); strcat(head, nres >= MAXRES ? "+ matches for \"" : (nres == 1 ? " match for \"" : " matches for \""));
    strncat(head, sstr, 40); strcat(head, "\":");
    sel = list_dialog("Search Results", head, nres, res_item, 0);
    goto_result(sel, sstr);
}

static void do_backlinks(void)
{
    char head[100];
    int sel;
    if (cur <= 0) return;
    sync_edit();
    ui_busy(1);
    do_backlinks_scan();
    ui_busy(0);
    jlog("BACKLINKS ", fmtn(nres));
    strcpy(head, "Pages linking to \""); strncat(head, nd[cur].title, 40); strcat(head, "\":");
    if (nres == 0) { info(head, "(none)"); return; }
    sel = list_dialog("Backlinks", head, nres, res_item, 0);
    goto_result(sel, 0);
}

static void find_next(void)
{
    unsigned p, from, len = strlen(findstr_), c;
    if (cur <= 0 || !findstr_[0]) return;
    if (editmode) {
        DWORD sel = SendMessage(hEdit, EM_GETSEL, 0, 0L);
        sync_edit();
        from = edit_caret_lf();
        if (HIWORD(sel) != LOWORD(sel)) from++;
    } else from = (hla != NOPOS) ? hla + 1 : (nrows ? rows[toprow].s : 0);
    p = search_text(findstr_, from);
    if (p == NOPOS) { setmsg("Not found: ", findstr_); jlog("FIND none", 0); return; }
    jlog("FIND at ", fmtn(p));
    if (editmode) {
        c = crlf_of(p);
        SendMessage(hEdit, EM_SETSEL, 0, MAKELONG(c, crlf_of(p + len)));
        SetFocus(hEdit);
    } else {
        hla = p; hlb = p + len; vcur = p;
        ensure_visible(p);
        focus_page();
    }
}

static void clip_copy(unsigned a, unsigned b)
{
    HGLOBAL h;
    char far *t;
    unsigned i, k = 0;
    if (b <= a) return;
    h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (DWORD)(b - a) * 2 + 2);
    if (!h) return;
    t = (char far *)GlobalLock(h);
    for (i = a; i < b; i++) { if (buf[i] == '\n') t[k++] = '\r'; t[k++] = buf[i]; }
    t[k] = 0;
    GlobalUnlock(h);
    if (OpenClipboard(hMain)) { EmptyClipboard(); SetClipboardData(CF_TEXT, h); CloseClipboard(); }
    else GlobalFree(h);
}

static void do_command(int cmd)
{
    char t[90];
    struct dosdate_t d;
    int n;
    msg[0] = 0;
    switch (cmd) {
    case CM_NEWNB: do_newbook(); break;
    case CM_OPENNB: do_openbook(); break;
    case CM_RECENT1: case CM_RECENT1 + 1: case CM_RECENT1 + 2: case CM_RECENT1 + 3:
        open_recent(cmd - CM_RECENT1); break;
    case CM_EXIT: PostMessage(hMain, WM_CLOSE, 0, 0L); break;
    case CM_UNDO: if (editmode) SendMessage(hEdit, EM_UNDO, 0, 0L); break;
    case CM_CUT: if (editmode) SendMessage(hEdit, WM_CUT, 0, 0L); break;
    case CM_COPY:
        if (editmode) SendMessage(hEdit, WM_COPY, 0, 0L);
        else if (hla != NOPOS) clip_copy(hla, hlb);
        else if (vla != NOPOS) clip_copy(vla, vlb);
        else if (cur > 0) { clip_copy(0, tlen); setmsg("The whole page was copied.", 0); }
        break;
    case CM_PASTE:
        if (cur <= 0) break;
        if (!editmode) enter_edit(vla != NOPOS ? vla : vcur);
        if (editmode) SendMessage(hEdit, WM_PASTE, 0, 0L);
        break;
    case CM_FIND:
        if (cur > 0 && ask_text("Find in Page", "Find what:", findstr_, 60)) { hla = NOPOS; find_next(); }
        break;
    case CM_FINDNXT: if (findstr_[0]) find_next(); else do_command(CM_FIND); break;
    case CM_INSLINK:
        t[0] = 0;
        if (cur > 0 && ask_text("Insert Link", "Link to page (Name or Parent:Child):", t, 60) && t[0]) {
            char l[70];
            if (!editmode) enter_edit(vcur);
            strcpy(l, "[["); strcat(l, t); strcat(l, "]]");
            if (editmode) SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)l);
        }
        break;
    case CM_INSDATE:
        if (cur <= 0) break;
        _dos_getdate(&d);
        strcpy(t, fmtnum(d.year, 4)); strcat(t, "-"); strcat(t, fmtnum(d.month, 2));
        strcat(t, "-"); strcat(t, fmtnum(d.day, 2));
        if (!editmode) enter_edit(vcur);
        if (editmode) SendMessage(hEdit, EM_REPLACESEL, 0, (LPARAM)(char far *)t);
        break;
    case CM_CHECK: if (cur > 0) toggle_check(vla != NOPOS ? vla : vcur); break;
    case CM_NEWPAGE: do_newpage(0); break;
    case CM_NEWSUB: do_newpage(1); break;
    case CM_RENAME: do_rename(); break;
    case CM_SAVE: if (cur > 0) save_now(); break;
    case CM_DELETE: do_delete(); break;
    case CM_MOVE: do_move(); break;
    case CM_EDITMODE:
        if (cur <= 0) break;
        if (editmode) leave_edit(); else enter_edit(vla != NOPOS ? vla : (nrows ? rows[toprow].s : 0));
        break;
    case CM_VIEWESC: leave_edit(); break;
    case CM_RESCAN:
        if (check_save()) {
            char k[KEYLEN];
            nkey(cur, k);
            drop_edit();
            scan_notebook(); cur = -1;
            n = findkey(k);
            if (n < 0 || !open_page(n, 0)) { n = find_home(); if (n > 0) open_page(n, 0); else update_all(); }
            setmsg("Notebook rescanned: ", fmtn(npages()));
            strcat(msg, " pages");
        }
        break;
    case CM_BACK: go_hist(-1); break;
    case CM_FWD: go_hist(1); break;
    case CM_FOLLOW: follow_link(); break;
    case CM_BACKLNK: do_backlinks(); break;
    case CM_TODAY:
        if (!check_save()) break;
        n = today_page();
        if (n > 0 && open_page(n, 1)) { focus_page(); setmsg("Journal: ", nd[n].title); jlog("TODAY ", nd[n].title); }
        else rebuild_index();
        break;
    case CM_PARENT:
        if (cur > 0 && nd[cur].parent > 0) open_page(nd[cur].parent, 1);
        else setmsg("This is a top level page.", 0);
        break;
    case CM_HOME: n = find_home(); if (n > 0) open_page(n, 1); break;
    case CM_PANE:
        if (focus == 0) focus_page();
        else { tsel = cur; rebuild_index(); focus_index(); }
        break;
    case CM_SEARCH: do_search(); break;
    case CM_HELP: run_dialog(IDD_KEYS, (FARPROC)KeysProc, hMain); break;
    case CM_ABOUT: jlog("ABOUT", 0); run_dialog(IDD_ABOUT, (FARPROC)AboutProc, hMain); break;
    }
    update_status();
}

static void init_menu(HMENU m)
{
    int c = cur > 0;
#define EN(id, on) EnableMenuItem(m, id, MF_BYCOMMAND | ((on) ? MF_ENABLED : MF_GRAYED))
    EN(CM_UNDO, editmode && SendMessage(hEdit, EM_CANUNDO, 0, 0L));
    EN(CM_CUT, editmode);
    EN(CM_COPY, c);
    EN(CM_PASTE, c && IsClipboardFormatAvailable(CF_TEXT));
    EN(CM_FIND, c); EN(CM_FINDNXT, c);
    EN(CM_INSLINK, c); EN(CM_INSDATE, c); EN(CM_CHECK, c);
    EN(CM_RENAME, c); EN(CM_SAVE, c); EN(CM_DELETE, c); EN(CM_MOVE, c); EN(CM_EDITMODE, c);
    EN(CM_BACK, hpos > 0); EN(CM_FWD, hpos + 1 < hcnt);
    EN(CM_FOLLOW, c); EN(CM_BACKLNK, c);
    EN(CM_PARENT, c && nd[cur].parent > 0);
    CheckMenuItem(m, CM_EDITMODE, MF_BYCOMMAND | (editmode ? MF_CHECKED : MF_UNCHECKED));
#undef EN
}

/* ---------------------------------------------------------------- */
/* main window                                                       */
static RECT rcLeft, rcList, rcRight;
static int hdrH;

static void layout_children(void)
{
    RECT r;
    int tbh = tb_height(), sbh = sb_height(), top, bot, cx;
    GetClientRect(hMain, &r);
    cx = r.right;
    if (splitx < 0) splitx = MulDiv(cx, 30, 100);
    if (splitx > cx - 160) splitx = cx - 160;
    if (splitx < 100) splitx = 100;
    MoveWindow(hTool, 0, 0, cx, tbh, TRUE);
    MoveWindow(hStatus, 0, r.bottom - sbh, cx, sbh, TRUE);
    top = tbh + 4; bot = r.bottom - sbh - 4;
    if (bot < top + 40) bot = top + 40;
    hdrH = uiH + 6;
    SetRect(&rcLeft, 4, top, splitx, bot);
    SetRect(&rcList, rcLeft.left + 4, top + hdrH, splitx - 4, bot - 4);
    SetRect(&rcRight, splitx + 4, top, cx - 4, bot);
    MoveWindow(hIndex, rcList.left + 2, rcList.top + 2, rcList.right - rcList.left - 4, rcList.bottom - rcList.top - 4, TRUE);
    MoveWindow(hView, rcRight.left + 2, rcRight.top + 2, rcRight.right - rcRight.left - 4, rcRight.bottom - rcRight.top - 4, TRUE);
    MoveWindow(hEdit, rcRight.left + 2, rcRight.top + 2, rcRight.right - rcRight.left - 4, rcRight.bottom - rcRight.top - 4, TRUE);
    InvalidateRect(hMain, NULL, TRUE);
}

static void paint_main(HDC dc)
{
    HFONT of;
    RECT r;
    frame3d(dc, &rcLeft, 0, 1);
    r = rcLeft; InflateRect(&r, -1, -1);
    of = SelectObject(dc, fUI);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    TextOut(dc, rcLeft.left + 6, rcLeft.top + 3, "Index", 5);
    SelectObject(dc, of);
    frame3d(dc, &rcList, 1, 2);
    frame3d(dc, &rcRight, 1, 2);
}

static HFONT splash_font;
static void create_children(HWND hw)
{
    HINSTANCE ei = hInst;
    void far *p;
    hTool = CreateWindow("JotTool", NULL, WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hw, NULL, hInst, NULL);
    hStatus = CreateWindow("JotStatus", NULL, WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hw, NULL, hInst, NULL);
    hIndex = CreateWindow("LISTBOX", NULL, WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NOTIFY |
                          LBS_WANTKEYBOARDINPUT | LBS_NOINTEGRALHEIGHT, 0, 0, 0, 0, hw, (HMENU)IDC_LIST, hInst, NULL);
    hView = CreateWindow("JotView", NULL, WS_CHILD | WS_VISIBLE | WS_VSCROLL, 0, 0, 0, 0, hw, NULL, hInst, NULL);
    /* the edit control gets its own 64 KB local heap segment */
    hEditSeg = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 0xFFF0L);
    if (hEditSeg) {
        p = GlobalLock(hEditSeg);
        if (p && LocalInit(FP_SEG(p), 0, 0xFFE0)) ei = (HINSTANCE)FP_SEG(p);
    }
    hEdit = CreateWindow("EDIT", NULL, WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL,
                         0, 0, 0, 0, hw, (HMENU)IDC_EDIT, ei, NULL);
    if (!hEdit) hEdit = CreateWindow("EDIT", NULL, WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL,
                         0, 0, 0, 0, hw, (HMENU)IDC_EDIT, hInst, NULL);
    SendMessage(hEdit, EM_LIMITTEXT, 0, 0L);
    SendMessage(hEdit, WM_SETFONT, (WPARAM)fEdit, 0L);
    oldEditProc = (FARPROC)SetWindowLong(hEdit, GWL_WNDPROC, (LONG)MakeProcInstance((FARPROC)EditSub, hInst));
    oldListProc = (FARPROC)SetWindowLong(hIndex, GWL_WNDPROC, (LONG)MakeProcInstance((FARPROC)ListSub, hInst));
}

LRESULT CALLBACK EXPORT MainProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    RECT r;
    int x, code, i;
    switch (m) {
    case WM_CREATE:
        hMain = hw;
        create_children(hw);
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) layout_children();
        return 0;
    case WM_PAINT:
        dc = BeginPaint(hw, &ps);
        paint_main(dc);
        EndPaint(hw, &ps);
        return 0;
    case WM_SETFOCUS:
        if (focus == 0) SetFocus(hIndex); else SetFocus(editmode ? hEdit : hView);
        return 0;
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT far *)lp)->itemHeight = itemH;
        return TRUE;
    case WM_DRAWITEM:
        draw_index_item((DRAWITEMSTRUCT far *)lp);
        return TRUE;
    case WM_VKEYTOITEM:
        if ((HWND)LOWORD(lp) == hIndex) return index_key(wp);
        return -1;
    case WM_CHARTOITEM:
        if ((HWND)LOWORD(lp) == hIndex) return index_char(wp);
        return -1;
    case WM_INITMENUPOPUP:
        if (!HIWORD(lp)) init_menu((HMENU)wp);
        return 0;
    case WM_COMMAND:
        code = HIWORD(lp);
        if (LOWORD(lp) && (HWND)LOWORD(lp) == hIndex) {
            i = (int)SendMessage(hIndex, LB_GETCURSEL, 0, 0L);
            if (i >= 0 && i < nvis) {
                if (code == LBN_SELCHANGE) tsel = vis[i];
                if (code == LBN_DBLCLK) { tsel = vis[i]; toggle_open(tsel); }
            }
            return 0;
        }
        if (LOWORD(lp) && (HWND)LOWORD(lp) == hEdit) {
            if (code == EN_CHANGE && last_mod != 1) update_status();
            if (code == EN_ERRSPACE || code == EN_MAXTEXT) ui_error("The page is full (the editor holds up to 64 KB).", 0);
            return 0;
        }
        if (LOWORD(lp) && (HWND)LOWORD(lp) != hw) return 0;
        do_command(wp);
        return 0;
    case WM_SETCURSOR:
        if ((HWND)wp == hw && LOWORD(lp) == HTCLIENT) {
            POINT pt; GetCursorPos(&pt); ScreenToClient(hw, &pt);
            if (pt.x >= splitx - 1 && pt.x <= splitx + 5 && pt.y > rcLeft.top && pt.y < rcLeft.bottom) {
                SetCursor(LoadCursor(NULL, IDC_SIZEWE)); return TRUE;
            }
        }
        break;
    case WM_LBUTTONDOWN:
        x = LOWORD(lp);
        if (x >= splitx - 1 && x <= splitx + 5) { dragging = 1; SetCapture(hw); }
        return 0;
    case WM_MOUSEMOVE:
        if (dragging) {
            GetClientRect(hw, &r);
            x = (int)(short)LOWORD(lp);
            if (x < 100) x = 100;
            if (x > r.right - 160) x = r.right - 160;
            if (x != splitx) { splitx = x; layout_children(); UpdateWindow(hw); }
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragging) { dragging = 0; ReleaseCapture(); }
        return 0;
    case WM_CLOSE:
        if (check_save()) DestroyWindow(hw);
        return 0;
    case WM_QUERYENDSESSION:
        return check_save();
    case WM_DESTROY:
        jlog("EXIT", 0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- */
/* start-up splash window (echoes the DOS one)                       */
static char *gl_J[5] = { "  ####", "    ##", "    ##", "##  ##", "^####^" };
static char *gl_O[5] = { "_####_", "##  ##", "##  ##", "##  ##", "^####^" };
static char *gl_T[5] = { "######", "  ##  ", "  ##  ", "  ##  ", "  ##  " };
static char *gl_I[5] = { "####", " ## ", " ## ", " ## ", "####" };
static char *gl_N[5] = { "##_  ##", "###_ ##", "##^#_##", "## ^###", "##  ^##" };
static char *gl_A[5] = { "_####_", "##  ##", "######", "##  ##", "##  ##" };
static char *gl_R[5] = { "#####_", "##  ##", "#####^", "## ^#_", "##  ##" };
static char **title_gl[9] = { gl_J, gl_O, gl_T, gl_I, gl_N, gl_A, gl_T, gl_O, gl_R };
static HWND hSplash;
static int scw, sch, sstage, sblink;
#define SCX 50
#define SCY 9

static int sx(int c) { return c * scw; }
static int sy(int r) { return r * sch; }

static void s_line(HDC dc, int x1, int y1, int x2, int y2, COLORREF c, int w)
{
    HPEN p = CreatePen(PS_SOLID, w, c), o = SelectObject(dc, p);
    MoveTo(dc, x1, y1); LineTo(dc, x2, y2);
    SelectObject(dc, o); DeleteObject(p);
}

static void s_text(HDC dc, int cx, int row, char *t, COLORREF c)
{
    DWORD e = GetTextExtent(dc, t, strlen(t));
    SetTextColor(dc, c);
    TextOut(dc, sx(cx) + scw / 2 - (int)LOWORD(e) / 2, sy(row) + (sch - (int)HIWORD(e)) / 2, t, strlen(t));
}

static void s_center(HDC dc, int on)
{
    RECT r;
    int cx = sx(SCX + 12) + scw / 2, cy = sy(SCY + 4) + sch / 2, h = sch / 4 + 1;
    SetRect(&r, cx - h, cy - h, cx + h + 1, cy + h + 1);
    fillrect(dc, &r, on ? RGB(255, 0, 0) : RGB(0, 0, 128));
}

static void paint_splash(HDC dc)
{
    RECT r;
    COLORREF wh = RGB(255, 255, 255), cy = RGB(0, 255, 255), rd = RGB(255, 0, 0);
    int i, y, g, x, w2 = scw / 2, h2 = sch / 2, pw = scw >= 10 ? 2 : 1, ccx, ccy;
    char *p;
    HFONT of;
    HBRUSH ob;
    HPEN op, pp;
    GetClientRect(hSplash, &r);
    fillrect(dc, &r, RGB(0, 0, 128));
    /* outer double frame, inner single frame */
    for (i = 0; i < 2; i++) {
        int o = i * 3;
        s_line(dc, w2 - o, h2 - o, sx(79) + w2 + o, h2 - o, wh, 1);
        s_line(dc, w2 - o, sy(24) + h2 + o, sx(79) + w2 + o, sy(24) + h2 + o, wh, 1);
        s_line(dc, w2 - o, h2 - o, w2 - o, sy(24) + h2 + o, wh, 1);
        s_line(dc, sx(79) + w2 + o, h2 - o, sx(79) + w2 + o, sy(24) + h2 + o + 1, wh, 1);
    }
    s_line(dc, sx(2) + w2, sy(1) + h2, sx(77) + w2, sy(1) + h2, cy, 1);
    s_line(dc, sx(2) + w2, sy(23) + h2, sx(77) + w2, sy(23) + h2, cy, 1);
    s_line(dc, sx(2) + w2, sy(1) + h2, sx(2) + w2, sy(23) + h2, cy, 1);
    s_line(dc, sx(77) + w2, sy(1) + h2, sx(77) + w2, sy(23) + h2 + 1, cy, 1);
    /* tick marks joining the frames */
    for (i = 8; i < 79; i += 8) {
        s_line(dc, sx(i) + w2, h2, sx(i) + w2, sy(1) + h2, cy, 1);
        s_line(dc, sx(i) + w2, sy(23) + h2, sx(i) + w2, sy(24) + h2, cy, 1);
    }
    for (i = 6; i < 24; i += 6) {
        s_line(dc, w2, sy(i) + h2, sx(2) + w2, sy(i) + h2, cy, 1);
        s_line(dc, sx(77) + w2, sy(i) + h2, sx(79) + w2, sy(i) + h2, cy, 1);
    }
    for (i = 0; i < 3; i++) {
        s_line(dc, sx(4), h2 - 3 + i * 3, sx(5), h2 - 3 + i * 3, cy, 1);
        s_line(dc, sx(75), h2 - 3 + i * 3, sx(76), h2 - 3 + i * 3, cy, 1);
        s_line(dc, sx(4), sy(24) + h2 - 3 + i * 3, sx(5), sy(24) + h2 - 3 + i * 3, cy, 1);
        s_line(dc, sx(75), sy(24) + h2 - 3 + i * 3, sx(76), sy(24) + h2 - 3 + i * 3, cy, 1);
    }
    /* JOTINATOR in block letters, revealed row by row */
    for (y = 0; y < 5 && y < sstage; y++) {
        x = (80 - 69) / 2;
        for (g = 0; g < 9; g++) {
            for (p = title_gl[g][y]; *p; p++, x++) {
                RECT c;
                if (*p == ' ') continue;
                SetRect(&c, sx(x), sy(3 + y), sx(x + 1), sy(4 + y));
                if (*p == '^') c.bottom = c.top + sch / 2;
                if (*p == '_') c.top = c.top + sch / 2;
                fillrect(dc, &c, wh);
            }
            x += 2;
        }
    }
    if (sstage < 6) return;
    /* the red target scope */
    ccx = sx(SCX + 12) + w2; ccy = sy(SCY + 4) + h2;
    pp = CreatePen(PS_SOLID, pw + 1, rd);
    op = SelectObject(dc, pp);
    ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, sx(SCX + 3), sy(SCY + 1) + h2 / 2, sx(SCX + 22), sy(SCY + 8) - h2 / 2);
    Ellipse(dc, sx(SCX + 8), sy(SCY + 3) + h2 / 2, sx(SCX + 17), sy(SCY + 6) - h2 / 2);
    SelectObject(dc, ob);
    SelectObject(dc, op); DeleteObject(pp);
    s_line(dc, sx(SCX), ccy - 1, sx(SCX + 8), ccy - 1, rd, 1);
    s_line(dc, sx(SCX), ccy + 2, sx(SCX + 8), ccy + 2, rd, 1);
    s_line(dc, sx(SCX + 17), ccy - 1, sx(SCX + 25), ccy - 1, rd, 1);
    s_line(dc, sx(SCX + 17), ccy + 2, sx(SCX + 25), ccy + 2, rd, 1);
    s_line(dc, ccx - 1, sy(SCY), ccx - 1, sy(SCY + 3) + h2 / 2, rd, 1);
    s_line(dc, ccx + 2, sy(SCY), ccx + 2, sy(SCY + 3) + h2 / 2, rd, 1);
    s_line(dc, ccx - 1, sy(SCY + 6) - h2 / 2, ccx - 1, sy(SCY + 9), rd, 1);
    s_line(dc, ccx + 2, sy(SCY + 6) - h2 / 2, ccx + 2, sy(SCY + 9), rd, 1);
    s_center(dc, sblink);
    of = SelectObject(dc, splash_font);
    SetBkMode(dc, TRANSPARENT);
    s_text(dc, 26, 12, "Notes Wiki System", cy);
    s_text(dc, 26, 14, "v1.0", cy);
    s_text(dc, 40, 19, "Personal knowledge base.  Remembers everything.  Forgets nothing.", wh);
    s_text(dc, 40, 21, "Copyright (C) 2026 Jotinator Project", RGB(192, 192, 192));
    s_text(dc, 40, 22, "Press any key to continue...", wh);
    SelectObject(dc, of);
}

LRESULT CALLBACK EXPORT SplashProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    switch (m) {
    case WM_PAINT:
        dc = BeginPaint(hw, &ps);
        paint_splash(dc);
        EndPaint(hw, &ps);
        return 0;
    case WM_TIMER:
        if (wp == 1) {
            if (sstage < 6) {
                sstage++;
                if (sstage == 6) { sblink = 1; SetTimer(hw, 3, 330, NULL); SetTimer(hw, 2, 4500, NULL); jlog("SPLASH shown", 0); }
                InvalidateRect(hw, NULL, FALSE);
                if (sstage >= 6) KillTimer(hw, 1);
            }
        } else if (wp == 3) {
            sblink = !sblink;
            dc = GetDC(hw); s_center(dc, sblink); ReleaseDC(hw, dc);
        } else if (wp == 2) DestroyWindow(hw);
        return 0;
    case WM_KEYDOWN: case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        if (sstage < 6) { sstage = 6; sblink = 1; KillTimer(hw, 1); SetTimer(hw, 3, 330, NULL); SetTimer(hw, 2, 4500, NULL); InvalidateRect(hw, NULL, FALSE); jlog("SPLASH shown", 0); return 0; }
        DestroyWindow(hw);
        return 0;
    case WM_DESTROY:
        KillTimer(hw, 1); KillTimer(hw, 2); KillTimer(hw, 3);
        jlog("SPLASH closed", 0);
        hSplash = 0;
        return 0;
    }
    return DefWindowProc(hw, m, wp, lp);
}

static void run_splash(void)
{
    int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN), w, h;
    MSG mg;
    scw = (cx >= 1600) ? 12 : (cx >= 800) ? 8 : 7;
    sch = scw * 2;
    w = 80 * scw; h = 25 * sch;
    if (h > cy - 20) { sch = (cy - 20) / 25; h = 25 * sch; }
    splash_font = mkfont(sch * 3 / 4 + 2, FW_BOLD, 0, "MS Sans Serif", VARIABLE_PITCH | FF_SWISS, ANSI_CHARSET);
    hSplash = CreateWindow("JotSplash", "Jotinator", WS_POPUP | WS_BORDER, (cx - w) / 2, (cy - h) / 2, w + 2, h + 2,
                           NULL, NULL, hInst, NULL);
    if (!hSplash) return;
    sstage = 0;
    ShowWindow(hSplash, SW_SHOW);
    UpdateWindow(hSplash);
    SetTimer(hSplash, 1, 110, NULL);
    SetFocus(hSplash);
    while (hSplash && GetMessage(&mg, NULL, 0, 0)) { TranslateMessage(&mg); DispatchMessage(&mg); }
    DeleteObject(splash_font);
}

/* ---------------------------------------------------------------- */
static int register_classes(void)
{
    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpfnWndProc = (WNDPROC)MainProc;
    wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_JOT));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszMenuName = MAKEINTRESOURCE(IDR_MENU);
    wc.lpszClassName = "JotinatorMain";
    if (!RegisterClass(&wc)) return 0;
    wc.hIcon = NULL; wc.lpszMenuName = NULL;
    wc.lpfnWndProc = (WNDPROC)ViewProc; wc.style = CS_DBLCLKS;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.lpszClassName = "JotView";
    if (!RegisterClass(&wc)) return 0;
    wc.style = 0;
    wc.lpfnWndProc = (WNDPROC)ToolProc; wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1); wc.lpszClassName = "JotTool";
    if (!RegisterClass(&wc)) return 0;
    wc.lpfnWndProc = (WNDPROC)StatusProc; wc.lpszClassName = "JotStatus";
    if (!RegisterClass(&wc)) return 0;
    wc.lpfnWndProc = (WNDPROC)SplashProc; wc.hbrBackground = GetStockObject(BLACK_BRUSH); wc.lpszClassName = "JotSplash";
    if (!RegisterClass(&wc)) return 0;
    return 1;
}

int PASCAL WinMain(HINSTANCE hi, HINSTANCE hprev, LPSTR cmdl, int show)
{
    MSG mg;
    char cl[130], *nb = 0, *s, *e, dflt[20];
    int cx, cy, w, h, r, q;
    unsigned drv;
    HWND w0;
    DWORD fl;

    hInst = hi;
    if (hprev) {
        w0 = FindWindow("JotinatorMain", NULL);
        if (w0) { if (IsIconic(w0)) ShowWindow(w0, SW_RESTORE); BringWindowToTop(w0); }
        return 0;
    }
    SetErrorMode(1);    /* SEM_FAILCRITICALERRORS: no "drive not ready" boxes */
    GetModuleFileName(hi, exedir, sizeof(exedir));
    s = strrchr(exedir, '\\'); if (s) s[1] = 0; else exedir[0] = 0;
    /* command line: [/N] [/L] [notebook-directory] */
    _fstrncpy(cl, cmdl, sizeof(cl) - 1); cl[sizeof(cl) - 1] = 0;
    for (s = cl; *s; ) {
        while (*s == ' ') s++;
        if (!*s) break;
        e = s; while (*e && *e != ' ') e++;
        if (*e) *e++ = 0;
        if ((s[0] == '/' || s[0] == '-') && (s[1] == 'N' || s[1] == 'n') && !s[2]) nosplash = 1;
        else if ((s[0] == '/' || s[0] == '-') && (s[1] == 'L' || s[1] == 'l') && !s[2]) logging = 1;
        else if (s[0] == '/' || s[0] == '-') {
            MessageBox(NULL, "JOTWIN [/N] [notebook-directory]\n\n/N  do not show the start-up window\n"
                       "Default notebook: the last one used (JOTINATR.INI in the Windows directory),\n"
                       "else \\NOTES on the current drive or C:\\NOTES.", "Jotinator", MB_OK | MB_ICONINFORMATION);
            return 0;
        } else if (!nb) nb = s;
        s = e;
    }
    fl = GetWinFlags();
    jlog("START Jotinator for Windows " VERSION, (fl & WF_ENHANCED) ? " mode=386enh" : (fl & WF_STANDARD) ? " mode=standard" : " mode=real");
    {
        HDC dc = GetDC(NULL);
        char t[60];
        strcpy(t, fmtn(GetSystemMetrics(SM_CXSCREEN))); strcat(t, "x");
        strcat(t, fmtn(GetSystemMetrics(SM_CYSCREEN))); strcat(t, "x");
        strcat(t, fmtn(GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES)));
        ReleaseDC(NULL, dc);
        jlog("SCREEN ", t);
    }
    if (!nb_init()) { MessageBox(NULL, "Not enough memory for Jotinator.", "Jotinator", MB_OK | MB_ICONSTOP); return 1; }
    hrows = GlobalAlloc(GMEM_MOVEABLE, (DWORD)MAXROWS * sizeof(ROW));
    rows = hrows ? (ROW far *)GlobalLock(hrows) : 0;
    if (!rows) { MessageBox(NULL, "Not enough memory for Jotinator.", "Jotinator", MB_OK | MB_ICONSTOP); return 1; }
    make_fonts();
    bmTools = LoadBitmap(hi, MAKEINTRESOURCE(IDB_TOOLS));
    bmMask = LoadBitmap(hi, MAKEINTRESOURCE(IDB_TOOLS + 1));
    if (!register_classes()) return 1;
    hAccel = LoadAccelerators(hi, MAKEINTRESOURCE(IDR_ACCEL));

    cx = GetSystemMetrics(SM_CXSCREEN); cy = GetSystemMetrics(SM_CYSCREEN);
    w = cx * 4 / 5; h = cy * 5 / 6;
    if (w < 600) w = cx;
    if (h < 440) h = cy;
    hMain = CreateWindow("JotinatorMain", "Jotinator", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                         (cx - w) / 2, (cy - h) / 3, w, h, NULL, NULL, hi, NULL);
    if (!hMain) return 1;
    set_title();
    ini_load();
    rebuild_recent_menu();
    q = 0;
    if (nb) {
        if (!load_notebook(nb, 1)) q = 1;
    } else {
        _dos_getdrive(&drv);
        dflt[0] = (char)('A' + drv - 1); strcpy(dflt + 1, ":\\NOTES");
        if (!direxists(dflt) && direxists("C:\\NOTES")) strcpy(dflt, "C:\\NOTES");
        if (nrecent > 0 && haspages(recent[0])) load_notebook(recent[0], 0);
        else if (haspages(dflt)) load_notebook(dflt, 0);
        else {
            strcpy(wl_dflt, dflt);
            if (!nosplash) { run_splash(); nosplash = 1; }
            ShowWindow(hMain, cx < 800 ? SW_SHOWMAXIMIZED : show);
            UpdateWindow(hMain);
            for (;;) {
                r = run_dialog(IDD_WELCOME, (FARPROC)WelcomeProc, hMain);
                jlog("WELCOME ", fmtn(r));
                if (r == IDC_W_NEW) { do_newbook(); if (root[0]) break; }
                else if (r == IDC_W_OPEN) { do_openbook(); if (root[0]) break; }
                else if (r == IDC_W_USE) { if (load_notebook(dflt, 0)) break; }
                else { q = 1; break; }
            }
        }
        if (!root[0]) q = 1;
    }
    if (q) DestroyWindow(hMain);
    else {
        if (!nosplash) { run_splash(); nosplash = 1; }     /* the notebook is loaded behind the splash */
        if (!IsWindowVisible(hMain)) { ShowWindow(hMain, cx < 800 ? SW_SHOWMAXIMIZED : show); UpdateWindow(hMain); }
        focus_page(); update_status();
    }

    while (GetMessage(&mg, NULL, 0, 0)) {
        if (!TranslateAccelerator(hMain, hAccel, &mg)) {
            TranslateMessage(&mg);
            DispatchMessage(&mg);
        }
    }
    nb_done();
    if (hrows) { GlobalUnlock(hrows); GlobalFree(hrows); }
    if (hEditSeg) { GlobalUnlock(hEditSeg); GlobalFree(hEditSeg); }
    if (bmTools) DeleteObject(bmTools);
    if (bmMask) DeleteObject(bmMask);
    free_fonts();
    return mg.wParam;
}
