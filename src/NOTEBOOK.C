/*
 * NOTEBOOK.C - Jotinator for Windows: the notebook engine
 *
 * The on-disk format is the one of the DOS program JOTINATR.EXE (same
 * project, same author), so one notebook works with both:
 *     NOTES\HOME.TXT              page  "Home"
 *     NOTES\PROJECTS.TXT          page  "Projects"
 *     NOTES\PROJECTS\IDEAS.TXT    page  "Projects:Ideas"
 * The first line of a page, "= Title =", holds its long title.  Files
 * are plain text with CR LF line ends in the DOS code page; inside the
 * program the text uses LF only and the Windows (ANSI) character set.
 *
 * Copyright (c) 2026 Jotinator Project.  MIT License (see README.TXT).
 */
#include <windows.h>
#include <string.h>
#include <dos.h>
#include <direct.h>
#include <stdio.h>
#include "JOTWIN.H"

NODE nd[MAXN];
char root[70];
int treefull;
char far *buf;
unsigned tlen;
int cur = -1, dirty, oemraw;
char far *sbuf;
unsigned sbuflen;
char tbuf[100];
int rnode[MAXCOMP], rcs[MAXCOMP], rcl[MAXCOMP], rnc;
char lbuf[MAXL + 2];
unsigned char lat[MAXL + 2];
int bulletpos, chkpos;
RES res[MAXRES];
int nres;
char hist[HMAX][KEYLEN];
int hpos = -1, hcnt;
char recent[NRECENT][64];
int nrecent;
char pverr[80];
char msg[120];
int mvlist[MAXN], nmv;

static HGLOBAL hbuf, hsbuf;
static char iob[1024];
static char pbuf[160], pbuf2[160];
static char numbuf[8];
static unsigned char o2a[256], a2o[256], rtsafe[256];

#define AT(i) (buf[i])

/* ---------------------------------------------------------------- */
int nb_init(void)
{
    char t[130];
    int i;
    hbuf = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (DWORD)BUFSZ + 16);
    hsbuf = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (DWORD)BUFSZ + 16);
    if (!hbuf || !hsbuf) return 0;
    buf = (char far *)GlobalLock(hbuf);
    sbuf = (char far *)GlobalLock(hsbuf);
    if (!buf || !sbuf) return 0;
    /* code page tables: DOS (OEM) <-> Windows (ANSI), upper half only */
    for (i = 0; i < 256; i++) { o2a[i] = (unsigned char)i; a2o[i] = (unsigned char)i; rtsafe[i] = 1; }
    for (i = 0; i < 128; i++) t[i] = (char)(128 + i);
    t[128] = 0;
    OemToAnsi(t, t);
    for (i = 0; i < 128; i++) o2a[128 + i] = (unsigned char)t[i];
    for (i = 0; i < 128; i++) t[i] = (char)(128 + i);
    t[128] = 0;
    AnsiToOem(t, t);
    for (i = 0; i < 128; i++) a2o[128 + i] = (unsigned char)t[i];
    for (i = 128; i < 256; i++) rtsafe[i] = (a2o[o2a[i]] == (unsigned char)i) && o2a[i] >= 32;
    newbuffer();
    return 1;
}

void nb_done(void)
{
    if (hbuf) { GlobalUnlock(hbuf); GlobalFree(hbuf); hbuf = 0; }
    if (hsbuf) { GlobalUnlock(hsbuf); GlobalFree(hsbuf); hsbuf = 0; }
}

/* ---------------------------------------------------------------- */
/* small helpers                                                     */
char *fmtnum(unsigned v, int width)
{
    int i;
    for (i = width - 1; i >= 0; i--) { numbuf[i] = (char)('0' + v % 10); v /= 10; }
    numbuf[width] = 0;
    return numbuf;
}

char *fmtn(unsigned v)
{
    char *q = fmtnum(v, 5);
    while (*q == '0' && q[1]) q++;
    return q;
}

