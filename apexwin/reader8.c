/*
 * reader8.c - Apex Reader, ApexOS Touch's: Windows 8's Reader's way, ApexOS's own drawing
 *
 * It starts on Recent (the documents read lately) with Browse beside it, which opens a full-screen
 * file picker in Windows 8's manner (Documents, Downloads, Desktop). A document opens as pages laid
 * side by side on grey, read by scrolling along (the wheel or the arrow keys); the app bar (a
 * right-click) has Open, Find, One page / Two pages, Zoom in and Zoom out. It reads text files,
 * RTF documents (their text) and PDFs (their text: the words, without the pictures or the layout).
 */
#include "shell.h"
#include "inflate.h"
#include "web.h"

SHWINDOW ReaderWindow;

#define MAX_TEXT (512 * 1024)
#define MAX_RECENT 8
static PCHAR Text;                          /* the document's text, as lines separated by \n; \f between PDF pages */
static ULONG TextLen;
static WCHAR DocPath[260];
static CHAR DocName[96];
static WCHAR Recent[MAX_RECENT][260];
static ULONG RecentCount;
enum { V_HOME, V_PICK, V_DOC };
static int View = V_HOME, Folder = UF_DOCUMENTS, Zoom = 1;   /* Zoom 0, 1, 2: the text's size */
static BOOLEAN TwoPages = TRUE, BarUp, Finding;
static CHAR Find[40];
static ULONG FindLen, FindAt;               /* where the last match was found */
static LONG ScrollX, ContentW;
static ULONGLONG PageAt, BarAt;
typedef struct { WCHAR Name[96]; BOOLEAN Dir; } PICKFILE;
static PICKFILE Files[64];
static ULONG FileCount;
static WCHAR PickDir[260];

enum { ID_BACK = EL_FIRST, ID_BROWSE, ID_OPEN = 20, ID_FIND, ID_PAGES, ID_ZIN, ID_ZOUT, ID_UP, ID_FOLDER = 40, ID_RECENT = 60, ID_FILE = 100 };
static const METRO_BUTTON Bar[] = { { "Open", MG_OPEN, ID_OPEN, FALSE }, { "Find", MG_SEARCH, ID_FIND, FALSE },
                                    { "Two pages", MG_GRID, ID_PAGES, TRUE }, { "Zoom out", MG_ZOOMOUT, ID_ZOUT, TRUE }, { "Zoom in", MG_ZOOMIN, ID_ZIN, TRUE } };
static struct { RECT R; int Id; } Hits[96];
static int HitN;
static VOID Hit(RECT r, int id) { if (HitN < (int)ARRAYSIZE(Hits)) { Hits[HitN].R = r; Hits[HitN].Id = id; HitN++; } }

#define BG   (RGB(232, 232, 232) | 0xFF000000)
#define INK  (RGB(34, 34, 34) | 0xFF000000)
#define SOFT (RGB(110, 110, 110) | 0xFF000000)
#define ACC  (RGB(127, 0, 85) | 0xFF000000)

/* ------------------------------------------------------------ reading files */
static VOID Put(PCHAR *o, PCHAR end, CHAR c) { if (*o < end) *(*o)++ = c; }

/* RTF: the text without its control words and groups like the font table */
static ULONG FromRtf(PCSTR d, ULONG n, PCHAR out, ULONG cap)
{
    PCHAR o = out, end = out + cap - 1;
    int depth = 0, skip = -1;
    for (ULONG i = 0; i < n; i++) {
        CHAR c = d[i];
        if (c == '{') { depth++; continue; }
        if (c == '}') { if (skip == depth) skip = -1; depth--; continue; }
        if (c == '\\') {
            CHAR w[24]; ULONG k = 0;
            i++;
            if (i < n && (d[i] == '\\' || d[i] == '{' || d[i] == '}')) { if (skip < 0) Put(&o, end, d[i]); continue; }
            if (i < n && d[i] == '\'') { i += 2; if (skip < 0) Put(&o, end, '\''); continue; }
            while (i < n && ((d[i] >= 'a' && d[i] <= 'z') || (d[i] >= 'A' && d[i] <= 'Z')) && k < sizeof(w) - 1) w[k++] = d[i++];
            w[k] = 0;
            while (i < n && (d[i] == '-' || (d[i] >= '0' && d[i] <= '9'))) i++;
            if (i < n && d[i] != ' ') i--;
            if (!strcmp(w, "fonttbl") || !strcmp(w, "colortbl") || !strcmp(w, "stylesheet") || !strcmp(w, "info") || !strcmp(w, "pict")) skip = depth;
            else if (skip < 0 && (!strcmp(w, "par") || !strcmp(w, "line"))) Put(&o, end, '\n');
            else if (skip < 0 && !strcmp(w, "tab")) Put(&o, end, ' ');
            continue;
        }
        if (c == '\r' || c == '\n' || skip >= 0) continue;
        Put(&o, end, c);
    }
    *o = 0;
    return (ULONG)(o - out);
}

