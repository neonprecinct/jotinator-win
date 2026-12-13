/*
 * SETUP.C - Jotinator for Windows Setup (SETUP.EXE), a Windows 3.1 installer in the style of the
 * early-1990s application setup programs: full-screen gradient window, grey dialogs, setup-type
 * buttons, copy gauge with billboards, Program Manager group through DDE.
 *
 * Copyright (c) 2026 Jotinator Project.  MIT License (see README.TXT).  Original code and art.
 *
 * Installs from the folder SETUP.EXE runs in:
 *   JOTWIN\JOTWIN.EXE  -> <folder>\JOTWIN.EXE                 (Program files)
 *   NOTES\...          -> <drive>:\NOTES\...  (never over an existing notebook)   (Sample notebook)
 *   README.TXT         -> <folder>\README.TXT                 (Help / Read Me)
 * Switches: /L  log to JOTSETUP.LOG in the Windows directory;  /PACE:n  wait n ms per file
 * (used to take screenshots of the billboards; normal installs leave it out).
 */
#include <windows.h>
#include <ddeml.h>
#include <string.h>
#include <stdlib.h>
#include <dos.h>
#include <direct.h>
#include "SETUP.H"

#define EXPORT __export
#define APPTITLE "Jotinator for Windows Setup"
#define INIFILE  "JOTINATR.INI"
#define MAXF     300
#define NCOMP    3
#define GREY     RGB(192, 192, 192)

typedef struct { char src[80]; char dst[80]; long size; unsigned char comp; } FENT;

static HINSTANCE hInst;
static HWND hMain, hCopy;
static HBRUSH hbrGrey;
static HFONT fTitle, fBbHead, fBbText;
static HBITMAP bmArt;
static HICON icoJot;
static HPALETTE hPal;
static int titleH, titleBottom;
static char srcdir[80], dest[66] = "C:\\APPS\\JOTWIN", notes[66] = "C:\\NOTES";
static char uname[52], uorg[52], group[40] = "Jotinator";
static int opt[NCOMP] = { 1, 1, 1 }, keepnotes, havenotes, stype;
static int logging, pace, cancelreq;
static int bb = -1;
static RECT bbr;
#define FILECOST 4096uL          /* the gauge counts each file as this many extra bytes */                 /* where the current billboard was drawn */
static FENT fl[MAXF];
static int nf;
static char cbuf[8192];
static char fp_path[66];
static char errtext[160];
static char *compname[NCOMP] = { "Program files", "Sample notebook", "Help / Read Me" };

/* ---------------------------------------------------------------- */
/* small helpers                                                     */
static void addsep(char *p) { int l = strlen(p); if (l && p[l - 1] != '\\') strcat(p, "\\"); }

static void upcase(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32); }

static void slog(char *a, char *b)
{
    char p[100], l[200];
    HFILE fh;
    if (!logging) return;
    GetWindowsDirectory(p, 80); addsep(p); strcat(p, "JOTSETUP.LOG");
    l[0] = 0; strncat(l, a, 90); if (b) strncat(l, b, 100); strcat(l, "\r\n");
    fh = _lopen(p, OF_WRITE);
    if (fh == HFILE_ERROR) fh = _lcreat(p, 0);
    if (fh == HFILE_ERROR) return;
    _llseek(fh, 0L, 2); _lwrite(fh, l, strlen(l)); _lclose(fh);
}

static char *fmtk(unsigned long kb)                /* "12,345 K" */
{
    static char o[20];
    char t[16];
    int n, i, k = 0;
    ultoa(kb, t, 10);
    n = strlen(t);
    for (i = 0; i < n; i++) { o[k++] = t[i]; if ((n - i - 1) % 3 == 0 && i < n - 1) o[k++] = ','; }
    strcpy(o + k, " K");
    return o;
}

static int direxists(char *p)
{
    struct find_t ft;
    char t[80];
    int l = strlen(p), rc;
    if (l == 3 && p[1] == ':' && p[2] == '\\') {
        strcpy(t, p); strcat(t, "*.*");
        rc = _dos_findfirst(t, _A_SUBDIR | 0x07, &ft);
        return rc == 0 || rc == 2 || rc == 18;
    }
    if (_dos_findfirst(p, _A_SUBDIR | 0x07, &ft) != 0) return 0;
    return (ft.attrib & _A_SUBDIR) != 0;
}

static int fileexists(char *p)
{
    struct find_t ft;
    return _dos_findfirst(p, 0x07, &ft) == 0;
}

static int validcomp(char *c)
{
    int i, dot = -1, n = strlen(c);
    for (i = 0; i < n; i++) {
        int ch = (unsigned char)c[i];
        if (ch == '.') { if (dot >= 0) return 0; dot = i; continue; }
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || strchr("!#$%&'-@^_`{}~", ch)) continue;
        return 0;
    }
    if (dot < 0) return n >= 1 && n <= 8;
    return dot >= 1 && dot <= 8 && n - dot - 1 >= 1 && n - dot - 1 <= 3;
}

/* "x:\dir\sub" -> checked, upper case, no trailing backslash, at most 50 characters */
static int checkpath(char *in, char *out)
{
    char t[80], comp[16], *s;
    int n;
    while (*in == ' ') in++;
    strncpy(t, in, 70); t[70] = 0; upcase(t);
    for (n = 0; t[n]; n++) if (t[n] == '/') t[n] = '\\';
    while (n > 0 && (t[n - 1] == ' ' || (t[n - 1] == '\\' && n > 3))) t[--n] = 0;
    if (!(t[0] >= 'A' && t[0] <= 'Z' && t[1] == ':' && t[2] == '\\')) {
        strcpy(errtext, "Please type a complete path that starts with a drive letter, for example C:\\APPS\\JOTWIN.");
        return 0;
    }
    out[0] = t[0]; out[1] = ':'; out[2] = '\\'; out[3] = 0;
    s = t + 3;
    while (*s) {
        while (*s == '\\') s++;
        if (!*s) break;
        n = 0; while (s[n] && s[n] != '\\') n++;
        if (n > 12) goto bad;
        memcpy(comp, s, n); comp[n] = 0; s += n;
        if (!validcomp(comp)) goto bad;
        addsep(out); strcat(out, comp);
    }
    if (strlen(out) > 50) { strcpy(errtext, "The path is too long; it can have at most 50 characters."); return 0; }
    if (GetDriveType(out[0] - 'A') == 0) { strcpy(errtext, "There is no drive "); strncat(errtext, out, 2); strcat(errtext, "."); return 0; }
    return 1;
bad:
    strcpy(errtext, "Every part of the path must be a DOS name of up to 8 letters, an optional dot and up to 3 more.");
    return 0;
}

/* folders and files this run created, so that leaving Setup half way can take them away again */
#define MAXNEWD 40
static char newd[MAXNEWD][68];
static int nnewd;
static char newf[MAXF];

static void mkone(char *p)
{
    if (direxists(p)) return;
    if (mkdir(p) == 0 && nnewd < MAXNEWD && strlen(p) < sizeof(newd[0])) strcpy(newd[nnewd++], p);
}

static int mkdirs(char *p)
{
    int i, l = strlen(p);
    for (i = 3; i < l; i++)
        if (p[i] == '\\') { p[i] = 0; mkone(p); p[i] = '\\'; }
    mkone(p);
    return direxists(p);
}