int upc(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int lowc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
void strupr_(char *s) { for (; *s; s++) *s = (char)upc(*s); }

void setmsg(char *a, char *b)
{
    msg[0] = 0;
    strncat(msg, a, 100);
    if (b) strncat(msg, b, 118 - strlen(msg));
}

int titleeq(char *t, char *c, int n)
{
    int a, b;
    while (n > 0) {
        a = upc((unsigned char)*t); b = upc((unsigned char)*c);
        if (a == '_') a = ' ';
        if (b == '_') b = ' ';
        if (a != b || a == 0) return 0;
        t++; c++; n--;
    }
    return *t == 0;
}

int ifind(char *hay, int hl, char *nee)
{
    int nl = strlen(nee), i, j;
    if (nl == 0) return -1;
    for (i = 0; i + nl <= hl; i++) {
        for (j = 0; j < nl; j++) if (upc((unsigned char)hay[i + j]) != upc((unsigned char)nee[j])) break;
        if (j == nl) return i;
    }
    return -1;
}

void addsep(char *p)
{
    int l = strlen(p);
    if (l > 0 && p[l - 1] != '\\' && p[l - 1] != ':') { p[l] = '\\'; p[l + 1] = 0; }
}

/* ---------------------------------------------------------------- */
/* page text buffer                                                  */
void newbuffer(void)
{
    tlen = 0; buf[0] = 0; dirty = 0; oemraw = 0;
}

unsigned linestart(unsigned p)
{
    while (p > 0 && AT(p - 1) != '\n') p--;
    return p;
}

unsigned lineend(unsigned p)
{
    while (p < tlen && AT(p) != '\n') p++;
    return p;
}

unsigned line_offset(unsigned ln)
{
    unsigned p = 0, l = 0;
    while (l < ln && p < tlen) { if (AT(p) == '\n') l++; p++; }
    return p;
}

int buf_insert(unsigned at, char *s, unsigned n)
{
    if ((unsigned long)tlen + n >= BUFSZ) { ui_error("Out of memory: page too large.", 0); return 0; }
    if (at > tlen) at = tlen;
    _fmemmove(buf + at + n, buf + at, tlen - at);
    _fmemcpy(buf + at, s, n);
    tlen += n; buf[tlen] = 0;
    dirty = 1;
    return 1;
}

void buf_delete(unsigned a, unsigned b)
{
    if (b > tlen) b = tlen;
    if (b <= a) return;
    _fmemmove(buf + a, buf + b, tlen - b);
    tlen -= b - a; buf[tlen] = 0;
    dirty = 1;
}

unsigned search_text(char *s, unsigned from)
{
    unsigned n = tlen, len = strlen(s), i, j;
    int pass;
    if (len == 0 || len > n) return NOPOS;
    if (from > n) from = 0;
    for (pass = 0; pass < 2; pass++) {
        for (i = pass ? 0 : from; i + len <= n; i++) {
            if (pass && i >= from) break;
            for (j = 0; j < len; j++) if (upc((unsigned char)AT(i + j)) != upc((unsigned char)s[j])) break;
            if (j == len) return i;
        }
    }
    return NOPOS;
}

/* ---------------------------------------------------------------- */
/* tree helpers                                                      */
static int alloc_node(void)
{
    int i;
    for (i = 1; i < MAXN; i++)
        if (!(nd[i].flags & F_USED)) {
            _fmemset(&nd[i], 0, sizeof(NODE));
            nd[i].flags = F_USED; nd[i].parent = -1; nd[i].child = -1; nd[i].next = -1;
            return i;
        }
    treefull = 1;
    return -1;
}

static void link_child(int par, int c)
{
    int *pp = &nd[par].child;
    while (*pp >= 0 && strcmp(nd[*pp].name, nd[c].name) < 0) pp = &nd[*pp].next;
    nd[c].next = *pp; *pp = c; nd[c].parent = par;
}

void unlink_child(int c)
{
    int *pp = &nd[nd[c].parent].child;
    while (*pp >= 0 && *pp != c) pp = &nd[*pp].next;
    if (*pp == c) *pp = nd[c].next;
    nd[c].next = -1;
}

void free_subtree(int n)
{
    int c = nd[n].child, nx;
    while (c >= 0) { nx = nd[c].next; free_subtree(c); c = nx; }
    nd[n].flags = 0;
}

int depth(int n)
{
    int d = 0;
    while (n > 0) { d++; n = nd[n].parent; }
    return d;
}

int isancestor(int a, int n)
{
    while (n >= 0) { if (n == a) return 1; n = nd[n].parent; }
    return 0;
}

int dfs_next(int n)
{
    if (nd[n].child >= 0) return nd[n].child;
    while (n > 0 && nd[n].next < 0) n = nd[n].parent;
    return (n > 0) ? nd[n].next : -1;
}

int npages(void)
{
    int i, c = 0;
    for (i = 1; i < MAXN; i++) if (nd[i].flags & F_USED) c++;
    return c;
}

/* 1-based position of page n in index order */
int page_index(int n)
{
    int c, k = 1;
    for (c = nd[ROOT].child; c > 0; c = dfs_next(c), k++) if (c == n) return k;
    return 0;
}

int child_count(int n)
{
    int c, k = 1;
    for (c = nd[n].child; c >= 0; c = nd[c].next) k += child_count(c);
    return k;
}

int findname(int par, char *nm)
{
    int c;
    for (c = nd[par].child; c >= 0; c = nd[c].next)
        if (strcmp(nd[c].name, nm) == 0) return c;
    return -1;
}

int findchild(int par, char *s, int n)
{
    int c, i;
    char nm[9];
    for (c = nd[par].child; c >= 0; c = nd[c].next)
        if (titleeq(nd[c].title, s, n)) return c;
    if (n <= 8) {
        for (i = 0; i < n; i++) nm[i] = (char)upc(s[i] == ' ' ? '_' : s[i]);
        nm[n] = 0;
        return findname(par, nm);
    }
    return -1;
}

int npath(int n, char *out, int kind)
{
    int chain[20], k = 0, i;
    strcpy(out, root);
    while (n > 0 && k < 20) { chain[k++] = n; n = nd[n].parent; }
    for (i = k - 1; i >= 0; i--) {
        if (strlen(out) > 120) return 0;
        addsep(out); strcat(out, nd[chain[i]].name);
    }
    if (kind) strcat(out, ".TXT");
    return strlen(out) <= MAXPATH;
}

void nkey(int n, char *out)
{
    int chain[20], k = 0, i;
    out[0] = 0;
    while (n > 0 && k < 20) { chain[k++] = n; n = nd[n].parent; }
    for (i = k - 1; i >= 0; i--) {
        if (strlen(out) + 10 >= KEYLEN) break;
        strcat(out, nd[chain[i]].name);
        if (i) strcat(out, "\\");
    }
}

int findkey(char *k)
{
    int n = ROOT, i;
    char nm[9];
    while (*k) {
        for (i = 0; *k && *k != '\\' && i < 8; ) nm[i++] = *k++;
        nm[i] = 0;
        if (*k == '\\') k++;
        n = findname(n, nm);
        if (n < 0) return -1;
    }
    return (n == ROOT) ? -1 : n;
}

void dispath(int n, char *out, int max)
{
    int chain[20], k = 0, i;
    out[0] = 0;
    while (n > 0 && k < 20) { chain[k++] = n; n = nd[n].parent; }
    for (i = k - 1; i >= 0; i--) {
        if ((int)(strlen(out) + strlen(nd[chain[i]].title) + 1) >= max) { strcat(out, ":..."); break; }
        strcat(out, ":"); strcat(out, nd[chain[i]].title);
    }
}

static void prettify(int n)
{
    char *s = nd[n].name, *t = nd[n].title;
    int first = 1;
    for (; *s; s++, t++) {
        if (*s == '_') { *t = ' '; first = 1; continue; }
        *t = (char)(first ? *s : lowc(*s));
        first = 0;
    }
    *t = 0;
}

static int hdrline(char *s)
{
    return strncmp(s, "Content-Type:", 13) == 0 || strncmp(s, "Wiki-Format:", 12) == 0 ||
           strncmp(s, "Creation-Date:", 14) == 0;
}

static int heading_title(char far *s, unsigned len, char *out)
{
    unsigned i = 0, j;
    if (len == 0 || s[0] != '=') return 0;
    while (i < len && (s[i] == '=' || s[i] == ' ')) i++;
    while (len > i && (s[len - 1] == '=' || s[len - 1] == ' ' || s[len - 1] == '\r')) len--;
    if (len - i > TITLEN) len = i + TITLEN;
    for (j = 0; i < len; i++) {
        if (s[i] == '[' || s[i] == ']' || s[i] == ':' || s[i] == '|') out[j++] = '-';
        else out[j++] = s[i];
    }
    out[j] = 0;
    return j > 0;
}

/* OEM -> ANSI for a title read from disk (display only) */
static void title_o2a(char *t)
{
    for (; *t; t++) if ((unsigned char)*t >= 128) *t = (char)o2a[(unsigned char)*t];
}

static void readtitle(int n, char *path)
{
    HFILE fh;
    int got;
    char *s, *e;
    nd[n].title[0] = 0;
    fh = _lopen(path, OF_READ);
    if (fh != HFILE_ERROR) {
        got = _lread(fh, iob, sizeof(iob) - 1);
        if (got < 0) got = 0;
        _lclose(fh);
        iob[got] = 0;
        s = iob;
        for (;;) {
            e = s;
            while (*e && *e != '\n' && *e != '\r') e++;
            if (e == s) { if (!*e) break; s = e + 1; continue; }
            if (hdrline(s)) { s = *e ? e + 1 : e; continue; }
            break;
        }
        e = s;
        while (*e && *e != '\n' && *e != '\r') e++;
        heading_title((char far *)s, (unsigned)(e - s), nd[n].title);
        title_o2a(nd[n].title);
    }
    if (!nd[n].title[0]) prettify(n);
}

/* ---------------------------------------------------------------- */
/* scanning the notebook directory                                   */
static char spath[160];

static void scandir_(int par, int lvl)
{
    struct find_t ft;
    int c, l, isdir;
    char nm[13], *dot;

    l = strlen(spath);
    if (l > MAXPATH) return;
    addsep(spath); strcat(spath, "*.*");
    if (_dos_findfirst(spath, _A_SUBDIR, &ft) == 0) {
        do {
            if (ft.name[0] == '.') continue;
            isdir = (ft.attrib & _A_SUBDIR) != 0;
            strcpy(nm, ft.name);
            strupr_(nm);
            dot = strchr(nm, '.');
            if (isdir) { if (dot) continue; }
            else { if (!dot || strcmp(dot, ".TXT") != 0 || dot == nm) continue; *dot = 0; }
            if (strlen(nm) > 8) continue;
            c = findname(par, nm);
            if (c < 0) {
                c = alloc_node();
                if (c < 0) continue;
                strcpy(nd[c].name, nm);
                link_child(par, c);
            }
            nd[c].flags |= isdir ? F_DIR : F_FILE;
            if (!isdir) {
                spath[l] = 0; addsep(spath); strcat(spath, ft.name);
                readtitle(c, spath);
                spath[l] = 0; addsep(spath); strcat(spath, "*.*");
            }
        } while (_dos_findnext(&ft) == 0);
    }
    spath[l] = 0;
    for (c = nd[par].child; c >= 0; c = nd[c].next) {
        if (!(nd[c].flags & F_FILE) && !nd[c].title[0]) prettify(c);
        if ((nd[c].flags & F_DIR) && lvl < 12) {
            addsep(spath); strcat(spath, nd[c].name);
            scandir_(c, lvl + 1);
            spath[l] = 0;
        }
    }
}

void scan_notebook(void)
{
    _fmemset(nd, 0, sizeof(nd));
    nd[ROOT].flags = F_USED | F_DIR; nd[ROOT].parent = -1;
    nd[ROOT].child = -1; nd[ROOT].next = -1;
    treefull = 0;
    strcpy(spath, root);
    scandir_(ROOT, 0);
}

/* ---------------------------------------------------------------- */
/* creating pages                                                    */
static int isdevice(char *nm)
{
    static char *dev[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4",
                           "LPT1", "LPT2", "LPT3", "CLOCK$", 0 };
    int i;
    for (i = 0; dev[i]; i++) if (strcmp(dev[i], nm) == 0) return 1;
    return 0;
}

int taken(int par, char *nm)
{
    struct find_t ft;
    if (findname(par, nm) >= 0 || isdevice(nm)) return 1;
    npath(par, pbuf2, 0); addsep(pbuf2); strcat(pbuf2, nm);
    if (_dos_findfirst(pbuf2, _A_SUBDIR, &ft) == 0) return 1;
    strcat(pbuf2, ".TXT");
    if (_dos_findfirst(pbuf2, 0, &ft) == 0) return 1;
    return 0;
}

void makename(int par, char *title, char *out)
{
    char base[9], suf[5];
    int i, j = 0, k, us = 0;
    for (i = 0; title[i] && j < 8; i++) {
        int c = upc((unsigned char)title[i]);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') { base[j++] = (char)c; us = 0; }
        else if ((c == ' ' || c == '_') && j > 0 && !us) { base[j++] = '_'; us = 1; }
    }
    while (j > 0 && base[j - 1] == '_') j--;
    base[j] = 0;
    if (!j) strcpy(base, "PAGE");
    strcpy(out, base);
    if (!taken(par, out)) return;
    for (k = 1; k < 1000; k++) {
        suf[0] = '~'; strcpy(suf + 1, fmtn(k));
        strcpy(out, base);
        out[8 - strlen(suf)] = 0;
        strcat(out, suf);
        if (!taken(par, out)) return;
    }
}

/* write an ANSI string as an OEM text file */
int writetext(char *path, char *s)
{
    HFILE fh;
    unsigned n = strlen(s), i;
    int ok;
    char far *t;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (DWORD)n + 1);
    if (!h) return 0;
    t = (char far *)GlobalLock(h);
    for (i = 0; i < n; i++) t[i] = (char)a2o[(unsigned char)s[i]];
    fh = _lcreat(path, 0);
    ok = 0;
    if (fh != HFILE_ERROR) {
        ok = (_lwrite(fh, t, n) == n);
        if (_lclose(fh) != 0) ok = 0;
    }
    GlobalUnlock(h); GlobalFree(h);
    return ok;
}