/* PDF: the text shown by each page's Tj, TJ, ' and " (after undoing FlateDecode) */
static VOID PdfContent(PCSTR d, ULONG n, PCHAR *o, PCHAR end, PCHAR start)
{
    BOOLEAN any = FALSE;
    for (ULONG i = 0; i < n; i++) {
        CHAR c = d[i];
        if (c == '(') {                             /* a string */
            int depth = 1;
            for (i++; i < n && depth; i++) {
                c = d[i];
                if (c == '\\' && i + 1 < n) {
                    i++;
                    CHAR e = d[i];
                    if (e == 'n') Put(o, end, '\n'); else if (e >= '0' && e <= '7') { i += 2; } else Put(o, end, e);
                    continue;
                }
                if (c == '(') depth++;
                if (c == ')') { depth--; if (!depth) break; }
                if (depth) Put(o, end, c >= 32 && (UCHAR)c < 127 ? c : ' ');
            }
            any = TRUE;
            continue;
        }
        /* operators that start a new line */
        if ((c == 'T' && i + 1 < n && (d[i + 1] == '*' || d[i + 1] == 'd' || d[i + 1] == 'D')) || c == '\'' || c == '"') {
            if (any && *o > start && (*o)[-1] != '\n') Put(o, end, '\n');
            continue;
        }
        if (c == 'E' && i + 1 < n && d[i + 1] == 'T') { if (any) Put(o, end, ' '); }
    }
    if (any) Put(o, end, '\f');
}
static ULONG FromPdf(PCSTR d, ULONG n, PCHAR out, ULONG cap)
{
    PCHAR o = out, end = out + cap - 1;
    for (ULONG i = 0; i + 6 < n; i++) {
        if (memcmp(d + i, "stream", 6)) continue;
        if (i >= 3 && !memcmp(d + i - 3, "end", 3)) continue;
        ULONG s = i + 6;
        if (s < n && d[s] == '\r') s++;
        if (s < n && d[s] == '\n') s++;
        ULONG e = s;
        while (e + 9 < n && memcmp(d + e, "endstream", 9)) e++;
        /* its dictionary: is it compressed? an image? */
        ULONG back = i > 400 ? i - 400 : 0;
        BOOLEAN flate = FALSE, image = FALSE;
        for (ULONG k = back; k + 11 < i; k++) {
            if (!memcmp(d + k, "FlateDecode", 11)) flate = TRUE;
            if (!memcmp(d + k, "/Image", 6) || !memcmp(d + k, "/FontFile", 9)) image = TRUE;
            if (!memcmp(d + k, "endobj", 6)) { flate = image = FALSE; }
        }
        if (!image) {
            if (flate) {
                ULONG len = 0;
                PUCHAR u = ApxInflate((const UCHAR *)d + s, e - s, INFLATE_ZLIB, 4 * 1024 * 1024, &len);
                if (u) { if (len) PdfContent((PCSTR)u, len, &o, end, out); ExFreePool(u); }
            } else PdfContent(d + s, e - s, &o, end, out);
        }
        i = e + 8;
    }
    *o = 0;
    return (ULONG)(o - out);
}