static void rollback(void)
{
    int i;
    OFSTRUCT of;
    for (i = 0; i < nf; i++) if (newf[i]) { OpenFile(fl[i].dst, &of, OF_DELETE); newf[i] = 0; slog("REMOVED ", fl[i].dst); }
    while (nnewd > 0) { nnewd--; if (rmdir(newd[nnewd]) == 0) slog("REMOVED ", newd[nnewd]); }
}

/* run the message loop for a while (the copy dialog stays alive) */
static void pump(void)
{
    MSG m;
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
        if (hCopy && IsDialogMessage(hCopy, &m)) continue;
        TranslateMessage(&m);
        DispatchMessage(&m);
    }
}

static void wait_ms(unsigned ms)
{
    DWORD t = GetTickCount();
    while (GetTickCount() - t < (DWORD)ms) { pump(); Yield(); }
}

/* ---------------------------------------------------------------- */
/* the file list                                                     */
static void add_file(int comp, char *src, char *dst, long size)
{
    if (nf >= MAXF) return;
    strcpy(fl[nf].src, src); strcpy(fl[nf].dst, dst);
    fl[nf].size = size; fl[nf].comp = (unsigned char)comp;
    nf++;
}

static void scan_tree(char *src, char *dst, int depth)
{
    struct find_t ft;
    char s[80], d[80], pat[84];
    strcpy(pat, src); addsep(pat); strcat(pat, "*.*");
    if (_dos_findfirst(pat, _A_SUBDIR | _A_RDONLY | _A_ARCH, &ft) != 0) return;
    do {
        if (ft.name[0] == '.') continue;
        strcpy(s, src); addsep(s); strcat(s, ft.name);
        strcpy(d, dst); addsep(d); strcat(d, ft.name);
        if (strlen(s) > 76 || strlen(d) > 76) continue;
        if (ft.attrib & _A_SUBDIR) { if (depth < 8) scan_tree(s, d, depth + 1); }
        else add_file(1, s, d, (long)ft.size);
    } while (_dos_findnext(&ft) == 0);
}

static int build_list(void)
{
    struct find_t ft;
    char s[80], d[80];
    nf = 0;
    strcpy(s, srcdir); strcat(s, "JOTWIN\\JOTWIN.EXE");
    if (_dos_findfirst(s, 0x07, &ft) != 0) { strcpy(errtext, s); return 0; }
    strcpy(d, dest); strcat(d, "\\JOTWIN.EXE");
    add_file(0, s, d, (long)ft.size);
    strcpy(s, srcdir); strcat(s, "README.TXT");
    if (_dos_findfirst(s, 0x07, &ft) != 0) { strcpy(errtext, s); return 0; }
    strcpy(d, dest); strcat(d, "\\README.TXT");
    add_file(2, s, d, (long)ft.size);
    strcpy(s, srcdir); strcat(s, "NOTES");
    notes[0] = dest[0];
    scan_tree(s, notes, 1);
    havenotes = 0;
    { int i; for (i = 0; i < nf; i++) if (fl[i].comp == 1) havenotes = 1; }
    strcpy(d, notes); strcat(d, "\\HOME.TXT");
    keepnotes = fileexists(d);
    return 1;
}

static unsigned long cluster_bytes(void)
{
    struct diskfree_t df;
    if (_dos_getdiskfree(dest[0] - 'A' + 1, &df) != 0) return 2048uL;
    return (unsigned long)df.sectors_per_cluster * df.bytes_per_sector;
}

static unsigned long avail_k(void)
{
    struct diskfree_t df;
    if (_dos_getdiskfree(dest[0] - 'A' + 1, &df) != 0) return 0uL;
    return (unsigned long)df.avail_clusters * ((unsigned long)df.sectors_per_cluster * df.bytes_per_sector / 512uL) / 2uL;
}

static int comp_wanted(int c)
{
    if (c == 1 && (keepnotes || !havenotes)) return 0;
    return opt[c];
}

static unsigned long comp_k(int c)                 /* disk space of a component, in K */
{
    unsigned long cl = cluster_bytes(), t = 0;
    int i;
    for (i = 0; i < nf; i++)
        if (fl[i].comp == c) t += ((unsigned long)fl[i].size + cl - 1) / cl * cl;
    return (t + 1023) / 1024;
}

static unsigned long need_k(void)
{
    unsigned long t = 0;
    int c;
    for (c = 0; c < NCOMP; c++) if (comp_wanted(c)) t += comp_k(c);
    return t;
}

/* ---------------------------------------------------------------- */
/* Program Manager (DDE)                                             */
static DWORD ddeInst;
static HCONV hconv;
static FARPROC ddeCb;

HDDEDATA CALLBACK EXPORT DdeCb(UINT t, UINT f, HCONV c, HSZ a, HSZ b, HDDEDATA d, DWORD x, DWORD y)
{
    (void)t; (void)f; (void)c; (void)a; (void)b; (void)d; (void)x; (void)y;
    return (HDDEDATA)0;
}

static int dde_open(void)
{
    HSZ hs;
    int i;
    if (hconv) return 1;
    if (!ddeInst) {
        ddeCb = MakeProcInstance((FARPROC)DdeCb, hInst);
        if (DdeInitialize(&ddeInst, (PFNCALLBACK)ddeCb, APPCMD_CLIENTONLY, 0L) != DMLERR_NO_ERROR) { ddeInst = 0; return 0; }
    }
    hs = DdeCreateStringHandle(ddeInst, "PROGMAN", CP_WINANSI);
    for (i = 0; i < 25 && !hconv; i++) {          /* Program Manager may still be starting */
        hconv = DdeConnect(ddeInst, hs, hs, NULL);
        if (!hconv) wait_ms(200);
    }
    DdeFreeStringHandle(ddeInst, hs);
    slog(hconv ? "DDE connected" : "DDE no Program Manager", 0);
    return hconv != 0;
}

static int dde_exec(char *cmd)
{
    HDDEDATA r = DdeClientTransaction((LPBYTE)cmd, (DWORD)strlen(cmd) + 1, hconv, 0L, 0, XTYP_EXECUTE, 15000L, NULL);
    slog(r ? "DDE ok " : "DDE failed ", cmd);
    return r != 0;
}

static void dde_groups(HWND lb)
{
    HSZ hs;
    HDDEDATA r;
    DWORD n;
    HGLOBAL hg;
    char far *p;
    char t[44];
    int k;
    if (!dde_open()) return;
    hs = DdeCreateStringHandle(ddeInst, "Groups", CP_WINANSI);
    r = DdeClientTransaction(NULL, 0L, hconv, hs, CF_TEXT, XTYP_REQUEST, 8000L, NULL);
    DdeFreeStringHandle(ddeInst, hs);
    if (!r) return;
    n = DdeGetData(r, NULL, 0L, 0L);
    if (n > 0 && n < 32000L && (hg = GlobalAlloc(GMEM_MOVEABLE, n + 1)) != 0) {
        p = (char far *)GlobalLock(hg);
        DdeGetData(r, (LPBYTE)p, n, 0L);
        p[(unsigned)n] = 0;
        k = 0;
        for (; *p; p++) {
            if (*p == '\r' || *p == '\n') {
                if (k) { t[k] = 0; SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)t); }
                k = 0;
            } else if (k < 40) t[k++] = *p;
        }
        if (k) { t[k] = 0; SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)t); }
        GlobalUnlock(hg); GlobalFree(hg);
    }
    DdeFreeDataHandle(r);
}

static void dde_close(void)
{
    if (hconv) { DdeDisconnect(hconv); hconv = 0; }
    if (ddeInst) { DdeUninitialize(ddeInst); ddeInst = 0; }
    if (ddeCb) { FreeProcInstance(ddeCb); ddeCb = 0; }
}