static int ensure_dir(int par)
{
    if (par == ROOT || (nd[par].flags & F_DIR)) return 1;
    if (!npath(par, pbuf2, 0)) return 0;
    mkdir(pbuf2);
    nd[par].flags |= F_DIR;
    return 1;
}

int create_page(int par, char *title, char *name)
{
    int c, i;
    char nm[9], t[TITLEN + 1], body[TITLEN + 12];
    for (i = 0; title[i] && i < TITLEN; i++)
        t[i] = (char)((title[i] == ':' || title[i] == '[' || title[i] == ']' || title[i] == '|') ? '-' : title[i]);
    t[i] = 0;
    while (i > 0 && t[i - 1] == ' ') t[--i] = 0;
    { char *p = t; while (*p == ' ') p++; if (p != t) memmove(t, p, strlen(p) + 1); }
    if (!t[0]) strcpy(t, "Untitled");
    if (depth(par) >= MAXDEPTH) { ui_error("Pages can be nested at most 7 levels deep.", 0); return -1; }
    if (name) strcpy(nm, name); else makename(par, t, nm);
    c = alloc_node();
    if (c < 0) { ui_error("Too many pages in this notebook.", 0); return -1; }
    strcpy(nd[c].name, nm); strcpy(nd[c].title, t);
    nd[c].flags = F_USED | F_FILE;
    link_child(par, c);
    if (!ensure_dir(par) || !npath(c, pbuf, 1)) {
        unlink_child(c); nd[c].flags = 0;
        ui_error("Path too long for DOS - nest the page less deeply.", 0);
        return -1;
    }
    strcpy(body, "= "); strcat(body, t); strcat(body, " =\r\n\r\n");
    if (!writetext(pbuf, body)) {
        unlink_child(c); nd[c].flags = 0;
        ui_error("Unable to create page file:", pbuf);
        return -1;
    }
    jlog("CREATE ", pbuf);
    return c;
}