static VOID AddRecent(PCWSTR Path)
{
    ULONG o = 0;
    WCHAR keep[MAX_RECENT][260];
    memcpy(keep, Recent, sizeof(keep));
    wcsncpy(Recent[o++], Path, 259);
    for (ULONG i = 0; i < RecentCount && o < MAX_RECENT; i++) if (_wcsicmp(keep[i], Path)) wcsncpy(Recent[o++], keep[i], 259);
    RecentCount = o;
}

VOID ReaderOpenFile(PCWSTR Path)
{
    PVOID d = NULL;
    ULONG n = 0;
    if (!NT_SUCCESS(IoReadWholeFile(Path, &d, &n)) || !d) {
        ShErrorBox(NULL, "Apex Reader", "Apex Reader couldn't open that file.");
        return;
    }
    if (!Text) Text = ExAllocatePoolWithTag(NonPagedPool, MAX_TEXT, 'daeR');
    if (!Text) { ExFreePool(d); return; }
    PCWSTR dot = wcsrchr(Path, L'.');
    if (dot && !_wcsicmp(dot, L".pdf")) TextLen = FromPdf(d, n, Text, MAX_TEXT);
    else if (dot && !_wcsicmp(dot, L".rtf")) TextLen = FromRtf(d, n, Text, MAX_TEXT);
    else {
        TextLen = 0;
        for (ULONG i = 0; i < n && TextLen < MAX_TEXT - 1; i++) if (((PCHAR)d)[i] != '\r') Text[TextLen++] = ((PCHAR)d)[i];
        Text[TextLen] = 0;
    }
    ExFreePool(d);
    if (!TextLen) { strcpy(Text, "(This document has no text Apex Reader can show: it may be made of pictures.)"); TextLen = (ULONG)strlen(Text); }
    wcsncpy(DocPath, Path, 259);
    ShUtf16ToUtf8(DocName, sizeof(DocName), ShLeafName(Path), (ULONG)wcslen(ShLeafName(Path)));
    AddRecent(Path);
    View = V_DOC;
    ScrollX = 0;
    FindLen = 0; Finding = FALSE;
    PageAt = ShTicks();
    if (!ReaderWindow.Open) ShOpenWindow(&ReaderWindow);
    ShInvalidateWindow(&ReaderWindow);
}

