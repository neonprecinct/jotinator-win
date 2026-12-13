/*
 * JOTWIN.H - Jotinator for Windows (Win16), shared declarations
 * Copyright (c) 2026 Jotinator Project.  MIT License (see README.TXT).
 */
#ifndef JOTWIN_H
#define JOTWIN_H

#define VERSION   "1.00"

#define TITLEN    40           /* longest page title                  */
#define MAXN      1000         /* max pages in a notebook (DOS: 320)  */
#define MAXL      400          /* longest line that gets markup       */
#define MAXRES    200          /* search / backlink results           */
#define HMAX      32           /* history entries                     */
#define KEYLEN    72
#define MAXCOMP   10
#define MAXPATH   66           /* DOS path limit, same as JOTINATR.EXE */
#define MAXDEPTH  7
#define NOPOS     0xFFFFu
#define ROOT      0
#define BUFSZ     0xFFF0u      /* page text buffer (LF only)          */
#define NRECENT   4

/* ---- menu / accelerator command ids -------------------------------- */
#define CM_NEWNB     101
#define CM_OPENNB    102
#define CM_RECENT1   103       /* .. 106 */
#define CM_EXIT      110
#define CM_UNDO      120
#define CM_CUT       121
#define CM_COPY      122
#define CM_PASTE     123
#define CM_FIND      124
#define CM_FINDNXT   125
#define CM_INSLINK   126
#define CM_INSDATE   127
#define CM_CHECK     128
#define CM_SELALL    129
#define CM_NEWPAGE   130
#define CM_NEWSUB    131
#define CM_RENAME    132
#define CM_SAVE      133
#define CM_DELETE    134
#define CM_MOVE      135
#define CM_EDITMODE  136
#define CM_RESCAN    137
#define CM_BACK      140
#define CM_FWD       141
#define CM_FOLLOW    142
#define CM_BACKLNK   143
#define CM_TODAY     144
#define CM_PARENT    145
#define CM_HOME      146
#define CM_PANE      147
#define CM_VIEWESC   148
#define CM_SEARCH    150
#define CM_HELP      160
#define CM_ABOUT     161

/* ---- resources ----------------------------------------------------- */
#define IDI_JOT      1
#define IDR_MENU     1
#define IDR_ACCEL    1
#define IDB_TOOLS    10        /* tool bitmaps IDB_TOOLS+0 .. +5 */

#define IDD_INPUT    200
#define IDD_NEWNB    201
#define IDD_OPENNB   202
#define IDD_DIRPICK  203
#define IDD_LIST     204
#define IDD_ABOUT    205
#define IDD_KEYS     206
#define IDD_WELCOME  207

#define IDC_PROMPT   300
#define IDC_EDIT     301
#define IDC_EDIT2    302
#define IDC_BROWSE   303
#define IDC_LIST     304
#define IDC_HEAD     305
#define IDC_CURDIR   306
#define IDC_DRIVES   307
#define IDC_DIRS     308
#define IDC_NOTE     309
#define IDC_W_NEW    310
#define IDC_W_OPEN   311
#define IDC_W_USE    312
#define IDC_W_TEXT   313
#define IDC_ABOUTNB  314
#define IDC_MKDIR    315
#define IDC_ABOUTUSER 316

#ifndef RC_INVOKED
/* ---- notebook tree (NOTEBOOK.C) ------------------------------------ */
typedef struct {
    char name[9];               /* 8.3 base name (file NAME.TXT, dir NAME) */
    char title[TITLEN + 1];     /* display title (ANSI)                    */
    int parent, child, next;
    unsigned char flags;
} NODE;

#define F_USED 1
#define F_FILE 2
#define F_DIR  4
#define F_OPEN 8

typedef struct { int node; unsigned line; unsigned off; char snip[60]; } RES;

extern NODE nd[MAXN];
extern char root[70];
extern int treefull;
extern char far *buf;           /* text of the open page, LF line ends */
extern unsigned tlen;
extern int cur, dirty, oemraw;
extern char far *sbuf;
extern unsigned sbuflen;
extern char tbuf[100];
extern int rnode[MAXCOMP], rcs[MAXCOMP], rcl[MAXCOMP], rnc;
extern char lbuf[MAXL + 2];
extern unsigned char lat[MAXL + 2];
extern int bulletpos, chkpos;
extern RES res[MAXRES];
extern int nres;
extern char hist[HMAX][KEYLEN];
extern int hpos, hcnt;
extern char recent[NRECENT][64];
extern int nrecent;
extern char pverr[80];
extern char msg[120];
extern int logging;

/* attributes used by styleline */
#define A_TEXT     0
#define A_HEAD     1
#define A_BOLD     2
#define A_LINK     3
#define A_NEWLINK  4
#define A_BULLET   5
#define A_CHK      6
#define A_CHKON    7
#define A_CHKX     8
#define A_HIL      9
#define A_MARK    10
#define A_LMARK   11

/* callbacks into the user interface (JOTWIN.C) */
void ui_error(char *a, char *b);
int  ui_yesno(char *a, char *b, int cancel);     /* 0 yes, 1 no, 2 cancel */
void ui_busy(int on);
void jlog(char *a, char *b);

/* NOTEBOOK.C */
int  nb_init(void);
void nb_done(void);
void setmsg(char *a, char *b);
int  upc(int c);
void strupr_(char *s);
char *fmtn(unsigned v);
char *fmtnum(unsigned v, int width);
void addsep(char *p);
int  titleeq(char *t, char *c, int n);
int  ifind(char *hay, int hl, char *nee);
int  depth(int n);
int  isancestor(int a, int n);
int  dfs_next(int n);
int  npages(void);
int  page_index(int n);
int  findname(int par, char *nm);
int  findchild(int par, char *s, int n);
int  npath(int n, char *out, int kind);
void nkey(int n, char *out);
int  findkey(char *k);
void dispath(int n, char *out, int max);
void scan_notebook(void);
int  create_page(int par, char *title, char *name);
int  isexternal(char *t);
int  resolve(char *t, int from, int create);
int  extract_target(int j, int k, int *tl);
int  link_close(int j, int n);
int  link_span(unsigned p, unsigned *a, unsigned *b);
void styleline(int n);
int  copyline(unsigned ls, unsigned le);
unsigned linestart(unsigned p);
unsigned lineend(unsigned p);
int  loadpage(char *name);
int  savepage_file(char *name);
void title_from_buffer(void);
int  save_page(void);
void expand_to(int n);
void hist_push(int n);
int  find_home(void);
void newbuffer(void);
int  buf_insert(unsigned at, char *s, unsigned n);
void buf_delete(unsigned a, unsigned b);
void do_search_scan(char *s);
void do_backlinks_scan(void);
int  rename_page(char *t, int upd, int *links);
int  delete_page(int *fail);
int  move_page(int np, int *links);
extern int mvlist[MAXN];
extern int nmv;
int  build_movelist(void);
int  today_page(void);
int  writetext(char *path, char *s);
int  direxists(char *p);
int  fullpath_(char *in, char *out);
int  mkdirs(char *p);
int  haspages(char *p);
void ini_load(void);
int  ini_save(void);
void recent_remove(int i);
int  recent_add(char *p);
void unlink_child(int c);
void free_subtree(int n);
int  child_count(int n);
int  taken(int par, char *nm);
void makename(int par, char *title, char *out);
unsigned search_text(char *s, unsigned from);
unsigned line_offset(unsigned ln);
#endif
#endif