static int make_group(void)
{
    char c[200];
    if (!dde_open()) return 0;
    strcpy(c, "[CreateGroup("); strcat(c, group); strcat(c, ")]");
    if (!dde_exec(c)) return 0;
    strcpy(c, "[ShowGroup("); strcat(c, group); strcat(c, ",1)]");
    dde_exec(c);
    if (opt[0]) {
        dde_exec("[ReplaceItem(Jotinator)]");          /* fails harmlessly when there is no old icon */
        strcpy(c, "[AddItem("); strcat(c, dest); strcat(c, "\\JOTWIN.EXE,Jotinator,");
        strcat(c, dest); strcat(c, "\\JOTWIN.EXE,0,-1,-1,"); strcat(c, dest); strcat(c, ")]");
        if (!dde_exec(c)) return 0;
    }
    if (opt[2]) {
        dde_exec("[ReplaceItem(Jotinator Read Me)]");
        strcpy(c, "[AddItem(NOTEPAD.EXE "); strcat(c, dest); strcat(c, "\\README.TXT,Jotinator Read Me,NOTEPAD.EXE,0,-1,-1,");
        strcat(c, dest); strcat(c, ")]");
        if (!dde_exec(c)) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- */
/* the full-screen background                                        */
#define NBAND 64
static COLORREF band_color(int i)
{
    int b = 255 - MulDiv(i, 255, NBAND - 1);
    return hPal ? PALETTERGB(0, 0, b) : RGB(0, 0, b);
}

static void make_palette(void)
{
    HDC dc = GetDC(NULL);
    if (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) {
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(LOGPALETTE) + NBAND * sizeof(PALETTEENTRY));
        LOGPALETTE far *lp = (LOGPALETTE far *)GlobalLock(h);
        int i;
        lp->palVersion = 0x300; lp->palNumEntries = NBAND;
        for (i = 0; i < NBAND; i++) {
            lp->palPalEntry[i].peRed = 0; lp->palPalEntry[i].peGreen = 0;
            lp->palPalEntry[i].peBlue = (BYTE)(255 - MulDiv(i, 255, NBAND - 1)); lp->palPalEntry[i].peFlags = 0;
        }
        hPal = CreatePalette(lp);
        GlobalUnlock(h); GlobalFree(h);
    }
    ReleaseDC(NULL, dc);
}

static char *bbhead[5] = {
    "Your notes, linked",
    "A whole notebook at a glance",
    "One notebook for DOS and Windows",
    "A page for every day",
    "Find anything, fast"
};
static char *bbtext[5] = {
    "Type [[Page Name]] anywhere to link to another page.  Double-click a link to follow it; "
    "if the page does not exist yet, Jotinator creates it for you.",
    "Pages can hold subpages, seven levels deep.  The Index on the left shows the whole notebook "
    "as a tree you can open and close.",
    "Every page is a plain text file.  Jotinator for DOS and Jotinator for Windows open the very "
    "same notebook, so your notes go wherever you go.",
    "Press Alt+D and today's journal page opens, filed by year and month.  Jot down what happened "
    "and find it again next year.",
    "Ctrl+F searches every page of the notebook.  Ctrl+B lists all the pages that link to the one "
    "you are reading."
};

static void bb_rect(int i, RECT *r)
{
    RECT cr, dr;
    int w, h, top, bot, x;
    GetClientRect(hMain, &cr);
    w = MulDiv(cr.right, 46, 100); if (w > 460) w = 460; if (w < 260) w = 260;
    {   /* tall enough for this panel's text at this width */
        HDC dc = GetDC(hMain);
        HFONT of = SelectObject(dc, fBbText);
        RECT t;
        t.left = 0; t.top = 0; t.right = w - 68; t.bottom = 0;
        DrawText(dc, bbtext[i], -1, &t, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        SelectObject(dc, of); ReleaseDC(hMain, dc);
        h = t.bottom; if (h < 34) h = 34;
        h += 1 + 10 + 30 + 10 + 1 + 4;
    }
    if (hCopy) {
        GetWindowRect(hCopy, &dr);
        ScreenToClient(hMain, (POINT far *)&dr.left); ScreenToClient(hMain, (POINT far *)&dr.right);
    } else { dr.top = cr.bottom / 2 - 60; dr.bottom = cr.bottom / 2 + 60; }
    if (i % 2 == 0) {                        /* above the gauge, on the left */
        top = titleBottom + 6; bot = dr.top - 6;
        x = cr.right / 14;
        if (bot - top < h) { top = dr.bottom + 6; bot = cr.bottom - 6; }
    } else {                                 /* below the gauge, on the right */
        top = dr.bottom + 6; bot = cr.bottom - 6;
        x = cr.right - cr.right / 14 - w;
        if (bot - top < h) { top = titleBottom + 6; bot = dr.top - 6; }
    }
    r->left = x; r->right = x + w;
    r->top = (bot - top > h) ? top + (bot - top - h) / 2 : top;
    r->bottom = r->top + h;
}

static void hl(HDC dc, int x1, int y1, int x2, int y2, COLORREF c)
{
    HPEN p = CreatePen(PS_SOLID, 1, c), o = SelectObject(dc, p);
    MoveTo(dc, x1, y1); LineTo(dc, x2, y2);
    SelectObject(dc, o); DeleteObject(p);
}

static void bevel(HDC dc, RECT *r, int down)
{
    COLORREF a = down ? RGB(128, 128, 128) : RGB(255, 255, 255), b = down ? RGB(255, 255, 255) : RGB(128, 128, 128);
    hl(dc, r->left, r->top, r->right - 1, r->top, a);
    hl(dc, r->left, r->top, r->left, r->bottom - 1, a);
    hl(dc, r->left + 1, r->top + 1, r->right - 2, r->top + 1, a);
    hl(dc, r->left + 1, r->top + 1, r->left + 1, r->bottom - 2, a);
    hl(dc, r->right - 1, r->top, r->right - 1, r->bottom, b);
    hl(dc, r->left, r->bottom - 1, r->right, r->bottom - 1, b);
    hl(dc, r->right - 2, r->top + 1, r->right - 2, r->bottom - 1, b);
    hl(dc, r->left + 1, r->bottom - 2, r->right - 1, r->bottom - 2, b);
}

static void paint_bb(HDC dc)
{
    RECT r, t;
    HFONT of;
    int pad;
    if (bb < 0) return;
    bb_rect(bb, &r);
    FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
    InflateRect(&r, -1, -1);
    FillRect(dc, &r, hbrGrey);
    bevel(dc, &r, 0);
    pad = 10;
    t.left = r.left + pad; t.top = r.top + pad; t.right = r.right - pad; t.bottom = r.top + pad + 26;
    { RECT s = t; s.bottom = s.top + 22; s.left -= 2; s.right += 2;
      { HBRUSH nb = CreateSolidBrush(RGB(0, 0, 128)); FillRect(dc, &s, nb); DeleteObject(nb); } }
    SetBkMode(dc, TRANSPARENT);
    of = SelectObject(dc, fBbHead);
    SetTextColor(dc, RGB(255, 255, 255));
    t.left += 4; t.bottom = t.top + 22;
    DrawText(dc, bbhead[bb], -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawIcon(dc, r.left + pad + 2, r.top + pad + 32, icoJot);
    SelectObject(dc, fBbText);
    SetTextColor(dc, RGB(0, 0, 0));
    t.left = r.left + pad + 46; t.top = r.top + pad + 30; t.right = r.right - pad; t.bottom = r.bottom - pad;
    DrawText(dc, bbtext[bb], -1, &t, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, of);
}

static void set_bb(int i)
{
    RECT r;
    if (i == bb) return;
    if (bb >= 0) InvalidateRect(hMain, &bbr, FALSE);
    bb = i;
    if (bb >= 0) { bb_rect(bb, &r); bbr = r; InvalidateRect(hMain, &r, FALSE); slog("BILLBOARD ", bbhead[bb]); }
    UpdateWindow(hMain);
}

static void paint_main(HDC dc)
{
    RECT cr, r;
    HBRUSH b;
    HPALETTE op = 0;
    HFONT of;
    int i, x, y, sh;
    GetClientRect(hMain, &cr);
    if (hPal) { op = SelectPalette(dc, hPal, FALSE); RealizePalette(dc); }
    for (i = 0; i < NBAND; i++) {
        r.left = 0; r.right = cr.right;
        r.top = MulDiv(i, cr.bottom, NBAND); r.bottom = MulDiv(i + 1, cr.bottom, NBAND);
        b = CreateSolidBrush(band_color(i));
        FillRect(dc, &r, b);
        DeleteObject(b);
    }
    SetBkMode(dc, TRANSPARENT);
    of = SelectObject(dc, fTitle);
    x = cr.right / 40 + 10; y = cr.bottom / 50 + 6; sh = titleH / 14 + 2;
    SetTextColor(dc, RGB(0, 0, 0));
    TextOut(dc, x + sh, y + sh, APPTITLE, strlen(APPTITLE));
    SetTextColor(dc, RGB(255, 255, 255));
    TextOut(dc, x, y, APPTITLE, strlen(APPTITLE));
    titleBottom = y + titleH + sh + 4;
    SelectObject(dc, of);
    paint_bb(dc);
    if (op) SelectPalette(dc, op, FALSE);
}

LRESULT CALLBACK EXPORT MainProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    switch (m) {
    case WM_PAINT:
        dc = BeginPaint(hw, &ps);
        paint_main(dc);
        EndPaint(hw, &ps);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_QUERYNEWPALETTE:
        if (hPal) {
            dc = GetDC(hw); SelectPalette(dc, hPal, FALSE);
            if (RealizePalette(dc)) InvalidateRect(hw, NULL, FALSE);
            ReleaseDC(hw, dc);
            return 1;
        }
        return 0;
    case WM_PALETTECHANGED:
        if (hPal && (HWND)wp != hw) InvalidateRect(hw, NULL, FALSE);
        return 0;
    case WM_CLOSE:
        return 0;                            /* Setup ends through its dialogs */
    }
    return DefWindowProc(hw, m, wp, lp);
}

/* ---------------------------------------------------------------- */
/* the percent gauge                                                 */
LRESULT CALLBACK EXPORT GaugeProc(HWND hw, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    HDC dc;
    RECT r, a, b;
    char t[8];
    int pct, x;
    HFONT f, of;
    HBRUSH nb;
    DWORD e;
    if (m == WM_USER) { SetWindowWord(hw, 0, (WORD)wp); InvalidateRect(hw, NULL, FALSE); UpdateWindow(hw); return 0; }
    if (m != WM_PAINT) return DefWindowProc(hw, m, wp, lp);
    dc = BeginPaint(hw, &ps);
    GetClientRect(hw, &r);
    pct = (int)GetWindowWord(hw, 0);
    bevel(dc, &r, 1);
    InflateRect(&r, -2, -2);
    x = r.left + MulDiv(r.right - r.left, pct, 100);
    a = r; a.right = x; b = r; b.left = x;
    nb = CreateSolidBrush(RGB(0, 0, 128)); FillRect(dc, &a, nb); DeleteObject(nb);
    FillRect(dc, &b, GetStockObject(WHITE_BRUSH));
    itoa(pct, t, 10); strcat(t, "%");
    f = (HFONT)SendMessage(GetParent(hw), WM_GETFONT, 0, 0L);
    of = f ? SelectObject(dc, f) : 0;
    e = GetTextExtent(dc, t, strlen(t));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    ExtTextOut(dc, (r.left + r.right - (int)LOWORD(e)) / 2, (r.top + r.bottom - (int)HIWORD(e)) / 2, ETO_CLIPPED, &a, t, strlen(t), NULL);
    SetTextColor(dc, RGB(0, 0, 128));
    ExtTextOut(dc, (r.left + r.right - (int)LOWORD(e)) / 2, (r.top + r.bottom - (int)HIWORD(e)) / 2, ETO_CLIPPED, &b, t, strlen(t), NULL);
    if (of) SelectObject(dc, of);
    EndPaint(hw, &ps);
    return 0;
}

/* ---------------------------------------------------------------- */
/* dialogs                                                           */
static void center_dialog(HWND d)
{
    RECT rd;
    int sx = GetSystemMetrics(SM_CXSCREEN), sy = GetSystemMetrics(SM_CYSCREEN);
    GetWindowRect(d, &rd);
    SetWindowPos(d, NULL, (sx - (rd.right - rd.left)) / 2, (sy - (rd.bottom - rd.top)) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

/* grey dialogs: WM_CTLCOLOR handling shared by every dialog */
static BOOL grey(UINT m, WPARAM wp, LPARAM lp, BOOL *res)
{
    int t;
    if (m != WM_CTLCOLOR) return FALSE;
    t = HIWORD(lp);
    if (t == CTLCOLOR_DLG || t == CTLCOLOR_STATIC || t == CTLCOLOR_BTN) {
        SetBkColor((HDC)wp, GREY);
        SetTextColor((HDC)wp, RGB(0, 0, 0));
        *res = (BOOL)hbrGrey;
        return TRUE;
    }
    return FALSE;
}
#define GREY_DLG  { BOOL r_; if (grey(m, wp, lp, &r_)) return r_; }

static void set_sysicon(HWND d, LPCSTR id)
{
    HWND c = GetDlgItem(d, IDC_SYSICON);
    if (c) SendMessage(c, STM_SETICON, (WPARAM)LoadIcon(NULL, id), 0L);
}

static int run_dlg(int id, FARPROC proc, HWND owner)
{
    FARPROC p = MakeProcInstance(proc, hInst);
    int r = DialogBox(hInst, MAKEINTRESOURCE(id), owner ? owner : hMain, (DLGPROC)p);
    FreeProcInstance(p);
    return r;
}

static char *msgtext;
BOOL CALLBACK EXPORT MsgProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { set_sysicon(d, IDI_EXCLAMATION); SetDlgItemText(d, IDC_MSGTEXT, msgtext); center_dialog(d); MessageBeep(MB_ICONEXCLAMATION); return TRUE; }
    if (m == WM_COMMAND && (wp == IDOK || wp == IDCANCEL)) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

static void msg(HWND owner, char *t)
{
    msgtext = t;
    slog("MSG ", t);
    run_dlg(IDD_MSG, (FARPROC)MsgProc, owner);
}

BOOL CALLBACK EXPORT ExitAskProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { set_sysicon(d, IDI_EXCLAMATION); center_dialog(d); return TRUE; }
    if (m == WM_COMMAND) {
        if (wp == IDOK || wp == IDCANCEL) { EndDialog(d, IDOK); return TRUE; }
        if (wp == IDC_EXIT) { EndDialog(d, IDC_EXIT); return TRUE; }
    }
    return FALSE;
}

/* 1 = the user really wants to quit */
static int confirm_exit(HWND owner)
{
    int r = run_dlg(IDD_EXITASK, (FARPROC)ExitAskProc, owner);
    slog(r == IDC_EXIT ? "EXITASK exit" : "EXITASK resume", 0);
    return r == IDC_EXIT;
}

/* Exit Setup / Esc / Close in any step dialog */
#define EXIT_BUTTON \
    if (m == WM_COMMAND && (wp == IDC_EXIT || wp == IDCANCEL)) { \
        if (confirm_exit(d)) EndDialog(d, IDC_EXIT); \
        return TRUE; }

BOOL CALLBACK EXPORT WelcomeProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { center_dialog(d); return TRUE; }
    EXIT_BUTTON
    if (m == WM_COMMAND && wp == IDOK) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

static void trim(char *s)
{
    int n = strlen(s), i = 0;
    while (n > 0 && s[n - 1] == ' ') s[--n] = 0;
    while (s[i] == ' ') i++;
    if (i) memmove(s, s + i, strlen(s + i) + 1);
}

BOOL CALLBACK EXPORT NameProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) {
        SendDlgItemMessage(d, IDC_NAME, EM_LIMITTEXT, 50, 0L);
        SendDlgItemMessage(d, IDC_ORG, EM_LIMITTEXT, 50, 0L);
        SetDlgItemText(d, IDC_NAME, uname); SetDlgItemText(d, IDC_ORG, uorg);
        center_dialog(d);
        return TRUE;
    }
    EXIT_BUTTON
    if (m == WM_COMMAND && wp == IDOK) {
        GetDlgItemText(d, IDC_NAME, uname, 51); trim(uname);
        GetDlgItemText(d, IDC_ORG, uorg, 51); trim(uorg);
        if (!uname[0]) { msg(d, "Please type your name in the Name box."); SetFocus(GetDlgItem(d, IDC_NAME)); return TRUE; }
        EndDialog(d, IDOK);
        return TRUE;
    }
    return FALSE;
}

BOOL CALLBACK EXPORT ConfirmProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) {
        SetDlgItemText(d, IDC_SHOWNAME, uname);
        SetDlgItemText(d, IDC_SHOWORG, uorg[0] ? uorg : "(none)");
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND && wp == IDOK) { EndDialog(d, IDOK); return TRUE; }
    if (m == WM_COMMAND && (wp == IDC_CHANGE || wp == IDCANCEL)) { EndDialog(d, IDC_CHANGE); return TRUE; }
    return FALSE;
}