/* ---------------------------------------------------------------- */
/* links                                                             */
int isexternal(char *t)
{
    return strstr(t, "://") != 0 || strncmp(t, "mailto:", 7) == 0 ||
           (t[0] && t[1] == ':' && t[2] == '\\') || t[0] == '\\' || t[0] == '/';
}

int resolve(char *t, int from, int create)
{
    int i = 0, s, e, k, n, c, start = 0, mode = 0, base;
    char ct[TITLEN + 1];

    rnc = 0;
    while (t[i] == ' ') i++;
    if (t[i] == ':') { mode = 1; i++; }
    else if (t[i] == '+') { mode = 2; i++; }
    for (;;) {
        s = i;
        while (t[i] && t[i] != ':') i++;
        e = i;
        while (s < e && t[s] == ' ') s++;
        while (e > s && t[e - 1] == ' ') e--;
        if (e > s && rnc < MAXCOMP) { rcs[rnc] = s; rcl[rnc] = e - s; rnode[rnc] = -1; rnc++; }
        if (!t[i]) break;
        i++;
    }
    if (rnc == 0) return -2;
    if (from <= 0) mode = 1;
    base = ROOT;
    if (mode == 2) base = from;
    if (mode == 0) {
        base = nd[from].parent;
        n = base;
        for (;;) {
            c = findchild(n, t + rcs[0], rcl[0]);
            if (c >= 0) { rnode[0] = c; base = c; start = 1; break; }
            if (n == ROOT) break;
            n = nd[n].parent;
        }
    }
    for (k = start; k < rnc; k++) {
        c = findchild(base, t + rcs[k], rcl[k]);
        if (c < 0) {
            if (!create) return -1;
            n = rcl[k] > TITLEN ? TITLEN : rcl[k];
            memcpy(ct, t + rcs[k], n); ct[n] = 0;
            c = create_page(base, ct, 0);
            if (c < 0) return -2;
        }
        rnode[k] = c;
        base = c;
    }
    return base;
}

int extract_target(int j, int k, int *tl)
{
    int s = j + 2, e = s, n;
    while (e < k && lbuf[e] != '|') e++;
    while (s < e && lbuf[s] == ' ') s++;
    n = e - s;
    if (n > (int)sizeof(tbuf) - 1) n = sizeof(tbuf) - 1;
    memcpy(tbuf, lbuf + s, n); tbuf[n] = 0;
    { char *h = strchr(tbuf, '#'); if (h) *h = 0; }
    n = strlen(tbuf);
    while (n > 0 && tbuf[n - 1] == ' ') tbuf[--n] = 0;
    *tl = strlen(tbuf);
    return s;
}

int link_close(int j, int n)
{
    int k;
    for (k = j + 2; k + 1 < n; k++) {
        if (lbuf[k] == ']' && lbuf[k + 1] == ']') return k;
        if (lbuf[k] == '[' && lbuf[k + 1] == '[') return -1;
    }
    return -1;
}

int copyline(unsigned ls, unsigned le)
{
    unsigned n = le - ls, i;
    if (n > MAXL) n = MAXL;
    for (i = 0; i < n; i++) lbuf[i] = AT(ls + i);
    lbuf[n] = 0;
    return (int)n;
}

/* link around text offset p: tbuf = target, [*a,*b) = "[[...]]" */
int link_span(unsigned p, unsigned *a, unsigned *b)
{
    unsigned ls = linestart(p);
    int n, j, k, off, tl;
    n = copyline(ls, lineend(p));
    off = (int)(p - ls);
    if ((unsigned)off >= MAXL) return 0;
    for (j = 0; j + 1 < n; j++) {
        if (lbuf[j] == '[' && lbuf[j + 1] == '[') {
            k = link_close(j, n);
            if (k < 0) continue;
            if (off >= j && off <= k + 1) {
                extract_target(j, k, &tl);
                if (a) *a = ls + j;
                if (b) *b = ls + k + 2;
                return tl > 0;
            }
            j = k + 1;
        }
    }
    return 0;
}