static VOID ListFolder(PCWSTR Dir)
{
    wcsncpy(PickDir, Dir, 259);
    FileCount = 0;
    HANDLE h;
    if (!NT_SUCCESS(ZwOpenFile(&h, Dir, FILE_DIRECTORY_FILE))) return;
    PUCHAR buf = ExAllocatePoolWithTag(NonPagedPool, 4096, 'daeR');
    BOOLEAN restart = TRUE;
    ULONG got;
    while (buf && NT_SUCCESS(ZwQueryDirectoryFile(h, buf, 4096, FALSE, restart, &got))) {
        restart = FALSE;
        PFILE_DIRECTORY_INFORMATION d = (PFILE_DIRECTORY_INFORMATION)buf;
        for (;;) {
            WCHAR name[96];
            ULONG nl = MIN(d->FileNameLength / 2, 95u);
            memcpy(name, d->FileName, nl * 2); name[nl] = 0;
            BOOLEAN dir = (d->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            PCWSTR dot = wcsrchr(name, L'.');
            BOOLEAN ok = dir ? name[0] != L'.' : dot && (!_wcsicmp(dot, L".txt") || !_wcsicmp(dot, L".pdf") || !_wcsicmp(dot, L".rtf") || !_wcsicmp(dot, L".log") || !_wcsicmp(dot, L".md") || !_wcsicmp(dot, L".ini"));
            if (ok && FileCount < ARRAYSIZE(Files)) { wcscpy(Files[FileCount].Name, name); Files[FileCount].Dir = dir; FileCount++; }
            if (!d->NextEntryOffset) break;
            d = (PFILE_DIRECTORY_INFORMATION)((PUCHAR)d + d->NextEntryOffset);
        }
    }
    if (buf) ExFreePool(buf);
    ZwClose(h);
}
static VOID OpenFolder(int Which)
{
    WCHAR p[260];
    Folder = Which;
    if (ShGetUserFolder(ShUserFolderNames[Which], p, ARRAYSIZE(p), FALSE)) ListFolder(p); else FileCount = 0;
}

/* ------------------------------------------------------------ painting */
static PAPXFONT DocFont(VOID) { return WebFont(FF_SERIF, FALSE, FALSE, Zoom == 0 ? 14 : Zoom == 1 ? 17 : 21); }

/* the pages' size: two to a screen, or one in the middle */
static VOID PageSize(RECT c, PLONG Pw, PLONG Ph, PLONG Gap)
{
    LONG cw = c.right - c.left;
    *Ph = c.bottom - c.top - 80;
    *Pw = *Ph * 77 / 100;
    if (TwoPages) { *Pw = MIN(*Pw, (cw - 120) / 2); *Gap = 24; }
    else *Gap = MAX(24L, cw - *Pw);
}
/* lays out (and with s, draws) the pages; returns how wide they all are */
static LONG Pages(PSURFACE s, RECT c, LONG x0)
{
    LONG ph, pw, gap, y0 = c.top + 40;
    PageSize(c, &pw, &ph, &gap);
    if (!TwoPages) x0 += gap / 2 - 40;
    LONG x = x0;
    PAPXFONT f = DocFont();
    LONG lh = Zoom == 0 ? 20 : Zoom == 1 ? 25 : 31, margin = pw / 10;
    LONG tw = pw - 2 * margin, y = y0 + margin, page = 0;
    BOOLEAN started = FALSE;
    CHAR line[256];
    PCSTR p = Text;
    while (p && *p) {
        if (!started) {
            if (s && x < c.right && x + pw > c.left) {
                GdiFillRect(s, MakeRect(x + 3, y0 + 4, pw, ph), ARGB(40, 0, 0, 0));
                GdiFillRect(s, MakeRect(x, y0, pw, ph), RGB(255, 255, 255) | 0xFF000000);
                CHAR pn[16];
                _snprintf(pn, sizeof(pn), "%ld", page + 1);
                FontDraw(s, Apxw.FontSmall, x + pw / 2 - FontMeasure(Apxw.FontSmall, pn) / 2, y0 + ph - margin / 3, pn, SOFT);
            }
            started = TRUE;
        }
        BOOLEAN brk = FALSE;
        if (*p == '\f') { p++; brk = TRUE; }
        else if (*p == '\n') { y += lh; p++; }
        else {
            ULONG n = 0, last = 0;
            while (p[n] && p[n] != '\n' && p[n] != '\f' && n < sizeof(line) - 1) {
                if (FontMeasureN(f, p, n + 1) > tw) break;
                if (p[n] == ' ') last = n;
                n++;
            }
            if (p[n] && p[n] != '\n' && p[n] != '\f' && last) n = last;
            if (!n) n = 1;
            if (s && x < c.right && x + pw > c.left) {
                memcpy(line, p, n); line[n] = 0;
                /* the find match, highlighted */
                if (FindLen && (ULONG)(p - Text) <= FindAt && FindAt < (ULONG)(p - Text) + n) {
                    LONG hx = FontMeasureN(f, p, FindAt - (ULONG)(p - Text));
                    GdiFillRect(s, MakeRect(x + margin + hx, y - lh + 6, FontMeasureN(f, Text + FindAt, FindLen), lh), RGB(255, 225, 90) | 0xFF000000);
                }
                FontDraw(s, f, x + margin, y, line, INK);
            }
            p += n;
            if (*p == ' ') p++;
            y += lh;
            if (*p == '\n') p++;
        }
        if (brk || y > y0 + ph - margin) { started = FALSE; y = y0 + margin; page++; x += pw + gap; }
    }
    if (started) x += pw + gap;
    return x - x0;
}
static LONG FindPageX(RECT c)                   /* where the find match's page starts */
{
    LONG ph, pw, gap;
    PageSize(c, &pw, &ph, &gap);
    PAPXFONT f = DocFont();
    LONG lh = Zoom == 0 ? 20 : Zoom == 1 ? 25 : 31, margin = pw / 10, tw = pw - 2 * margin, y = margin, page = 0;
    for (PCSTR p = Text; p && *p && (ULONG)(p - Text) < FindAt;) {
        if (*p == '\f') { p++; page++; y = margin; continue; }
        if (*p == '\n') { y += lh; p++; }
        else { ULONG n = 0, last = 0; while (p[n] && p[n] != '\n' && p[n] != '\f' && FontMeasureN(f, p, n + 1) <= tw) { if (p[n] == ' ') last = n; n++; } if (p[n] && p[n] != '\n' && p[n] != '\f' && last) n = last; if (!n) n = 1; p += n; if (*p == ' ') p++; y += lh; if (*p == '\n') p++; }
        if (y > ph - margin) { page++; y = margin; }
    }
    return page * (pw + gap);
}

static VOID PaintHome(PSHWINDOW w, PSURFACE s, RECT c)
{
    LONG e = MetroEnter(PageAt, 0);
    FontDraw(s, MetroFont(42), c.left + 116 + e / 2, c.top + 80, "Apex Reader", INK);
    LONG x = c.left + 116 + e, y = c.top + 150;
    FontDraw(s, MetroFont(26), x, y, "Recent", INK);
    if (!RecentCount) FontDraw(s, Apxw.FontUi, x, y + 40, "Documents you read show up here.", SOFT);
    for (ULONG i = 0; i < RecentCount; i++) {
        RECT r = MakeRect(x, y + 24 + (LONG)i * 64, 420, 58);
        if (w->Hot == ID_RECENT + (int)i) GdiFillRect(s, r, ARGB(30, 127, 0, 85));
        GdiFillRect(s, MakeRect(r.left + 6, r.top + 6, 46, 46), ACC);
        GdiDrawImageScaled(s, StoreIcons.Reader, MakeRect(r.left + 11, r.top + 11, 36, 36), 255);
        CHAR n[96], p[200];
        ShUtf16ToUtf8(n, sizeof(n), ShLeafName(Recent[i]), (ULONG)wcslen(ShLeafName(Recent[i])));
        ShUtf16ToUtf8(p, sizeof(p), Recent[i], (ULONG)wcslen(Recent[i]));
        FontDrawFit(s, Apxw.FontUiBold, r.left + 64, r.top + 24, n, INK, 350);
        FontDrawFit(s, Apxw.FontSmall, r.left + 64, r.top + 44, p, SOFT, 350);
        Hit(r, ID_RECENT + (int)i);
    }
    LONG bx = x + 520 + MetroEnter(PageAt, 1);
    FontDraw(s, MetroFont(26), bx, y, "Browse", INK);
    RECT b = MakeRect(bx, y + 24, 250, 250);
    GdiFillRect(s, b, w->Hot == ID_BROWSE ? RGB(150, 20, 105) | 0xFF000000 : ACC);
    MetroGlyph(s, MG_OPEN, b.left + 125, b.top + 110, RGB(255, 255, 255));
    FontDraw(s, MetroFont(20), b.left + 16, b.bottom - 18, "Open a document", RGB(255, 255, 255));
    Hit(b, ID_BROWSE);
    FontDraw(s, Apxw.FontSmall, bx, b.bottom + 30, "Text files, RTF documents and PDFs (their text).", SOFT);
}

static VOID PaintPick(PSHWINDOW w, PSURFACE s, RECT c)
{
    LONG e = MetroEnter(PageAt, 0);
    MetroHeader(s, c, "Files", TRUE, w->Hot == ID_BACK, INK, e);
    Hit(MetroBackRect(c), ID_BACK);
    static const int folders[3] = { UF_DOCUMENTS, UF_DOWNLOADS, UF_DESKTOP };
    static PCSTR const fnames[3] = { "Documents", "Downloads", "Desktop" };
    LONG fx = c.left + 116;
    for (int k = 0; k < 3; k++) {
        LONG tw = FontMeasure(MetroFont(20), fnames[k]);
        RECT r = MakeRect(fx, c.top + 100, tw + 10, 30);
        FontDraw(s, MetroFont(20), fx, c.top + 122, fnames[k], folders[k] == Folder ? ACC : w->Hot == ID_FOLDER + k ? INK : SOFT);
        Hit(r, ID_FOLDER + k);
        fx += tw + 30;
    }
    if (!FileCount) FontDraw(s, Apxw.FontUi, c.left + 116, c.top + 180, "There are no documents Apex Reader can open here.", SOFT);
    LONG per = MAX(1L, (c.bottom - c.top - 220) / 64);
    for (ULONG i = 0; i < FileCount; i++) {
        LONG col = (LONG)i / per, row = (LONG)i % per;
        RECT r = MakeRect(c.left + 116 + col * 340 + MetroEnter(PageAt, (int)col + 1), c.top + 150 + row * 64, 330, 58);
        if (w->Hot == ID_FILE + (int)i) GdiFillRect(s, r, ARGB(30, 127, 0, 85));
        GdiFillRect(s, MakeRect(r.left + 4, r.top + 4, 50, 50), Files[i].Dir ? RGB(230, 180, 40) | 0xFF000000 : ACC);
        MetroGlyph(s, Files[i].Dir ? MG_OPEN : MG_LIST, r.left + 29, r.top + 29, RGB(255, 255, 255));
        CHAR n[96];
        ShUtf16ToUtf8(n, sizeof(n), Files[i].Name, (ULONG)wcslen(Files[i].Name));
        FontDrawFit(s, Apxw.FontUiBold, r.left + 66, r.top + 34, n, INK, 260);
        Hit(r, ID_FILE + (int)i);
    }
}

static VOID PaintDoc(PSHWINDOW w, PSURFACE s, RECT c)
{
    LONG e = MetroEnter(PageAt, 0);
    ContentW = Pages(s, c, c.left + 40 - ScrollX + e) + 80;
    GdiFillRect(s, MakeRect(c.left, c.top, c.right - c.left, 32), ARGB(200, 232, 232, 232));
    FontDrawFit(s, Apxw.FontUi, c.left + 40, c.top + 22, DocName, SOFT, c.right - c.left - 300);
    if (Finding) {
        RECT fb = MakeRect(c.right - 360, c.top + 4, 320, 26);
        GdiFillRect(s, fb, RGB(255, 255, 255) | 0xFF000000);
        GdiRoundFrame(s, fb, 0, ACC);
        CHAR t[64];
        _snprintf(t, sizeof(t), "Find: %s_", Find);
        FontDraw(s, Apxw.FontUi, fb.left + 8, fb.top + 18, t, INK);
        FontDraw(s, Apxw.FontSmall, fb.right - 90, fb.top + 18, "Enter: next", SOFT);
    }
    UNREFERENCED_PARAMETER(w);
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    HitN = 0;
    GdiFillRect(s, c, View == V_DOC ? BG : RGB(255, 255, 255) | 0xFF000000);
    if (View == V_HOME) PaintHome(w, s, c);
    else if (View == V_PICK) PaintPick(w, s, c);
    else PaintDoc(w, s, c);
    if (BarUp) {
        METRO_BUTTON b[5];
        memcpy(b, Bar, sizeof(b));
        b[2].Label = TwoPages ? "One page" : "Two pages";
        int n = View == V_DOC ? 5 : 1;
        MetroAppBar(s, c, b, n, w->Hot, RGB(90, 0, 60), RGB(255, 255, 255) | 0xFF000000, (256 - MetroEase(BarAt, 250)) * 88 / 256);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (BarUp) { int h = MetroAppBarHit(c, Bar, View == V_DOC ? 5 : 1, x, y); if (h) return h; }
    for (int k = HitN - 1; k >= 0; k--) if (PtInRect(&Hits[k].R, x, y)) return Hits[k].Id;
    return 0;
}

static VOID ShowBar(BOOLEAN On) { BarUp = On; BarAt = ShTicks(); if (ShAnimations) ShWantFrames(); }
static VOID Go(int V) { View = V; ScrollX = 0; PageAt = ShTicks(); if (ShAnimations) ShWantFrames(); }

static VOID FindNext(RECT c)
{
    if (!FindLen || !Text) return;
    for (ULONG pass = 0; pass < 2; pass++) {
        ULONG from = pass ? 0 : FindAt + 1;
        for (ULONG i = from; i + FindLen <= TextLen; i++)
            if (!_strnicmp(Text + i, Find, FindLen)) { FindAt = i; ScrollX = MAX(0L, FindPageX(c) - 40); return; }
    }
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    BOOLEAN bar = id >= ID_OPEN && id <= ID_ZOUT;
    if (BarUp && !bar) { ShowBar(FALSE); ShInvalidateWindow(w); return; }
    if (bar) ShowBar(FALSE);
    if (id == ID_BACK) Go(V_HOME);
    else if (id == ID_BROWSE || id == ID_OPEN) { OpenFolder(Folder); Go(V_PICK); }
    else if (id >= ID_FOLDER && id < ID_FOLDER + 3) { static const int f[3] = { UF_DOCUMENTS, UF_DOWNLOADS, UF_DESKTOP }; OpenFolder(f[id - ID_FOLDER]); PageAt = ShTicks(); }
    else if (id >= ID_RECENT && id < ID_RECENT + (int)RecentCount) { WCHAR p[260]; wcscpy(p, Recent[id - ID_RECENT]); ReaderOpenFile(p); }
    else if (id >= ID_FILE && id < ID_FILE + (int)FileCount) {
        WCHAR p[260];
        ShJoinPath(p, ARRAYSIZE(p), PickDir, Files[id - ID_FILE].Name);
        if (Files[id - ID_FILE].Dir) { ListFolder(p); PageAt = ShTicks(); }
        else ReaderOpenFile(p);
    }
    else if (id == ID_FIND) { Finding = TRUE; FindLen = 0; Find[0] = 0; }
    else if (id == ID_PAGES) TwoPages = !TwoPages;
    else if (id == ID_ZIN) Zoom = MIN(Zoom + 1, 2);
    else if (id == ID_ZOUT) Zoom = MAX(Zoom - 1, 0);
    ShInvalidateWindow(w);
}

static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y) { UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); ShowBar(!BarUp); ShInvalidateWindow(w); }
static VOID Scroll(PSHWINDOW w, LONG d) { RECT c = ShClientRect(w); ScrollX = CLAMP(ScrollX + d, 0L, MAX(0L, ContentW - (c.right - c.left))); ShInvalidateWindow(w); }
static VOID Wheel(PSHWINDOW w, LONG Delta) { if (View == V_DOC) Scroll(w, -Delta * 3); }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    RECT c = ShClientRect(w);
    if (Finding) {
        if (k->Code == 0x01 && !k->E0) Finding = FALSE;
        else if (k->Code == 0x1C) { FindNext(c); }
        else if (k->Code == 0x0E) { if (FindLen) Find[--FindLen] = 0; }
        else if (k->Ch >= ' ' && FindLen < sizeof(Find) - 1) { Find[FindLen++] = (CHAR)k->Ch; Find[FindLen] = 0; FindAt = 0; if (!_strnicmp(Text, Find, FindLen)) FindAt = 0; else FindNext(c); }
        ShInvalidateWindow(w);
        return;
    }
    if ((k->Code == 0x01 && !k->E0) || k->Code == 0x0E) {
        if (BarUp) ShowBar(FALSE); else if (View != V_HOME) Go(V_HOME); else if (k->Code == 0x01) { MetroClose(w); return; }
        ShInvalidateWindow(w);
        return;
    }
    if (k->Ctrl && k->Code == 0x21 && View == V_DOC) { Finding = TRUE; FindLen = 0; Find[0] = 0; ShInvalidateWindow(w); return; }   /* Ctrl+F */
    if (k->Ctrl && k->Code == 0x18) { OpenFolder(Folder); Go(V_PICK); ShInvalidateWindow(w); return; }                            /* Ctrl+O */
    if (k->E0 && (k->Code == 0x4D || k->Code == 0x51)) Scroll(w, 300);
    if (k->E0 && (k->Code == 0x4B || k->Code == 0x49)) Scroll(w, -300);
    if (k->E0 && k->Code == 0x47) Scroll(w, -ScrollX);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (w->Open && !w->Minimized && (MetroAnimating(PageAt) || MetroAnimating(BarAt))) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { if (View == V_PICK) View = V_HOME; BarUp = FALSE; PageAt = ShTicks(); MetroOpened(w); }

VOID ReaderInitialize(VOID)
{
    SHWINDOW *w = &ReaderWindow;
    MetroInitWindow(w, "Apex Reader", StoreIcons.Reader16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