/* Change Folder: our own folder picker */
static void fp_fill(HWND d)
{
    struct find_t ft;
    char p[90], t[20];
    HWND lb = GetDlgItem(d, IDC_DIRS), cb = GetDlgItem(d, IDC_DRIVES);
    int i, k, sel = 0;
    SetDlgItemText(d, IDC_CURDIR, fp_path);
    SendMessage(lb, WM_SETREDRAW, FALSE, 0L);
    SendMessage(lb, LB_RESETCONTENT, 0, 0L);
    if (strlen(fp_path) > 3) SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)"[..]");
    strcpy(p, fp_path); addsep(p); strcat(p, "*.*");
    if (_dos_findfirst(p, _A_SUBDIR | _A_HIDDEN | _A_SYSTEM, &ft) == 0) {
        do {
            if (!(ft.attrib & _A_SUBDIR) || ft.name[0] == '.') continue;
            strcpy(t, "["); strcat(t, ft.name); strcat(t, "]");
            SendMessage(lb, LB_ADDSTRING, 0, (LPARAM)(char far *)t);
        } while (_dos_findnext(&ft) == 0);
    }
    SendMessage(lb, WM_SETREDRAW, TRUE, 0L);
    InvalidateRect(lb, NULL, TRUE);
    if (SendMessage(cb, CB_GETCOUNT, 0, 0L) == 0) {
        for (i = 0; i < 26; i++) {
            k = GetDriveType(i);
            if (!k) continue;
            t[0] = (char)('a' + i); t[1] = ':'; t[2] = 0;
            SendMessage(cb, CB_ADDSTRING, 0, (LPARAM)(char far *)t);
        }
    }
    k = (int)SendMessage(cb, CB_GETCOUNT, 0, 0L);
    for (i = 0; i < k; i++) {
        SendMessage(cb, CB_GETLBTEXT, i, (LPARAM)(char far *)t);
        if (t[0] - 32 == fp_path[0]) sel = i;
    }
    SendMessage(cb, CB_SETCURSEL, sel, 0L);
}