/* markup attributes of the line in lbuf (n chars) -> lat[] */
void styleline(int n)
{
    int i = 0, j, k, a, tl, e;
    for (j = 0; j < n; j++) lat[j] = A_TEXT;
    bulletpos = chkpos = -1;
    while (i < n && lbuf[i] == ' ') i++;
    if (i < n && lbuf[i] == '=') {
        for (j = 0; j < n; j++) lat[j] = A_HEAD;
        return;
    }
    if (i + 1 < n && lbuf[i] == '*' && lbuf[i + 1] == ' ') { lat[i] = A_BULLET; bulletpos = i; i += 2; }
    if (i + 2 < n && lbuf[i] == '[' && lbuf[i + 2] == ']' &&
        (lbuf[i + 1] == ' ' || lbuf[i + 1] == '*' || lbuf[i + 1] == 'x' || lbuf[i + 1] == '>')) {
        a = (lbuf[i + 1] == ' ') ? A_CHK : (lbuf[i + 1] == '*') ? A_CHKON : A_CHKX;
        lat[i] = lat[i + 1] = lat[i + 2] = (unsigned char)a;
        chkpos = i;
        i += 3;
    }
    for (j = i; j + 1 < n; j++) {
        if (lbuf[j] == '[' && lbuf[j + 1] == '[') {
            k = link_close(j, n);
            if (k < 0) continue;
            extract_target(j, k, &tl);
            a = (tl == 0) ? A_TEXT : (isexternal(tbuf) || resolve(tbuf, cur, 0) >= 0) ? A_LINK : A_NEWLINK;
            for (e = j; e <= k + 1; e++) lat[e] = (unsigned char)a;
            if (a != A_TEXT) lat[j] = lat[j + 1] = lat[k] = lat[k + 1] = A_LMARK;
            j = k + 1;
            continue;
        }
        if ((lbuf[j] == '*' && lbuf[j + 1] == '*') || (lbuf[j] == '_' && lbuf[j + 1] == '_')) {
            for (k = j + 2; k + 1 < n; k++) if (lbuf[k] == lbuf[j] && lbuf[k + 1] == lbuf[j]) break;
            if (k + 1 >= n || k == j + 2) continue;
            a = (lbuf[j] == '*') ? A_BOLD : A_HIL;
            for (e = j; e <= k + 1; e++) lat[e] = (unsigned char)a;
            lat[j] = lat[j + 1] = lat[k] = lat[k + 1] = A_MARK;
            j = k + 1;
        }
    }
}

/* ---------------------------------------------------------------- */
/* files                                                             */
/* read file -> dst (CR, ^Z, NUL dropped; tabs expanded if tabs).
   Converts to ANSI when every upper-half char survives the round
   trip; *raw = 1 otherwise.  Returns length, or -1 if not readable. */
static long readtext(char *name, char far *dst, unsigned max, int tabs, int *raw, int *trunc)
{
    HFILE fh;
    int got, i;
    unsigned len = 0, col = 0, sp, k;
    char ch;
    int unsafe = 0;
    *trunc = 0;
    fh = _lopen(name, OF_READ);
    if (fh == HFILE_ERROR) return -1;
    for (;;) {
        got = _lread(fh, iob, sizeof(iob));
        if (got <= 0) break;
        for (i = 0; i < got; i++) {
            ch = iob[i];
            if (ch == '\r' || ch == 0x1A || ch == 0) continue;
            if (ch == '\t' && tabs) {
                sp = 8 - col % 8;
                if (len + sp >= max) { *trunc = 1; break; }
                while (sp--) { dst[len++] = ' '; col++; }
                continue;
            }
            if (len + 1 >= max) { *trunc = 1; break; }
            if ((unsigned char)ch >= 128 && !rtsafe[(unsigned char)ch]) unsafe = 1;
            dst[len++] = ch;
            if (ch == '\n') col = 0; else col++;
        }
        if (*trunc) break;
    }
    _lclose(fh);
    dst[len] = 0;
    *raw = unsafe;
    if (!unsafe)
        for (k = 0; k < len; k++)
            if ((unsigned char)dst[k] >= 128) dst[k] = (char)o2a[(unsigned char)dst[k]];
    return (long)len;
}

int loadpage(char *name)
{
    long r;
    int raw, trunc;
    r = readtext(name, buf, BUFSZ, 1, &raw, &trunc);
    if (r < 0) return -1;
    tlen = (unsigned)r;
    oemraw = raw;
    dirty = 0;
    if (trunc) { ui_error("Page too large - it was truncated.", 0); dirty = 1; }
    return 0;
}

/* write len bytes of src as a DOS text file (LF -> CR LF, ANSI -> OEM) */
static int writebuf(HFILE fh, char far *src, unsigned len, int raw)
{
    unsigned i, k = 0;
    char ch;
    for (i = 0; i < len; i++) {
        ch = src[i];
        if (ch == '\n') iob[k++] = '\r';
        if (!raw && (unsigned char)ch >= 128) ch = (char)a2o[(unsigned char)ch];
        iob[k++] = ch;
        if (k >= sizeof(iob) - 2) {
            if (_lwrite(fh, iob, k) != k) return 0;
            k = 0;
        }
    }
    if (k && _lwrite(fh, iob, k) != k) return 0;
    return 1;
}

int savepage_file(char *name)
{
    HFILE fh;
    int ok;
    fh = _lcreat(name, 0);
    if (fh == HFILE_ERROR) { ui_error("Unable to create file:", name); return 0; }
    ok = writebuf(fh, buf, tlen, oemraw);
    if (_lclose(fh) != 0) ok = 0;
    if (!ok) { ui_error("Error writing file (disk full or write protected?).", name); return 0; }
    return 1;
}

void title_from_buffer(void)
{
    unsigned le = lineend(0), n = le;
    char t[TITLEN + 1];
    if (cur <= 0) return;
    if (n > MAXL) n = MAXL;
    copyline(0, n);
    if (heading_title((char far *)lbuf, n, t)) {
        if (oemraw) title_o2a(t);
        strcpy(nd[cur].title, t);
    }
}

int save_page(void)
{
    if (cur <= 0) return 1;
    if (!npath(cur, pbuf, 1)) { ui_error("Path too long.", 0); return 0; }
    if (!savepage_file(pbuf)) return 0;
    nd[cur].flags |= F_FILE;
    dirty = 0;
    title_from_buffer();
    setmsg("Saved ", pbuf);
    jlog("SAVE ", pbuf);
    return 1;
}

void expand_to(int n)
{
    n = nd[n].parent;
    while (n > 0) { nd[n].flags |= F_OPEN; n = nd[n].parent; }
}

void hist_push(int n)
{
    char k[KEYLEN];
    nkey(n, k);
    if (hpos >= 0 && strcmp(hist[hpos], k) == 0) return;
    if (hpos + 1 >= HMAX) {
        _fmemmove(hist[0], hist[1], (HMAX - 1) * KEYLEN);
        hpos--;
    }
    hpos++;
    strcpy(hist[hpos], k);
    hcnt = hpos + 1;
}

