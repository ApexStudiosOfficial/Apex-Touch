/*
 * storeapps.c - ApexOS Touch: what the Apex Store's own apps and games share
 *
 *   - which of them are installed (\SystemRoot\STOREAPP.INI, one program per line): the Store's
 *     Install adds one, and it shows up in All apps with a tile of its own on Start; its Uninstall
 *     takes it away again
 *   - their icons (\SystemRoot\APPS\*.AIM, drawn by tools/mkstoreapps.py)
 *   - running full screen the way Windows 8's apps did (no title bar, no frame, no taskbar): the
 *     Windows key steps them aside for the Start screen and their tile brings them back; Alt+F4
 *     closes them
 *   - the Metro pieces: the big light page title, the round back button, the app bar that comes up
 *     from the bottom on a right-click, its round buttons and their glyphs, the entrance slide
 *   - the live tiles (Apex Weather's temperature, Apex News's headline)
 */
#include "shell.h"
#include "web.h"

STORE_ICONS StoreIcons;

/* ============================================================ installed or not */
#define MAX_SAPPS 40
static CHAR Installed[MAX_SAPPS][24];
static ULONG InstalledCount;
static const WCHAR IniPath[] = L"\\SystemRoot\\STOREAPP.INI";

static VOID LoadInstalled(VOID)
{
    PVOID d = NULL;
    ULONG n = 0;
    InstalledCount = 0;
    if (!NT_SUCCESS(IoReadWholeFile(IniPath, &d, &n)) || !d) return;
    PCHAR p = d, end = p + n;
    while (p < end && InstalledCount < MAX_SAPPS) {
        PCHAR e = p;
        while (e < end && *e != '\r' && *e != '\n') e++;
        ULONG len = (ULONG)MIN((SIZE_T)(e - p), sizeof(Installed[0]) - 1);
        if (len) { memcpy(Installed[InstalledCount], p, len); Installed[InstalledCount][len] = 0; InstalledCount++; }
        p = e;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    ExFreePool(d);
}

static VOID SaveInstalled(VOID)
{
    CHAR b[MAX_SAPPS * 26];
    ULONG o = 0;
    for (ULONG i = 0; i < InstalledCount; i++) o += (ULONG)_snprintf(b + o, sizeof(b) - o, "%s\r\n", Installed[i]);
    IoWriteWholeFile(IniPath, b, o);               /* (on the disc, without installing ApexOS, it's only remembered until restart) */
}

BOOLEAN StoreAppInstalled(PCSTR Exe)
{
    for (ULONG i = 0; i < InstalledCount; i++) if (!_stricmp(Installed[i], Exe)) return TRUE;
    return FALSE;
}

VOID StoreAppSetInstalled(PCSTR Exe, BOOLEAN On)
{
    if (On == StoreAppInstalled(Exe)) return;
    if (On && InstalledCount < MAX_SAPPS) { strncpy(Installed[InstalledCount], Exe, sizeof(Installed[0]) - 1); Installed[InstalledCount][sizeof(Installed[0]) - 1] = 0; InstalledCount++; }
    if (!On) {
        ULONG o = 0;
        for (ULONG i = 0; i < InstalledCount; i++) if (_stricmp(Installed[i], Exe)) memmove(Installed[o++], Installed[i], sizeof(Installed[0]));
        InstalledCount = o;
        const SH_PROGRAM *p = ShFindProgram(Exe);
        if (p && p->Window && p->Window->Open) ShCloseWindow(p->Window);
    }
    SaveInstalled();
    if (On) SmWin8PinNew(Exe); else SmWin8Unpin(Exe);
    ShInstalledChanged();
}

/* ============================================================ full screen, the Windows 8 way */
static PSHWINDOW Metro[16];
static BOOLEAN MetroFull[16];
static ULONG MetroCount;

static int MetroIndex(PSHWINDOW w) { for (ULONG i = 0; i < MetroCount; i++) if (Metro[i] == w) return (int)i; return -1; }

VOID MetroInitWindow(PSHWINDOW w, PCSTR Title, PAPXIMAGE Icon)
{
    w->Title = Title;
    w->Icon = Icon ? Icon : ShIcons.Setup;
    w->Frameless = TRUE;
    w->Rect = MakeRect(0, 0, Apxw.Width, Apxw.Height);
    w->NoDarkFilter = TRUE;
    if (MetroCount < ARRAYSIZE(Metro)) Metro[MetroCount++] = w;
}

VOID MetroOpened(PSHWINDOW w)
{
    int i = MetroIndex(w);
    if (i >= 0) MetroFull[i] = TRUE;
    ShSetFullScreen(w, TRUE);
}

/* back from the taskbar or its tile: full screen again */
VOID MetroTick(PSHWINDOW w)
{
    int i = MetroIndex(w);
    if (i < 0 || !w->Open || w->Minimized) return;
    if (!MetroFull[i] || (ShIsActive(w) && ShFullScreenWindow() != w)) { MetroFull[i] = TRUE; ShSetFullScreen(w, TRUE); }
}

static VOID MetroLeave(PSHWINDOW w, BOOLEAN Close)
{
    int i = MetroIndex(w);
    if (i >= 0) MetroFull[i] = FALSE;
    ShSetFullScreen(w, FALSE);
    if (Close) ShCloseWindow(w); else ShMinimizeWindow(w);
}
VOID MetroClose(PSHWINDOW w) { MetroLeave(w, TRUE); }

/* the Windows key: whichever is showing steps aside */
VOID MetroLeaveAll(VOID)
{
    for (ULONG i = 0; i < MetroCount; i++) if (Metro[i]->Open && MetroFull[i] && !Metro[i]->Minimized) MetroLeave(Metro[i], FALSE);
}

BOOLEAN MetroQueryClose(PSHWINDOW w)
{
    int i = MetroIndex(w);
    if (i >= 0) MetroFull[i] = FALSE;
    ShSetFullScreen(w, FALSE);
    return TRUE;
}

/* Alt+F4 closes it; TRUE: the key was used */
BOOLEAN MetroKey(PSHWINDOW w, PKEY_EVENT k)
{
    if (!k->Up && k->Alt && k->Code == 0x3E) { MetroLeave(w, TRUE); return TRUE; }
    return FALSE;
}

/* ============================================================ Metro pieces */
PAPXFONT MetroFont(LONG Size) { return WebFont(FF_SANS, FALSE, FALSE, Size); }
PAPXFONT MetroBold(LONG Size) { return WebFont(FF_SANS, TRUE, FALSE, Size); }

/* 0..256, quick then settling */
LONG MetroEase(ULONGLONG From, LONG Ms)
{
    if (!ShAnimations) return 256;
    LONG t = (LONG)MIN(ShTicks() - From, (ULONGLONG)Ms) * 256 / Ms, u = 256 - t;
    return 256 - u * u / 256 * u / 256;
}
/* how far right the page still is as it comes in (Windows 8's entrance), the k-th part a little later */
LONG MetroEnter(ULONGLONG From, int k)
{
    if (!ShAnimations) return 0;
    ULONGLONG start = From + (ULONGLONG)k * 50;
    if (ShTicks() < start) return 120;
    return (256 - MetroEase(start, 420)) * 120 / 256;
}
BOOLEAN MetroAnimating(ULONGLONG From) { return ShAnimations && ShTicks() - From < 700; }

RECT MetroBackRect(RECT c) { return MakeRect(c.left + 36, c.top + 44, 40, 40); }

VOID MetroHeader(PSURFACE s, RECT c, PCSTR Title, BOOLEAN Back, BOOLEAN BackHot, ULONG Ink, LONG Off)
{
    if (Back) {
        RECT b = MetroBackRect(c);
        b.left += Off / 2; b.right += Off / 2;
        if (BackHot) GdiRoundRect(s, b, 20, ARGB(50, (Ink >> 16) & 255, (Ink >> 8) & 255, Ink & 255), ARGB(50, (Ink >> 16) & 255, (Ink >> 8) & 255, Ink & 255));
        GdiRoundFrame(s, b, 20, Ink); GdiRoundFrame(s, InflateRectR(b, -1), 19, Ink);
        MetroGlyph(s, MG_BACK, (b.left + b.right) / 2, (b.top + b.bottom) / 2, Ink);
    }
    FontDrawFit(s, MetroFont(42), c.left + 116 + Off / 2, c.top + 80, Title, Ink, c.right - c.left - 140);
}

/* the app bar: a band along the bottom with round buttons and their names */
RECT MetroAppBarRect(RECT c) { return MakeRect(c.left, c.bottom - 88, c.right - c.left, 88); }
static RECT BarButton(RECT c, const METRO_BUTTON *B, int n, int i)
{
    RECT bar = MetroAppBarRect(c);
    int left = 0, right = 0;
    for (int k = 0; k < n; k++) if (B[k].Right) right++; else left++;
    int li = 0, ri = 0;
    for (int k = 0; k < i; k++) if (B[k].Right) ri++; else li++;
    if (B[i].Right) return MakeRect(bar.right - 20 - (right - ri) * 100, bar.top + 6, 100, 78);
    return MakeRect(bar.left + 20 + li * 100, bar.top + 6, 100, 78);
}
VOID MetroAppBar(PSURFACE s, RECT c, const METRO_BUTTON *B, int n, int Hot, ULONG Back, ULONG Ink, LONG Rise)
{
    RECT bar = MetroAppBarRect(c);
    bar.top += Rise; bar.bottom += Rise;
    GdiFillRect(s, bar, Back | 0xFF000000);
    for (int i = 0; i < n; i++) {
        RECT r = BarButton(c, B, n, i);
        r.top += Rise; r.bottom += Rise;
        LONG cx = (r.left + r.right) / 2, cy = r.top + 24;
        RECT circ = MakeRect(cx - 20, cy - 20, 40, 40);
        if (Hot == B[i].Id) GdiRoundRect(s, circ, 20, ARGB(60, 255, 255, 255), ARGB(60, 255, 255, 255));
        GdiRoundFrame(s, circ, 20, Ink); GdiRoundFrame(s, InflateRectR(circ, -1), 19, Ink);
        MetroGlyph(s, B[i].Glyph, cx, cy, Ink);
        LONG tw = FontMeasure(Apxw.FontSmall, B[i].Label);
        FontDraw(s, Apxw.FontSmall, cx - tw / 2, r.top + 64, B[i].Label, Ink);
    }
}
int MetroAppBarHit(RECT c, const METRO_BUTTON *B, int n, LONG x, LONG y)
{
    for (int i = 0; i < n; i++) { RECT r = BarButton(c, B, n, i); if (PtInRect(&r, x, y)) return B[i].Id; }
    RECT bar = MetroAppBarRect(c);
    return PtInRect(&bar, x, y) ? -1 : 0;
}

/* a thick line: the glyphs are drawn with these */
static VOID Thick(PSURFACE s, LONG x0, LONG y0, LONG x1, LONG y1, ULONG c)
{
    GdiLine(s, x0, y0, x1, y1, c);
    GdiLine(s, x0 + 1, y0, x1 + 1, y1, c);
    GdiLine(s, x0, y0 + 1, x1, y1 + 1, c);
}
static VOID Ring(PSURFACE s, LONG cx, LONG cy, LONG r, ULONG c) { GdiRoundFrame(s, MakeRect(cx - r, cy - r, 2 * r, 2 * r), r, c); GdiRoundFrame(s, MakeRect(cx - r + 1, cy - r + 1, 2 * r - 2, 2 * r - 2), r - 1, c); }
static VOID Dot(PSURFACE s, LONG cx, LONG cy, LONG r, ULONG c) { GdiRoundRect(s, MakeRect(cx - r, cy - r, 2 * r, 2 * r), r, c, c); }

/* the Metro glyphs: plain line drawings about 18 pixels across */
VOID MetroGlyph(PSURFACE s, int g, LONG x, LONG y, ULONG c)
{
    switch (g) {
    case MG_BACK: Thick(s, x - 8, y, x + 8, y, c); Thick(s, x - 8, y, x - 2, y - 6, c); Thick(s, x - 8, y, x - 2, y + 6, c); break;
    case MG_NEXT: Thick(s, x - 8, y, x + 8, y, c); Thick(s, x + 8, y, x + 2, y - 6, c); Thick(s, x + 8, y, x + 2, y + 6, c); break;
    case MG_REFRESH:
        GdiRoundFrame(s, MakeRect(x - 8, y - 8, 16, 16), 8, c); GdiRoundFrame(s, MakeRect(x - 7, y - 7, 14, 14), 7, c);
        Thick(s, x + 6, y - 9, x + 7, y - 3, c); Thick(s, x + 7, y - 3, x + 1, y - 4, c); break;
    case MG_ADD: Thick(s, x - 8, y, x + 8, y, c); Thick(s, x, y - 8, x, y + 8, c); break;
    case MG_REMOVE: Thick(s, x - 8, y, x + 8, y, c); break;
    case MG_CLOSE: Thick(s, x - 7, y - 7, x + 7, y + 7, c); Thick(s, x + 7, y - 7, x - 7, y + 7, c); break;
    case MG_PLAY: for (LONG k = 0; k < 14; k++) GdiFillRect(s, MakeRect(x - 5 + k, y - 7 + k / 2, 1, 14 - k), c); break;
    case MG_PAUSE: GdiFillRect(s, MakeRect(x - 6, y - 7, 4, 14), c); GdiFillRect(s, MakeRect(x + 2, y - 7, 4, 14), c); break;
    case MG_PREV: GdiFillRect(s, MakeRect(x - 8, y - 6, 2, 13), c); for (LONG k = 0; k < 12; k++) GdiFillRect(s, MakeRect(x - 5 + k, y - k * 6 / 11, 1, 2 * (k * 6 / 11) + 1), c); break;
    case MG_SKIP: GdiFillRect(s, MakeRect(x + 7, y - 6, 2, 13), c); for (LONG k = 0; k < 12; k++) GdiFillRect(s, MakeRect(x - 5 + k, y - (11 - k) * 6 / 11, 1, 2 * ((11 - k) * 6 / 11) + 1), c); break;
    case MG_SHUFFLE: Thick(s, x - 8, y - 5, x + 6, y + 5, c); Thick(s, x - 8, y + 5, x + 6, y - 5, c); Thick(s, x + 6, y - 5, x + 2, y - 6, c); Thick(s, x + 6, y + 5, x + 2, y + 6, c); break;
    case MG_REPEAT: GdiRoundFrame(s, MakeRect(x - 8, y - 5, 16, 10), 4, c); GdiRoundFrame(s, MakeRect(x - 7, y - 4, 14, 8), 3, c); Thick(s, x + 2, y - 8, x + 5, y - 5, c); Thick(s, x + 2, y - 2, x + 5, y - 5, c); break;
    case MG_PIN: Thick(s, x - 3, y - 8, x + 3, y - 8, c); GdiFillRect(s, MakeRect(x - 2, y - 8, 4, 8), c); Thick(s, x - 6, y, x + 6, y, c); Thick(s, x, y, x, y + 8, c); break;
    case MG_SEARCH: Ring(s, x - 2, y - 2, 6, c); Thick(s, x + 2, y + 2, x + 8, y + 8, c); break;
    case MG_SETTINGS: Ring(s, x, y, 7, c); Ring(s, x, y, 3, c); for (int k = 0; k < 8; k++) { static const SHORT dx[8] = { 0, 7, 10, 7, 0, -7, -10, -7 }, dy[8] = { -10, -7, 0, 7, 10, 7, 0, -7 }; Dot(s, x + dx[k], y + dy[k], 2, c); } break;
    case MG_FAVORITE:
        for (int k = 0; k < 5; k++) {                   /* a star outline */
            static const SHORT px[10] = { 0, 3, 9, 4, 6, 0, -6, -4, -9, -3 }, py[10] = { -9, -3, -3, 1, 8, 4, 8, 1, -3, -3 };
            int a = 2 * k, b = (2 * k + 1) % 10, d = (2 * k + 2) % 10;
            Thick(s, x + px[a], y + py[a], x + px[b], y + py[b], c); Thick(s, x + px[b], y + py[b], x + px[d], y + py[d], c);
        }
        break;
    case MG_LIST: for (int k = 0; k < 4; k++) { GdiFillRect(s, MakeRect(x - 8, y - 7 + k * 5, 2, 2), c); GdiFillRect(s, MakeRect(x - 4, y - 7 + k * 5, 12, 2), c); } break;
    case MG_GRID: for (int k = 0; k < 4; k++) GdiFillRect(s, MakeRect(x - 8 + (k & 1) * 9, y - 8 + (k / 2) * 9, 7, 7), c); break;
    case MG_PLACE: Ring(s, x, y - 3, 6, c); Thick(s, x - 5, y + 1, x, y + 9, c); Thick(s, x + 5, y + 1, x, y + 9, c); Dot(s, x, y - 3, 2, c); break;
    case MG_ZOOMIN: Ring(s, x - 2, y - 2, 7, c); Thick(s, x + 3, y + 3, x + 8, y + 8, c); Thick(s, x - 5, y - 2, x + 1, y - 2, c); Thick(s, x - 2, y - 5, x - 2, y + 1, c); break;
    case MG_ZOOMOUT: Ring(s, x - 2, y - 2, 7, c); Thick(s, x + 3, y + 3, x + 8, y + 8, c); Thick(s, x - 5, y - 2, x + 1, y - 2, c); break;
    case MG_FONT: Thick(s, x - 7, y + 8, x - 1, y - 8, c); Thick(s, x - 1, y - 8, x + 5, y + 8, c); Thick(s, x - 4, y + 2, x + 2, y + 2, c); break;
    case MG_OPEN: GdiRoundFrame(s, MakeRect(x - 9, y - 5, 18, 13), 0, c); Thick(s, x - 9, y - 5, x - 9, y - 8, c); Thick(s, x - 9, y - 8, x - 2, y - 8, c); Thick(s, x - 2, y - 8, x, y - 5, c); break;
    case MG_CHECK: Thick(s, x - 8, y, x - 3, y + 6, c); Thick(s, x - 3, y + 6, x + 8, y - 6, c); break;
    case MG_HELP: Ring(s, x, y, 9, c); FontDraw(s, Apxw.FontUiBold, x - 3, y + 5, "?", c); break;
    case MG_SHARE: Ring(s, x - 5, y, 3, c); Ring(s, x + 5, y - 6, 3, c); Ring(s, x + 5, y + 6, 3, c); GdiLine(s, x - 2, y - 1, x + 2, y - 5, c); GdiLine(s, x - 2, y + 1, x + 2, y + 5, c); break;
    case MG_CLOCK: Ring(s, x, y, 9, c); Thick(s, x, y, x, y - 6, c); Thick(s, x, y, x + 4, y + 2, c); break;
    case MG_MUSIC: Dot(s, x - 5, y + 6, 3, c); Dot(s, x + 5, y + 4, 3, c); Thick(s, x - 3, y + 6, x - 3, y - 7, c); Thick(s, x + 7, y + 4, x + 7, y - 9, c); Thick(s, x - 3, y - 7, x + 7, y - 9, c); break;
    case MG_TROPHY: GdiRoundFrame(s, MakeRect(x - 6, y - 8, 12, 9), 4, c); Thick(s, x, y + 1, x, y + 6, c); Thick(s, x - 5, y + 7, x + 5, y + 7, c); Ring(s, x - 8, y - 4, 2, c); Ring(s, x + 8, y - 4, 2, c); break;
    }
}

/* a small deterministic random generator (each app keeps its own seed) */
ULONG StoreRand(PULONG Seed) { *Seed = *Seed * 1103515245u + 12345u; return (*Seed >> 8) & 0xFFFFFF; }

/* ============================================================ the icons */
static VOID LoadIcon(PAPXIMAGE *Big, PAPXIMAGE *Small, PCWSTR Name)
{
    WCHAR p[64];
    _snwprintf(p, ARRAYSIZE(p), L"\\SystemRoot\\APPS\\%s.AIM", Name);
    *Big = ShLoadImageFile(p);
    _snwprintf(p, ARRAYSIZE(p), L"\\SystemRoot\\APPS\\%s16.AIM", Name);
    *Small = ShLoadImageFile(p);
    if (!*Big) *Big = ShIcons.Setup;
    if (!*Small) *Small = ShIcons.Setup16 ? ShIcons.Setup16 : *Big;
}

VOID StoreAppsInitialize(VOID)
{
    LoadInstalled();
    LoadIcon(&StoreIcons.Weather, &StoreIcons.Weather16, L"WEATHER");
    LoadIcon(&StoreIcons.News, &StoreIcons.News16, L"NEWS");
    LoadIcon(&StoreIcons.Reader, &StoreIcons.Reader16, L"READER");
    LoadIcon(&StoreIcons.Music, &StoreIcons.Music16, L"MUSIC");
    LoadIcon(&StoreIcons.Recipes, &StoreIcons.Recipes16, L"RECIPES");
    LoadIcon(&StoreIcons.WordGrid, &StoreIcons.WordGrid16, L"WORDGRID");
    LoadIcon(&StoreIcons.RopeDrop, &StoreIcons.RopeDrop16, L"ROPEDROP");
    LoadIcon(&StoreIcons.Minefield, &StoreIcons.Minefield16, L"MINEFLD");
    LoadIcon(&StoreIcons.TileMatch, &StoreIcons.TileMatch16, L"TILEMTCH");
    LoadIcon(&StoreIcons.SkyDash, &StoreIcons.SkyDash16, L"SKYDASH");
    WeatherInitialize();
    NewsInitialize();
    ReaderInitialize();
    MusicHubInitialize();
    RecipesInitialize();
    WordGridInitialize();
    RopeDropInitialize();
    MinefieldInitialize();
    TileMatchInitialize();
    SkyDashInitialize();
}

/* each one's tile colour on Start (Windows 8's apps each had theirs) */
ULONG StoreAppTileColor(PCSTR Exe)
{
    static const struct { PCSTR Exe; ULONG Color; } t[] = {
        { "weather.exe", RGB(38, 114, 236) }, { "news.exe", RGB(165, 0, 38) }, { "reader.exe", RGB(127, 0, 85) },
        { "musichub.exe", RGB(235, 90, 0) }, { "recipes.exe", RGB(96, 169, 23) }, { "wordgrid.exe", RGB(0, 171, 169) },
        { "ropedrop.exe", RGB(27, 161, 226) }, { "minefield.exe", RGB(22, 96, 46) }, { "tilematch.exe", RGB(162, 0, 255) },
        { "skydash.exe", RGB(240, 150, 9) },
    };
    for (ULONG i = 0; i < ARRAYSIZE(t); i++) if (!_stricmp(Exe, t[i].Exe)) return t[i].Color;
    return 0;
}

/* the live tiles: TRUE when it drew the tile's face itself */
BOOLEAN StoreAppLiveTile(PCSTR Exe, PSURFACE s, RECT r, ULONG Alpha, BOOLEAN Small)
{
    if (Small) return FALSE;
    ULONG white = ARGB(Alpha, 255, 255, 255), soft = ARGB(Alpha * 210 / 255, 255, 255, 255);
    LONG tw = r.right - r.left;
    if (!_stricmp(Exe, "weather.exe")) {
        CHAR temp[16], cond[40], place[40];
        WeatherNow(temp, sizeof(temp), cond, sizeof(cond), place, sizeof(place));
        FontDraw(s, MetroFont(36), r.left + 12, r.top + 50, temp, white);
        FontDrawFit(s, Apxw.FontUi, r.left + 14, r.top + 72, cond, soft, tw - 24);
        FontDrawFit(s, Apxw.FontSmall, r.left + 10, r.bottom - 10, place, white, tw - 20);
        return TRUE;
    }
    if (!_stricmp(Exe, "news.exe")) {
        PCSTR h = NewsHeadline((ULONG)(KeQueryTickCount() / 8000));
        ShDrawWrapped(s, Apxw.FontUiBold, r.left + 12, r.top + 22, tw - 24, h, white, 3);
        FontDraw(s, Apxw.FontSmall, r.left + 10, r.bottom - 10, "Apex News", white);
        return TRUE;
    }
    return FALSE;
}

/* a store app's picture (\SystemRoot\APPS\<name>.JPG), decoded by the codecs at its own size, as an APXIMAGE
   (ShLoadImageFile only takes the system's own .AIM pictures) */
PAPXIMAGE StoreLoadPicture(PCWSTR Path, LONG W, LONG H)
{
    PVOID data;
    ULONG size;
    if (!NT_SUCCESS(IoReadWholeFile(Path, &data, &size))) return NULL;
    PSURFACE s = ImgDecodeBitmapScaled(data, size, W, H);
    ExFreePool(data);
    if (!s) return NULL;
    PAPXIMAGE img = ExAllocatePoolZero(NonPagedPool, sizeof(APXIMAGE), 'gmIA');
    if (!img) return NULL;
    img->Width = W; img->Height = H;
    img->Bits = s->Bits;                                 /* the surface (Stride == Width) keeps the pixels */
    for (LONG i = 0; i < W * H; i++) img->Bits[i] |= 0xFF000000;
    return img;
}