BOOL CALLBACK EXPORT FolderProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    char t[90], nm[20], np[70];
    int i, l;
    GREY_DLG
    if (m == WM_INITDIALOG) {
        strcpy(fp_path, dest);
        while (strlen(fp_path) > 3 && !direxists(fp_path)) {       /* closest existing parent */
            l = strlen(fp_path);
            while (l > 3 && fp_path[l - 1] != '\\') l--;
            if (l > 3) l--;
            fp_path[l] = 0;
        }
        if (!direxists(fp_path)) { fp_path[1] = ':'; fp_path[2] = '\\'; fp_path[3] = 0; }
        SetDlgItemText(d, IDC_PATH, dest);
        SendDlgItemMessage(d, IDC_PATH, EM_LIMITTEXT, 60, 0L);
        fp_fill(d);
        center_dialog(d);
        return TRUE;
    }
    if (m != WM_COMMAND) return FALSE;
    switch (wp) {
    case IDC_DIRS:
        if (HIWORD(lp) != LBN_DBLCLK) return FALSE;
        i = (int)SendDlgItemMessage(d, IDC_DIRS, LB_GETCURSEL, 0, 0L);
        if (i < 0) return TRUE;
        SendDlgItemMessage(d, IDC_DIRS, LB_GETTEXT, i, (LPARAM)(char far *)nm);
        l = strlen(nm); if (l > 2) { memmove(nm, nm + 1, l - 2); nm[l - 2] = 0; }
        strcpy(t, fp_path);
        if (strcmp(nm, "..") == 0) {
            l = strlen(t);
            while (l > 3 && t[l - 1] != '\\') l--;
            if (l > 3) l--;
            t[l] = 0;
        } else { addsep(t); strcat(t, nm); }
        if (strlen(t) > 50 || !direxists(t)) return TRUE;
        strcpy(fp_path, t);
        SetDlgItemText(d, IDC_PATH, fp_path);
        fp_fill(d);
        return TRUE;
    case IDC_DRIVES:
        if (HIWORD(lp) != CBN_SELCHANGE) return FALSE;
        i = (int)SendDlgItemMessage(d, IDC_DRIVES, CB_GETCURSEL, 0, 0L);
        if (i < 0) return TRUE;
        SendDlgItemMessage(d, IDC_DRIVES, CB_GETLBTEXT, i, (LPARAM)(char far *)t);
        t[0] = (char)(t[0] - 32); t[2] = '\\'; t[3] = 0;
        if (!direxists(t)) { msg(d, "That drive is not ready.  Insert a disk, or pick another drive."); }
        else { strcpy(fp_path, t); SetDlgItemText(d, IDC_PATH, fp_path); }
        fp_fill(d);
        return TRUE;
    case IDOK:
        GetDlgItemText(d, IDC_PATH, t, 70);
        if (!checkpath(t, np)) { msg(d, errtext); return TRUE; }
        if (strlen(np) <= 3) { msg(d, "Please choose a folder, not the root of a drive."); return TRUE; }
        strcpy(dest, np);
        EndDialog(d, IDOK);
        return TRUE;
    case IDCANCEL:
        EndDialog(d, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static void change_folder(HWND d)
{
    if (run_dlg(IDD_FOLDER, (FARPROC)FolderProc, d) == IDOK) {
        notes[0] = dest[0];
        build_list();
        slog("FOLDER ", dest);
        SetDlgItemText(d, IDC_FOLDERTXT, dest);
    }
}

BOOL CALLBACK EXPORT LocationProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { SetDlgItemText(d, IDC_FOLDERTXT, dest); center_dialog(d); return TRUE; }
    EXIT_BUTTON
    if (m == WM_COMMAND && wp == IDC_CHFOLDER) { change_folder(d); return TRUE; }
    if (m == WM_COMMAND && wp == IDOK) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

static void draw_typebtn(DRAWITEMSTRUCT far *di)
{
    RECT r = di->rcItem;
    HDC dc = di->hDC, md;
    HBITMAP ob;
    int down = (di->itemState & ODS_SELECTED) != 0, idx = di->CtlID - IDC_TYPICAL, s, x, y;
    FillRect(dc, &r, hbrGrey);
    FrameRect(dc, &r, GetStockObject(BLACK_BRUSH));
    InflateRect(&r, -1, -1);
    bevel(dc, &r, down);
    s = (r.right - r.left >= 76 && r.bottom - r.top >= 76) ? 64 : 32;
    x = (r.left + r.right - s) / 2 + down; y = (r.top + r.bottom - s) / 2 + down;
    md = CreateCompatibleDC(dc);
    ob = SelectObject(md, bmArt);
    StretchBlt(dc, x, y, s, s, md, idx * 32, 0, 32, 32, SRCCOPY);
    SelectObject(md, ob);
    DeleteDC(md);
    if (di->itemState & ODS_FOCUS) { InflateRect(&r, -4, -4); DrawFocusRect(dc, &r); }
}

BOOL CALLBACK EXPORT TypeProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) {
        SetDlgItemText(d, IDC_FOLDERTXT, dest);
        center_dialog(d);
        SetFocus(GetDlgItem(d, IDC_TYPICAL));
        return FALSE;
    }
    if (m == WM_DRAWITEM) { draw_typebtn((DRAWITEMSTRUCT far *)lp); return TRUE; }
    EXIT_BUTTON
    if (m == WM_COMMAND && (wp == IDC_TYPICAL || wp == IDC_COMPLETE || wp == IDC_CUSTOM)) { EndDialog(d, wp); return TRUE; }
    if (m == WM_COMMAND && wp == IDOK) {           /* Enter: the focused setup type */
        HWND f = GetFocus();
        int id = f ? GetDlgCtrlID(f) : 0;
        if (id >= IDC_TYPICAL && id <= IDC_CUSTOM) EndDialog(d, id);
        return TRUE;
    }
    return FALSE;
}