int find_home(void)
{
    int c = findchild(ROOT, "Home", 4);
    if (c < 0) c = nd[ROOT].child;
    return c;
}

/* ---------------------------------------------------------------- */
/* notebook wide scanning: search, backlinks, link renaming          */
static int sconv;               /* scratch text was converted to ANSI */

static unsigned loadscratch(int n)
{
    long r;
    int raw, trunc;
    if (n == cur) {
        _fmemcpy(sbuf, buf, tlen);
        sbuf[tlen] = 0;
        sconv = !oemraw;
        return tlen;
    }
    if (!(nd[n].flags & F_FILE) || !npath(n, pbuf2, 1)) return 0;
    r = readtext(pbuf2, sbuf, BUFSZ, 0, &raw, &trunc);
    if (r < 0) return 0;
    sconv = !raw;
    if (trunc) return 0;        /* never rewrite a truncated page */
    return (unsigned)r;
}

static int scratchline(unsigned *p, unsigned len, unsigned *full)
{
    unsigned s = *p, e = s, i, n;
    while (e < len && sbuf[e] != '\n') e++;
    n = e - s;
    *full = n;
    if (n > MAXL) n = MAXL;
    for (i = 0; i < n; i++) lbuf[i] = sbuf[s + i];
    lbuf[n] = 0;
    *p = e + 1;
    return (int)n;
}

static void addres(int n, unsigned ln, int off)
{
    int l = strlen(lbuf), i, j;
    char *s;
    if (nres >= MAXRES) return;
    res[nres].node = n; res[nres].line = ln; res[nres].off = off;
    if (off > 20 && l > 50) off -= 12; else off = 0;
    s = lbuf + off;
    while (*s == ' ') s++;
    j = 0;
    if (off) { strcpy(res[nres].snip, "..."); j = 3; }
    for (i = 0; s[i] && j < 58; i++) res[nres].snip[j++] = (s[i] == '\t') ? ' ' : s[i];
    res[nres].snip[j] = 0;
    nres++;
}

void do_search_scan(char *s)
{
    int n, j;
    unsigned len, p, ln, full;
    nres = 0;
    for (n = nd[ROOT].child; n > 0 && nres < MAXRES; n = dfs_next(n)) {
        len = loadscratch(n);
        for (p = 0, ln = 0; p < len && nres < MAXRES; ln++) {
            j = scratchline(&p, len, &full);
            j = ifind(lbuf, j, s);
            if (j >= 0) addres(n, ln, j);
        }
    }
}

void do_backlinks_scan(void)
{
    int n, j, k, tl, hit;
    unsigned len, p, ln, full;
    nres = 0;
    if (cur <= 0) return;
    for (n = nd[ROOT].child; n > 0 && nres < MAXRES; n = dfs_next(n)) {
        if (n == cur) continue;
        len = loadscratch(n);
        for (p = 0, ln = 0; p < len && nres < MAXRES; ln++) {
            j = scratchline(&p, len, &full);
            hit = -1;
            for (k = 0; k + 1 < j && hit < 0; k++) {
                if (lbuf[k] == '[' && lbuf[k + 1] == '[') {
                    int e = link_close(k, j);
                    if (e < 0) continue;
                    extract_target(k, e, &tl);
                    if (tl && !isexternal(tbuf) && resolve(tbuf, n, 0) == cur) hit = k;
                    k = e + 1;
                }
            }
            if (hit >= 0) addres(n, ln, hit);
        }
    }
}

/* rewrite links that pass through node rn so they use title nt.
   fh < 0: count only.  Returns the number of links. */
static int relmode;
static int relink_page(int n, unsigned len, int rn, char *nt, HFILE fh, int *werr)
{
    unsigned p = 0, s, full;
    int j, k, e, tl, ts, ch, cnt = 0, c, last, ol, st;
    static char ob[MAXL * 2 + 4];
    while (p < len) {
        s = p;
        j = scratchline(&p, len, &full);
        ol = 0; last = 0; ch = 0;
        if (full <= MAXL) {
            for (k = 0; k + 1 < j; k++) {
                if (lbuf[k] == '[' && lbuf[k + 1] == '[') {
                    e = link_close(k, j);
                    if (e < 0) continue;
                    ts = extract_target(k, e, &tl);
                    if (tl && !isexternal(tbuf)) {
                        resolve(tbuf, n, 0);
                        for (c = 0; c < rnc; c++) {
                            if (rnode[c] != rn) continue;
                            st = relmode ? ts : ts + rcs[c];
                            if (ol + (st - last) + (int)strlen(nt) > MAXL * 2) break;
                            memcpy(ob + ol, lbuf + last, st - last); ol += st - last;
                            strcpy(ob + ol, nt); ol += strlen(nt);
                            last = ts + rcs[c] + rcl[c];
                            ch = 1; cnt++;
                            break;
                        }
                    }
                    k = e + 1;
                }
            }
        }
        if (fh != HFILE_ERROR) {
            if (ch) {
                memcpy(ob + ol, lbuf + last, j - last); ol += j - last;
                if (s + full < len) ob[ol++] = '\n';
                if (!writebuf(fh, (char far *)ob, ol, !sconv)) *werr = 1;
            } else {
                if (!writebuf(fh, sbuf + s, full, !sconv)) *werr = 1;
                if (s + full < len) { if (!writebuf(fh, (char far *)"\n", 1, 1)) *werr = 1; }
            }
        }
    }
    return cnt;
}

/* rewrite page n's file if it has links through rn; returns links */
static int relink_file(int n, int rn, char *nt, int *files)
{
    unsigned len;
    HFILE fh;
    int k, werr = 0;
    len = loadscratch(n);
    if (!len || relink_page(n, len, rn, nt, HFILE_ERROR, &werr) == 0) return 0;
    if (!npath(n, pbuf2, 1)) return 0;
    fh = _lcreat(pbuf2, 0);
    if (fh == HFILE_ERROR) return 0;
    k = relink_page(n, len, rn, nt, fh, &werr);
    _lclose(fh);
    if (werr) ui_error("Error writing file (disk full?):", pbuf2);
    (*files)++;
    jlog("RELINK ", pbuf2);
    return k;
}

int rename_page(char *t, int upd, int *links)
{
    int n, files = 0, c;
    unsigned le;
    char body[TITLEN + 8];
    *links = 0;
    for (c = 0; t[c]; c++) if (t[c] == ':' || t[c] == '[' || t[c] == ']' || t[c] == '|') t[c] = '-';
    if (upd) {
        relmode = 0;
        for (n = nd[ROOT].child; n > 0; n = dfs_next(n)) {
            if (n == cur) continue;
            *links += relink_file(n, cur, t, &files);
        }
        if (relink_file(cur, cur, t, &files) > 0) {
            (*links)++;
            npath(cur, pbuf, 1);
            loadpage(pbuf);
        }
    }
    /* new heading */
    le = lineend(0);
    if (tlen > 0 && AT(0) == '=') buf_delete(0, le);
    else buf_insert(0, "\n", 1);
    strcpy(body, "= "); strcat(body, t); strcat(body, " =");
    buf_insert(0, body, strlen(body));
    strcpy(nd[cur].title, t);
    return save_page();
}

static int delfail;
static void deltree(int n)
{
    int c;
    for (c = nd[n].child; c >= 0; c = nd[c].next) deltree(c);
    if ((nd[n].flags & F_FILE) && npath(n, pbuf2, 1)) { if (remove(pbuf2) != 0) delfail++; }
    if ((nd[n].flags & F_DIR) && npath(n, pbuf2, 0)) { if (rmdir(pbuf2) != 0) delfail++; }
}

static void prune_dir(int par)
{
    if (par > 0 && nd[par].child < 0 && (nd[par].flags & F_DIR) && npath(par, pbuf2, 0)) {
        if (rmdir(pbuf2) == 0) nd[par].flags &= ~F_DIR;
    }
}

/* delete page cur and its subpages; returns the parent */
int delete_page(int *fail)
{
    int n = cur, par;
    delfail = 0;
    npath(n, pbuf, 1);
    jlog("DELETE ", pbuf);
    deltree(n);
    par = nd[n].parent;
    unlink_child(n);
    free_subtree(n);
    prune_dir(par);
    cur = -1; newbuffer();
    *fail = delfail;
    return par;
}

static int mvfail;
static void movetree(int n, char *od, char *ndir)
{
    char o[100], q[100];
    int c;
    for (c = nd[n].child; c >= 0; c = nd[c].next) {
        if (nd[c].flags & F_FILE) {
            strcpy(o, od); addsep(o); strcat(o, nd[c].name); strcat(o, ".TXT");
            strcpy(q, ndir); addsep(q); strcat(q, nd[c].name); strcat(q, ".TXT");
            if (rename(o, q) != 0) mvfail++;
        }
        if (nd[c].flags & F_DIR) {
            strcpy(o, od); addsep(o); strcat(o, nd[c].name);
            strcpy(q, ndir); addsep(q); strcat(q, nd[c].name);
            mkdir(q);
            movetree(c, o, q);
            rmdir(o);
        }
    }
}

int build_movelist(void)
{
    int n;
    nmv = 0;
    mvlist[nmv++] = ROOT;
    for (n = nd[ROOT].child; n > 0; n = dfs_next(n))
        if (!isancestor(cur, n) && depth(n) < MAXDEPTH - 1) mvlist[nmv++] = n;
    return nmv;
}

/* move page cur under np; returns 1 on success */
int move_page(int np, int *links)
{
    int n, op, files = 0;
    char nm[9], od[100], ndir[100], abspath[130];
    op = nd[cur].parent;
    *links = 0;
    if (np == op) return 0;
    if (findname(np, nd[cur].name) >= 0 || taken(np, nd[cur].name)) makename(np, nd[cur].title, nm);
    else strcpy(nm, nd[cur].name);
    if (!ensure_dir(np) || !npath(np, ndir, 0) || strlen(ndir) + 14 > MAXPATH) {
        ui_error("Path too long for DOS.", 0); return 0;
    }
    dispath(np, abspath, 120);
    strcat(abspath, ":"); strcat(abspath, nd[cur].title);
    if (!strstr(abspath, "...")) {
        relmode = 1;
        for (n = nd[ROOT].child; n > 0; n = dfs_next(n))
            *links += relink_file(n, cur, abspath, &files);
        relmode = 0;
    }
    addsep(ndir); strcat(ndir, nm);
    npath(cur, od, 0);
    mvfail = 0;
    if (nd[cur].flags & F_FILE) {
        strcpy(pbuf, od); strcat(pbuf, ".TXT");
        strcpy(pbuf2, ndir); strcat(pbuf2, ".TXT");
        if (rename(pbuf, pbuf2) != 0) { ui_error("Unable to move file:", pbuf); return 0; }
    }
    if (nd[cur].flags & F_DIR) {
        mkdir(ndir);
        movetree(cur, od, ndir);
        rmdir(od);
    }
    unlink_child(cur);
    strcpy(nd[cur].name, nm);
    link_child(np, cur);
    prune_dir(op);
    expand_to(cur);
    if (npath(cur, pbuf, 1)) loadpage(pbuf);
    jlog("MOVE ", pbuf);
    if (mvfail) ui_error("Moved, but some subpage files failed to move.", 0);
    return 1;
}