static void custom_update(HWND d)
{
    char t[80];
    int c;
    for (c = 0; c < NCOMP; c++) opt[c] = (int)SendDlgItemMessage(d, IDC_OPT1 + c, BM_GETCHECK, 0, 0L);
    for (c = 0; c < NCOMP; c++) SetDlgItemText(d, IDC_SIZE1 + c, comp_wanted(c) ? fmtk(comp_k(c)) : "0 K");
    if (keepnotes) {
        strcpy(t, notes); strcat(t, " already holds a notebook; Setup keeps it and does not copy the sample.");
        SetDlgItemText(d, IDC_OPTDESC, t);
    } else if (!havenotes) SetDlgItemText(d, IDC_OPTDESC, "The sample notebook is not on this Setup disk.");
    else { strcpy(t, "The sample notebook goes to "); strcat(t, notes); strcat(t, "."); SetDlgItemText(d, IDC_OPTDESC, t); }
    strcpy(t, "Space required on drive "); strncat(t, dest, 2); strcat(t, "   "); strcat(t, fmtk(need_k()));
    SetDlgItemText(d, IDC_NEED, t);
    strcpy(t, "Space available on drive "); strncat(t, dest, 2); strcat(t, "   "); strcat(t, fmtk(avail_k()));
    SetDlgItemText(d, IDC_AVAIL, t);
}

BOOL CALLBACK EXPORT CustomProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    int c;
    GREY_DLG
    if (m == WM_INITDIALOG) {
        for (c = 0; c < NCOMP; c++) SendDlgItemMessage(d, IDC_OPT1 + c, BM_SETCHECK, opt[c], 0L);
        if (keepnotes || !havenotes) { SendDlgItemMessage(d, IDC_OPT2, BM_SETCHECK, 0, 0L); EnableWindow(GetDlgItem(d, IDC_OPT2), FALSE); }
        SetDlgItemText(d, IDC_FOLDERTXT, dest);
        custom_update(d);
        center_dialog(d);
        return TRUE;
    }
    EXIT_BUTTON
    if (m != WM_COMMAND) return FALSE;
    if (wp >= IDC_OPT1 && wp <= IDC_OPT3) { custom_update(d); return TRUE; }
    if (wp == IDC_CHFOLDER) {
        change_folder(d);
        EnableWindow(GetDlgItem(d, IDC_OPT2), !keepnotes && havenotes);
        if (keepnotes || !havenotes) SendDlgItemMessage(d, IDC_OPT2, BM_SETCHECK, 0, 0L);
        custom_update(d);
        return TRUE;
    }
    if (wp == IDOK) {
        custom_update(d);
        if (!opt[0] && !comp_wanted(1) && !opt[2]) { msg(d, "Please check at least one part to install."); return TRUE; }
        if (need_k() > avail_k()) { msg(d, "There is not enough free space on the drive for the parts you checked.  Clear some of them or choose another folder."); return TRUE; }
        EndDialog(d, IDOK);
        return TRUE;
    }
    return FALSE;
}

static int bad_group(char *g)
{
    for (; *g; g++) if (strchr("()[],\"", *g)) return 1;
    return 0;
}

BOOL CALLBACK EXPORT GroupProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    int i;
    char t[44];
    GREY_DLG
    if (m == WM_INITDIALOG) {
        SendDlgItemMessage(d, IDC_GROUPNAME, EM_LIMITTEXT, 30, 0L);
        SetDlgItemText(d, IDC_GROUPNAME, group);
        center_dialog(d);
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        dde_groups(GetDlgItem(d, IDC_GROUPS));
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }
    EXIT_BUTTON
    if (m != WM_COMMAND) return FALSE;
    if (wp == IDC_GROUPS && (HIWORD(lp) == LBN_SELCHANGE || HIWORD(lp) == LBN_DBLCLK)) {
        i = (int)SendDlgItemMessage(d, IDC_GROUPS, LB_GETCURSEL, 0, 0L);
        if (i >= 0) { SendDlgItemMessage(d, IDC_GROUPS, LB_GETTEXT, i, (LPARAM)(char far *)t); SetDlgItemText(d, IDC_GROUPNAME, t); }
        if (HIWORD(lp) == LBN_DBLCLK) PostMessage(d, WM_COMMAND, IDOK, 0L);
        return TRUE;
    }
    if (wp == IDOK) {
        GetDlgItemText(d, IDC_GROUPNAME, t, 31); trim(t);
        if (!t[0]) { msg(d, "Please type the name of a program group."); return TRUE; }
        if (bad_group(t)) { msg(d, "A group name cannot contain ( ) [ ] , or quotation marks."); return TRUE; }
        strcpy(group, t);
        EndDialog(d, IDOK);
        return TRUE;
    }
    return FALSE;
}

BOOL CALLBACK EXPORT CopyProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { center_dialog(d); return TRUE; }
    if (m == WM_COMMAND && wp == IDCANCEL) { cancelreq = 1; return TRUE; }
    return FALSE;
}

static char *donetext, *notdtext;
BOOL CALLBACK EXPORT DoneProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) {
        SetDlgItemText(d, IDC_DONETEXT, donetext);
        if (!opt[0]) ShowWindow(GetDlgItem(d, IDC_RUN), SW_HIDE);
        center_dialog(d);
        return TRUE;
    }
    if (m == WM_COMMAND && (wp == IDOK || wp == IDCANCEL || wp == IDC_RUN)) { EndDialog(d, wp == IDCANCEL ? IDOK : wp); return TRUE; }
    return FALSE;
}

BOOL CALLBACK EXPORT NotDoneProc(HWND d, UINT m, WPARAM wp, LPARAM lp)
{
    GREY_DLG
    if (m == WM_INITDIALOG) { set_sysicon(d, IDI_HAND); SetDlgItemText(d, IDC_NOTDTEXT, notdtext); center_dialog(d); return TRUE; }
    if (m == WM_COMMAND && (wp == IDOK || wp == IDCANCEL)) { EndDialog(d, IDOK); return TRUE; }
    return FALSE;
}

/* ---------------------------------------------------------------- */
/* copying                                                           */
static int dir_of(char *p, char *out)
{
    int l;
    strcpy(out, p);
    l = strlen(out);
    while (l > 3 && out[l - 1] != '\\') l--;
    if (l > 3) l--;
    out[l] = 0;
    return l;
}

/* 1 = done, 0 = error (errtext), -1 = the user quit */
static int copy_files(void)
{
    unsigned long total = 0, done = 0;
    int i, n, k, rc = 1;
    HFILE in, out;
    char dir[80];
    FARPROC cp;
    unsigned dt, tm;
    int nw = 0, nd = 0;
    for (i = 0; i < nf; i++) if (comp_wanted(fl[i].comp)) { total += (unsigned long)fl[i].size + FILECOST; nw++; }
    if (total == 0) total = 1;
    cp = MakeProcInstance((FARPROC)CopyProc, hInst);
    hCopy = CreateDialog(hInst, MAKEINTRESOURCE(IDD_COPY), hMain, (DLGPROC)cp);
    EnableWindow(hMain, FALSE);
    EnableWindow(hCopy, TRUE);
    set_bb(0);
    for (i = 0; i < nf && rc == 1; i++) {
        if (!comp_wanted(fl[i].comp)) continue;
        SetDlgItemText(hCopy, IDC_FILE, fl[i].dst);
        slog("COPY ", fl[i].dst);
        dir_of(fl[i].dst, dir);
        if (!direxists(dir) && !mkdirs(dir)) { strcpy(errtext, "Setup could not create the folder "); strcat(errtext, dir); strcat(errtext, "."); rc = 0; break; }
        in = _lopen(fl[i].src, OF_READ | OF_SHARE_DENY_WRITE);
        if (in == HFILE_ERROR) in = _lopen(fl[i].src, OF_READ);
        if (in == HFILE_ERROR) { strcpy(errtext, "Setup could not read "); strcat(errtext, fl[i].src); strcat(errtext, ".  Check the Setup disk."); rc = 0; break; }
        {   OFSTRUCT of;
            newf[i] = (char)(OpenFile(fl[i].dst, &of, OF_EXIST) == HFILE_ERROR);
        }
        out = _lcreat(fl[i].dst, 0);
        if (out == HFILE_ERROR) {
            _lclose(in);
            strcpy(errtext, "Setup could not write "); strcat(errtext, fl[i].dst);
            strcat(errtext, ".  If Jotinator is running, close it and run Setup again.");
            rc = 0; break;
        }
        for (;;) {
            n = _lread(in, cbuf, sizeof(cbuf));
            if (n == (int)HFILE_ERROR) { strcpy(errtext, "Setup could not read "); strcat(errtext, fl[i].src); strcat(errtext, "."); rc = 0; break; }
            if (n == 0) break;
            if ((k = _lwrite(out, cbuf, n)) != n) { strcpy(errtext, "The disk is full: Setup could not write "); strcat(errtext, fl[i].dst); strcat(errtext, "."); rc = 0; break; }
            done += (unsigned long)n;
            SendDlgItemMessage(hCopy, IDC_GAUGE, WM_USER, (WPARAM)(done * 100uL / total), 0L);
            pump();
            if (cancelreq) {
                cancelreq = 0;
                if (confirm_exit(hCopy)) { rc = -1; break; }
            }
        }
        if (_dos_getftime(in, &dt, &tm) == 0) _dos_setftime(out, dt, tm);
        _lclose(in); _lclose(out);
        if (rc != 1) { if (newf[i]) OpenFile(fl[i].dst, (OFSTRUCT far *)cbuf, OF_DELETE); newf[i] = 0; break; }
        done += FILECOST;
        SendDlgItemMessage(hCopy, IDC_GAUGE, WM_USER, (WPARAM)(done * 100uL / total), 0L);
        nd++;                        /* billboards change with the number of files copied */
        if (nd < nw) set_bb(nd * 5 / nw);
        if (pace) {
            wait_ms(pace);
            if (cancelreq) { cancelreq = 0; if (confirm_exit(hCopy)) rc = -1; }
        }
    }
    if (rc == 1) { SendDlgItemMessage(hCopy, IDC_GAUGE, WM_USER, 100, 0L); wait_ms(pace ? pace : 300); cancelreq = 0; }
    EnableWindow(hMain, TRUE);
    DestroyWindow(hCopy); hCopy = 0;
    FreeProcInstance(cp);
    set_bb(-1);
    if (rc != 1) rollback();      /* Setup stopped half way: take back what this run copied */
    return rc;
}

static void write_ini(void)
{
    char t[80];
    WritePrivateProfileString("Setup", "Name", uname, INIFILE);
    WritePrivateProfileString("Setup", "Organization", uorg, INIFILE);
    WritePrivateProfileString("Setup", "Folder", dest, INIFILE);
    if (comp_wanted(1)) {
        GetPrivateProfileString("Recent", "1", "", t, sizeof(t), INIFILE);
        if (!t[0]) WritePrivateProfileString("Recent", "1", notes, INIFILE);
    }
    WritePrivateProfileString(NULL, NULL, NULL, INIFILE);
}