/* ---------------------------------------------------------------- */
static char *mname[12] = { "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December" };
static char *dname[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

static int child_or_create(int par, char *nm, char *title)
{
    int c = findname(par, nm);
    if (c >= 0) return c;
    return create_page(par, title, nm);
}

/* Journal > YYYY > MM > DD, created as needed; returns the day page */
int today_page(void)
{
    struct dosdate_t d;
    char y[6], m[3], dd[3], t[TITLEN + 1];
    int j, n;
    _dos_getdate(&d);
    strcpy(y, fmtnum(d.year, 4)); strcpy(m, fmtnum(d.month, 2)); strcpy(dd, fmtnum(d.day, 2));
    j = findchild(ROOT, "Journal", 7);
    if (j < 0) j = create_page(ROOT, "Journal", "JOURNAL");
    if (j < 0) return -1;
    n = child_or_create(j, y, y);
    if (n < 0) return -1;
    n = child_or_create(n, m, mname[(d.month - 1) % 12]);
    if (n < 0) return -1;
    strcpy(t, dname[d.dayofweek % 7]); strcat(t, " "); strcat(t, fmtn(d.day)); strcat(t, " ");
    strncat(t, mname[(d.month - 1) % 12], 3); strcat(t, " "); strcat(t, y);
    return child_or_create(n, dd, t);
}

/* ---------------------------------------------------------------- */
/* notebook location                                                 */
int direxists(char *p)
{
    struct find_t ft;
    int l = strlen(p), rc;
    char t[16];
    if ((l == 2 && p[1] == ':') || (l == 3 && p[1] == ':' && p[2] == '\\') || (l == 1 && p[0] == '\\')) {
        strcpy(t, p); addsep(t); strcat(t, "*.*");
        rc = _dos_findfirst(t, _A_SUBDIR | 0x07, &ft);
        return rc == 0 || rc == 2 || rc == 18;
    }
    if (strcmp(p, ".") == 0) return 1;
    if (_dos_findfirst(p, _A_SUBDIR | 0x07, &ft) != 0) return 0;
    return (ft.attrib & _A_SUBDIR) != 0;
}

static int validcomp(char *c)
{
    int i, dot = -1, n = strlen(c);
    for (i = 0; i < n; i++) {
        int ch = (unsigned char)c[i];
        if (ch == '.') { if (dot >= 0) return 0; dot = i; continue; }
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || strchr("!#$%&'()-@^_`{}~", ch)) continue;
        return 0;
    }
    if (dot < 0) return n >= 1 && n <= 8;
    return dot >= 1 && dot <= 8 && n - dot - 1 >= 1 && n - dot - 1 <= 3;
}

/* in -> absolute, upper case "X:\DIR\SUB" (max 50 chars) */
int fullpath_(char *in, char *out)
{
    char t[80], cwd[80], comp[16], *s;
    unsigned d;
    int drv, n, l;
    strcpy(pverr, "Invalid path.");
    while (*in == ' ') in++;
    strncpy(t, in, 70); t[70] = 0;
    strupr_(t);
    for (l = 0; t[l]; l++) if (t[l] == '/') t[l] = '\\';
    while (l > 0 && t[l - 1] == ' ') t[--l] = 0;
    if (!t[0]) { strcpy(pverr, "No directory given."); return 0; }
    if (t[1] == ':') {
        drv = t[0]; s = t + 2;
        if (drv < 'A' || drv > 'Z') { strcpy(pverr, "Invalid drive letter."); return 0; }
    } else { _dos_getdrive(&d); drv = 'A' + d - 1; s = t; }
    if (!_getdcwd(drv - 'A' + 1, cwd, sizeof(cwd))) { strcpy(pverr, "No such drive (or drive not ready)."); return 0; }
    strupr_(cwd);
    out[0] = (char)drv; out[1] = ':'; out[2] = '\\'; out[3] = 0;
    if (*s != '\\' && cwd[0] == drv && cwd[1] == ':' && cwd[2] == '\\') strcat(out, cwd + 3);
    while (*s) {
        while (*s == '\\') s++;
        if (!*s) break;
        n = 0; while (s[n] && s[n] != '\\') n++;
        if (n > 12) { strcpy(pverr, "Each part of the path must be a DOS 8.3 name."); return 0; }
        memcpy(comp, s, n); comp[n] = 0; s += n;
        if (strcmp(comp, ".") == 0) continue;
        if (strcmp(comp, "..") == 0) {
            l = strlen(out);
            while (l > 3 && out[l - 1] != '\\') l--;
            if (l > 3) l--;
            out[l] = 0;
            continue;
        }
        if (!validcomp(comp)) { strcpy(pverr, "Each part of the path must be a DOS 8.3 name."); return 0; }
        addsep(out); strcat(out, comp);
        if (strlen(out) > 50) break;
    }
    if (strlen(out) > 50) { strcpy(pverr, "Path too long (at most 50 characters)."); return 0; }
    return 1;
}

int mkdirs(char *p)
{
    int i, l = strlen(p);
    for (i = 3; i < l; i++)
        if (p[i] == '\\') { p[i] = 0; if (!direxists(p)) mkdir(p); p[i] = '\\'; }
    if (!direxists(p)) mkdir(p);
    return direxists(p);
}

int haspages(char *p)
{
    struct find_t ft;
    strcpy(pbuf, p); addsep(pbuf); strcat(pbuf, "*.TXT");
    return direxists(p) && _dos_findfirst(pbuf, 0, &ft) == 0;
}

/* ---------------------------------------------------------------- */
/* JOTINATR.INI (Windows directory): recent notebooks                */
#define INIFILE "JOTINATR.INI"

void ini_load(void)
{
    char k[2], v[80];
    int i;
    nrecent = 0;
    k[1] = 0;
    for (i = 0; i < 9 && nrecent < NRECENT; i++) {
        k[0] = (char)('1' + i);
        GetPrivateProfileString("Recent", k, "", v, sizeof(v), INIFILE);
        if (v[0] && strlen(v) < 64) { strcpy(recent[nrecent], v); strupr_(recent[nrecent]); nrecent++; }
    }
}

int ini_save(void)
{
    char k[2];
    int i, ok = 1;
    k[1] = 0;
    for (i = 0; i < NRECENT; i++) {
        k[0] = (char)('1' + i);
        if (!WritePrivateProfileString("Recent", k, i < nrecent ? recent[i] : (char far *)0, INIFILE)) ok = 0;
    }
    WritePrivateProfileString(0, 0, 0, INIFILE);       /* flush the cache */
    return ok;
}

void recent_remove(int i)
{
    if (i < 0 || i >= nrecent) return;
    for (; i < nrecent - 1; i++) strcpy(recent[i], recent[i + 1]);
    nrecent--;
}

int recent_add(char *p)
{
    int i;
    if (nrecent > 0 && strcmp(recent[0], p) == 0) return 0;
    for (i = 0; i < nrecent; i++) if (strcmp(recent[i], p) == 0) { recent_remove(i); break; }
    if (nrecent == NRECENT) nrecent--;
    for (i = nrecent; i > 0; i--) strcpy(recent[i], recent[i - 1]);
    strncpy(recent[0], p, 63); recent[0][63] = 0;
    nrecent++;
    return 1;
}