/* ---------------------------------------------------------------- */
static int run_setup(void)
{
    int r, c;
    char t[200];
    static char donebuf[200];
    if (!build_list()) {
        strcpy(t, "Setup cannot find "); strcat(t, errtext);
        strcat(t, ".  Run SETUP.EXE from the folder (or disk) that holds JOTWIN\\, NOTES\\ and README.TXT.");
        notdtext = t; slog("ABORT missing ", errtext);
        run_dlg(IDD_NOTDONE, (FARPROC)NotDoneProc, 0);
        return 0;
    }
    GetPrivateProfileString("Setup", "Name", "", uname, sizeof(uname), INIFILE);
    GetPrivateProfileString("Setup", "Organization", "", uorg, sizeof(uorg), INIFILE);
    GetPrivateProfileString("Setup", "Folder", dest, t, 60, INIFILE);
    if (checkpath(t, dest)) build_list();
    if (run_dlg(IDD_WELCOME, (FARPROC)WelcomeProc, 0) != IDOK) goto quit;
    slog("WELCOME continue", 0);
    for (;;) {
        if (run_dlg(IDD_NAME, (FARPROC)NameProc, 0) != IDOK) goto quit;
        slog("NAME ", uname); slog("ORG ", uorg);
        if (run_dlg(IDD_CONFIRM, (FARPROC)ConfirmProc, 0) == IDOK) break;
        slog("CONFIRM change", 0);
    }
    slog("CONFIRM ok", 0);
    if (run_dlg(IDD_LOCATION, (FARPROC)LocationProc, 0) != IDOK) goto quit;
    slog("LOCATION ", dest);
    for (;;) {
        r = run_dlg(IDD_TYPE, (FARPROC)TypeProc, 0);
        if (r == IDC_EXIT || r <= 0) goto quit;
        stype = r - IDC_TYPICAL;
        slog("TYPE ", stype == 0 ? "typical" : stype == 1 ? "complete" : "custom");
        if (stype == 0) { opt[0] = 1; opt[1] = 0; opt[2] = 1; }
        if (stype == 1) { opt[0] = opt[1] = opt[2] = 1; }
        if (stype == 2) {
            if (run_dlg(IDD_CUSTOM, (FARPROC)CustomProc, 0) != IDOK) goto quit;
            for (c = 0; c < NCOMP; c++) { strcpy(t, compname[c]); strcat(t, opt[c] ? " on" : " off"); slog("CUSTOM ", t); }
        }
        if (need_k() <= avail_k()) break;
        msg(hMain, "There is not enough free space on the drive.  Choose Custom and clear some parts, or choose another folder.");
    }
    if (opt[0] || opt[2]) {
        if (run_dlg(IDD_GROUP, (FARPROC)GroupProc, 0) != IDOK) goto quit;
        slog("GROUP ", group);
    }
    r = copy_files();
    if (r < 0) goto quit;
    if (r == 0) {
        notdtext = errtext; slog("ABORT ", errtext);
        run_dlg(IDD_NOTDONE, (FARPROC)NotDoneProc, 0);
        return 0;
    }
    write_ini();
    strcpy(donebuf, "");
    if (opt[0] || opt[2]) {
        SetCursor(LoadCursor(NULL, IDC_WAIT));
        if (make_group()) { strcpy(donebuf, "The Jotinator icons are in the \""); strcat(donebuf, group); strcat(donebuf, "\" group.  "); slog("GROUP created ", group); }
        else {
            strcpy(t, "Setup could not add the icons to Program Manager.  Add "); strcat(t, dest);
            strcat(t, "\\JOTWIN.EXE yourself with File > New in Program Manager.");
            msg(hMain, t);
        }
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        dde_close();
    }
    if (opt[0]) { strcat(donebuf, "Jotinator is in "); strcat(donebuf, dest); strcat(donebuf, "."); }
    else { strcat(donebuf, "The files are in "); strcat(donebuf, dest); strcat(donebuf, "."); }
    if (comp_wanted(1)) { strcat(donebuf, "  Sample notebook: "); strcat(donebuf, notes); strcat(donebuf, "."); }
    donetext = donebuf;
    slog("DONE ", donebuf);
    r = run_dlg(IDD_DONE, (FARPROC)DoneProc, 0);
    {   /* WIN SETUP.EXE starts Program Manager minimized: bring it up to show the new group */
        HWND pm = FindWindow("Progman", NULL);
        if (pm && IsIconic(pm) && (opt[0] || opt[2])) ShowWindow(pm, SW_RESTORE);
    }
    if (r == IDC_RUN) {
        strcpy(t, dest); strcat(t, "\\JOTWIN.EXE");
        slog("RUN ", t);
        WinExec(t, SW_SHOWNORMAL);
    }
    return 1;
quit:
    dde_close();
    notdtext = "You can run Setup again at any time to install Jotinator for Windows.";
    slog("NOTDONE", 0);
    run_dlg(IDD_NOTDONE, (FARPROC)NotDoneProc, 0);
    return 0;
}

int PASCAL WinMain(HINSTANCE hi, HINSTANCE hprev, LPSTR cmdl, int show)
{
    WNDCLASS wc;
    char cl[128], *s;
    int cy, l;
    hInst = hi;
    (void)show;
    if (hprev) {
        HWND w = FindWindow("JotSetupMain", NULL);
        if (w) { BringWindowToTop(w); }
        return 0;
    }
    _fstrncpy(cl, cmdl, sizeof(cl) - 1); cl[sizeof(cl) - 1] = 0;
    for (s = strtok(cl, " \t"); s; s = strtok(NULL, " \t")) {
        if ((s[0] == '/' || s[0] == '-') && (s[1] == 'L' || s[1] == 'l') && !s[2]) logging = 1;
        else if ((s[0] == '/' || s[0] == '-') && strnicmp(s + 1, "PACE:", 5) == 0) pace = atoi(s + 6);
    }
    if (pace < 0 || pace > 5000) pace = 0;
    GetModuleFileName(hi, srcdir, sizeof(srcdir) - 20);
    l = strlen(srcdir);
    while (l > 0 && srcdir[l - 1] != '\\') l--;
    srcdir[l] = 0; upcase(srcdir);
    slog("START Jotinator for Windows Setup 1.00 from ", srcdir);
    SetErrorMode(1);

    hbrGrey = CreateSolidBrush(GREY);
    cy = GetSystemMetrics(SM_CYSCREEN);
    titleH = cy / 13; if (titleH < 28) titleH = 28; if (titleH > 80) titleH = 80;
    fTitle = CreateFont(-titleH, 0, 0, 0, FW_BOLD, TRUE, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                        PROOF_QUALITY, VARIABLE_PITCH | FF_SWISS, "Arial");
    fBbHead = CreateFont(-15, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         DEFAULT_QUALITY, VARIABLE_PITCH | FF_SWISS, "Arial");
    fBbText = CreateFont(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         DEFAULT_QUALITY, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
    bmArt = LoadBitmap(hi, MAKEINTRESOURCE(IDB_ART));
    icoJot = LoadIcon(hi, MAKEINTRESOURCE(IDI_JOT));
    make_palette();

    memset(&wc, 0, sizeof(wc));
    wc.hInstance = hi;
    wc.lpfnWndProc = (WNDPROC)MainProc;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(hi, MAKEINTRESOURCE(IDI_SETUP));
    wc.lpszClassName = "JotSetupMain";
    if (!RegisterClass(&wc)) return 1;
    wc.lpfnWndProc = (WNDPROC)GaugeProc;
    wc.hIcon = NULL; wc.cbWndExtra = 2;
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "JotGauge";
    if (!RegisterClass(&wc)) return 1;

    hMain = CreateWindow("JotSetupMain", APPTITLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                         0, 0, GetSystemMetrics(SM_CXSCREEN), cy, NULL, NULL, hi, NULL);
    if (!hMain) return 1;
    ShowWindow(hMain, SW_SHOWMAXIMIZED);
    UpdateWindow(hMain);
    run_setup();
    slog("EXIT", 0);
    DestroyWindow(hMain);
    if (hPal) DeleteObject(hPal);
    DeleteObject(hbrGrey); DeleteObject(fTitle); DeleteObject(fBbHead); DeleteObject(fBbText);
    if (bmArt) DeleteObject(bmArt);
    return 0;
}
