/*
 * store.c - ApexOS Touch: the Apex Store, in the manner of Windows 8's and 8.1's store (its own drawing, ApexOS's own
 * names)
 *
 * The page is one long panorama on the Store's green: "Store" in big light letters at the top left, then groups side
 * by side - Spotlight (a big tile and its neighbours), Apps, Games - each a header with its chevron and a block of
 * tiles, the app's icon on its colour with its name and stars on a strip along the bottom. The wheel scrolls it
 * sideways, as Windows 8's did. A group's header opens all of it; a tile opens the app's page: its name, its stars,
 * "Free", a big Install button (Open when it's on the PC), and Overview and Details. Pages come in from the right,
 * group after group, the way Windows 8's apps did. "Install" runs the product's Setup from its disc (Apex Office,
 * Games, Plus, Live) when the disc is in, or says which disc to put in; the apps that come with ApexOS Touch open.
 *
 * It runs full screen, as Windows 8's apps did, like the Start screen: no title bar, no frame, no taskbar. The Windows
 * key puts it away to the Start screen (its tile brings it back); Esc on the front page, or Alt+F4, closes it.
 */
#define STORE_GET "Install"
#include "shell.h"

SHWINDOW StoreWindow;

/* Kind: 0 a disc's (Setup from that disc), 1 built in (opens straight away), 2 the Store's own (it comes with
   the system, in \SystemRoot\EXTRAS, and installs from here), 3 one of the Store's apps and games (storeapps.c):
   Install puts it on Start and in All apps */
typedef struct { PCSTR Name, Maker, About, Volume, Run, Product, Iso, Category; UCHAR Kind, Game, Stars; ULONG Color; } SAPP;
static const SAPP Apps[] = {
    { "Apex Office 2012", "Apex Studios", "Write, Sheets, Show, Publish, Notebook, Base, Mail and more - the whole Office suite, in Office 2013's flat, white look: CAPITAL tabs, the FILE tab in each program's colour. It comes with ApexOS Touch: get it here.", NULL, "write.exe", "Apex Office", NULL, "Productivity", 2, 0, 5, RGB(210, 71, 38) },
    { "Rope Drop", "Pocket Pine Games", "Cut the ropes to swing the sweet into Nibbo's mouth. Gather the stars, dodge the spikes, pop the bubbles: eight levels of physics puzzles.", NULL, "ropedrop.exe", NULL, NULL, "Puzzle & trivia", 3, 1, 5, RGB(27, 161, 226) },
    { "Apex Weather", "ApexSoft", "Today's weather over a picture of the sky, the next ten days, the hours ahead and each month's averages, for eight places. Its live tile shows the temperature.", NULL, "weather.exe", NULL, NULL, "Weather", 3, 0, 4, RGB(38, 114, 236) },
    { "Word Grid", "Letterbox Studio", "Find as many words as you can in a 4 by 4 grid of letters before two minutes run out. Drag across the tiles or type.", NULL, "wordgrid.exe", NULL, NULL, "Word", 3, 1, 5, RGB(0, 171, 169) },
    { "Apex News", "ApexSoft", "The day's stories, by section: top stories, technology, sports, science, arts and business. Its live tile turns through the headlines.", NULL, "news.exe", NULL, NULL, "News & weather", 3, 0, 4, RGB(165, 0, 38) },
    { "Apex Reader", "ApexSoft", "Read text files, RTF documents and PDFs page by page, side by side. Find, zoom, and one or two pages at a time.", NULL, "reader.exe", NULL, NULL, "Books & reference", 3, 0, 4, RGB(127, 0, 85) },
    { "Apex Music Hub", "ApexSoft", "Your music, dark and full screen: what's playing, your albums, artists and songs. Plays MP3 and WAV files.", NULL, "musichub.exe", NULL, NULL, "Music & video", 3, 0, 4, RGB(235, 90, 0) },
    { "Apex Recipes", "ApexSoft", "Recipes for breakfast, dinner and baking, with a cooking mode in giant letters you can read from across the kitchen.", NULL, "recipes.exe", NULL, NULL, "Food & dining", 3, 0, 5, RGB(96, 169, 23) },
    { "Minefield Adventure", "Northwind Play", "Classic minesweeping in three sizes, plus Adventure: walk the explorer across the field, picking up gems, to the exit.", NULL, "minefield.exe", NULL, NULL, "Puzzle & trivia", 3, 1, 4, RGB(22, 96, 46) },
    { "Tile Match Saga", "Bright Gem Games", "Swap tiles to make rows of three. Twelve levels along a winding map, each with a score to beat in so many moves.", NULL, "tilematch.exe", NULL, NULL, "Puzzle & trivia", 3, 1, 4, RGB(162, 0, 255) },
    { "Sky Dash", "Afterburn Arcade", "Hold to fly, let go to fall: steer the jetpack pilot past zappers and missiles and grab the coins. How far can you get?", NULL, "skydash.exe", NULL, NULL, "Action & adventure", 3, 1, 5, RGB(240, 150, 9) },
    { "Apex Games", "Apex Studios", "ClassiCube, RetroArch, UZDoom and more games, on their own disc.", "APEX_GAMES", "classicube.exe", "ClassiCube", "ApexGames", "Action & adventure", 0, 1, 5, RGB(16, 124, 16) },
    { "Apex Plus", "Apex Studios", "Theme Creator, Media Center extras and the Plus games: FreeCell, Hearts, Reversi and more.", "APEX_PLUS", "themecreator.exe", "Apex Plus", "ApexPlus", "Personalization", 0, 0, 4, RGB(0, 120, 215) },
    { "Apex Live", "Apex Studios", "Chat, Family Safety, Film Editor, Writer and Sam, your assistant.", "APEX_LIVE", "sam.exe", "Apex Live", "ApexLive", "Social", 0, 0, 4, RGB(0, 153, 188) },
    { "Apex Thundershock", "ApexSoft", "Browse the web: tabs, favorites and a fast, clean start page.", NULL, "iexplore.exe", NULL, NULL, "Productivity", 1, 0, 4, RGB(0, 99, 177) },
    { "Apex Mail", "ApexSoft", "Read and write e-mail.", NULL, "apexmail.exe", NULL, NULL, "Productivity", 1, 0, 4, RGB(0, 114, 198) },
    { "Apex Calendar", "ApexSoft", "Your appointments by day and by month.", NULL, "wincal.exe", NULL, NULL, "Productivity", 1, 0, 4, RGB(116, 77, 169) },
    { "Apex Photo Gallery", "ApexSoft", "View, rate, tag and show your pictures.", NULL, "photogallery.exe", NULL, NULL, "Photo & video", 1, 0, 4, RGB(0, 130, 153) },
    { "Media Player", "ApexSoft", "Play your music and videos.", NULL, "wmplayer.exe", NULL, NULL, "Music", 1, 0, 4, RGB(234, 94, 0) },
    { "Apex Media Center", "ApexSoft", "Your pictures, music and videos on the big screen.", NULL, "ehshell.exe", NULL, NULL, "Entertainment", 1, 0, 4, RGB(40, 120, 60) },
    { "Apex Movie Maker", "ApexSoft", "Make a movie of your pictures and publish it.", NULL, "moviemk.exe", NULL, NULL, "Photo & video", 1, 0, 4, RGB(170, 28, 66) },
    { "Apex Paint", "ApexSoft", "Draw and edit pictures.", NULL, "mspaint.exe", NULL, NULL, "Productivity", 1, 0, 4, RGB(214, 118, 36) },
    { "Snipping Tool", "ApexSoft", "Snip any part of the screen, mark it up and save it.", NULL, "snippingtool.exe", NULL, NULL, "Utilities", 1, 0, 4, RGB(200, 30, 80) },
    { "Sound Recorder", "ApexSoft", "Record sounds from a microphone.", NULL, "soundrecorder.exe", NULL, NULL, "Utilities", 1, 0, 3, RGB(90, 90, 100) },
    { "Notepad", "ApexSoft", "Write and edit text files.", NULL, "notepad.exe", NULL, NULL, "Utilities", 1, 0, 4, RGB(50, 110, 160) },
    { "Solitaire", "ApexSoft", "Klondike: build each suit from Ace to King.", NULL, "sol.exe", NULL, NULL, "Card & board", 1, 1, 5, RGB(16, 110, 40) },
    { "Spider Solitaire", "ApexSoft", "Build runs from king to ace with two decks.", NULL, "spider.exe", NULL, NULL, "Card & board", 1, 1, 4, RGB(20, 90, 60) },
    { "FreeCell", "ApexSoft", "Move every card home, with four free cells to help.", NULL, "freecell.exe", NULL, NULL, "Card & board", 1, 1, 4, RGB(30, 100, 140) },
    { "Minesweeper", "ApexSoft", "Clear the field without hitting a mine.", NULL, "winmine.exe", NULL, NULL, "Puzzle & trivia", 1, 1, 4, RGB(80, 84, 96) },
    { "Mahjong", "ApexSoft", "Take the tiles off in matching pairs.", NULL, "mahjong.exe", NULL, NULL, "Puzzle & trivia", 1, 1, 4, RGB(150, 60, 30) },
    { "Chess Titans", "ApexSoft", "Play chess against the computer.", NULL, "chess.exe", NULL, NULL, "Card & board", 1, 1, 4, RGB(100, 70, 40) },
    { "3D Pinball", "ApexSoft", "Space Cadet, on the table.", NULL, "pinball.exe", NULL, NULL, "Action & adventure", 1, 1, 5, RGB(40, 30, 120) },
    { "Hearts", "ApexSoft", "Don't take the hearts or the queen of spades.", NULL, "mshearts.exe", NULL, NULL, "Card & board", 1, 1, 4, RGB(180, 30, 50) },
    { "InkBall", "ApexSoft", "Draw ink to steer each ball into the hole of its colour.", NULL, "inkball.exe", NULL, NULL, "Puzzle & trivia", 1, 1, 4, RGB(60, 60, 140) },
    { "Purble Pairs", "ApexSoft", "Turn the tiles over two at a time and find the pairs.", NULL, "purbleplace.exe", NULL, NULL, "Kids & family", 1, 1, 4, RGB(140, 60, 160) },
    { "Hold 'em", "ApexSoft", "Texas Hold 'em poker against three computer players.", NULL, "holdem.exe", NULL, NULL, "Card & board", 1, 1, 4, RGB(10, 100, 70) },
};
#define NAPPS ((int)ARRAYSIZE(Apps))

static BOOLEAN Installed(int i) { return Apps[i].Kind == 1 || (Apps[i].Kind == 3 && StoreAppInstalled(Apps[i].Run)) || (Apps[i].Product && ShProductInstalled(Apps[i].Product)); }
static int Installing = -1;                         /* the Store's app being installed (its progress bar), and since when */
static ULONGLONG InstallAt;
#define INSTALL_MS 1800
static PAPXIMAGE AppImage(int i)
{
    if (Apps[i].Kind == 3) for (ULONG k = 0; k < ShProgramCount; k++) if (!_stricmp(ShPrograms[k].Exe, Apps[i].Run) && ShPrograms[k].Icon) return *ShPrograms[k].Icon;
    if (Apps[i].Kind == 1) { const SH_PROGRAM *p = ShFindProgram(Apps[i].Run); if (p && p->Icon && *p->Icon) return *p->Icon; }
    if (Apps[i].Kind == 2) { const SH_PROGRAM *p = ShFindProgram("write.exe"); if (p && p->Icon && *p->Icon && Installed(i)) return *p->Icon; return ShIcons.Doc; }
    switch (i) { case 0: return ShIcons.Doc; case 1: return ShIcons.Cards; case 2: return ShIcons.Themes; default: return ShIcons.Users; }
}
static WCHAR DiscWith(PCSTR Volume)         /* the CD drive holding that disc, or 0 */
{
    for (WCHAR l = 'D'; l <= 'Z'; l++) {
        if (IoQueryDriveKind((CHAR)l) != DRIVE_KIND_CDROM) continue;
        WCHAR root[] = L"X:\\";
        root[0] = l;
        HANDLE h;
        if (!NT_SUCCESS(ZwOpenFile(&h, root, FILE_DIRECTORY_FILE))) continue;
        FILE_FS_VOLUME_INFORMATION vi;
        CHAR lab[40] = "";
        if (NT_SUCCESS(ZwQueryVolumeInformationFile(h, &vi, sizeof(vi), FileFsVolumeInformation))) ShUtf16ToUtf8(lab, sizeof(lab), vi.VolumeLabel, vi.VolumeLabelLength / 2);
        ZwClose(h);
        if (!_strnicmp(lab, Volume, strlen(Volume))) return l;
    }
    return 0;
}
static VOID Get(int i)
{
    if (Apps[i].Kind == 1) { ShLaunch(Apps[i].Run); return; }
    if (Apps[i].Kind == 3) {                        /* the Store's apps: a moment's progress, then it's on Start */
        if (Installed(i)) { ShLaunch(Apps[i].Run); return; }
        if (Installing < 0) { Installing = i; InstallAt = ShTicks(); ShWantFrames(); }
        return;
    }
    if (Apps[i].Kind == 2) {                        /* the Store's own copy, which Setup put in \SystemRoot\EXTRAS */
        if (Installed(i)) { if (!ShLaunch(Apps[i].Run)) ShOpenWindow(&AppWizWindow); return; }
        if (!NT_SUCCESS(ShRunProgramFile(L"\\SystemRoot\\EXTRAS\\OFFICE\\SETUP.EXE", L"/auto", TRUE)))
            ShErrorBox(&StoreWindow, "Apex Store", "Apex Office couldn't be installed: its files aren't on this computer. Run Setup from the ApexOS disc to repair it.");
        return;
    }
    if (Installed(i)) { if (!ShLaunch(Apps[i].Run)) ShOpenWindow(&AppWizWindow); return; }
    WCHAR l = DiscWith(Apps[i].Volume);
    if (l) {
        WCHAR p[] = L"X:\\SETUP.EXE";
        p[0] = l;
        ShRunProgramFile(p, NULL, TRUE);
        return;
    }
    CHAR m[240];
    _snprintf(m, sizeof(m), "%s comes on its own disc. Put the %s disc (%s.iso) in the CD drive, then click %s again.",
              Apps[i].Name, Apps[i].Name, Apps[i].Iso, STORE_GET);
    ShErrorBox(&StoreWindow, "Apex Store", m);
}

/* the stars under an app: five, filled up to its rating */
static VOID Stars(PSURFACE s, LONG x, LONG y, int n, ULONG On, ULONG Off)
{
    static const char *const star[11] = {
        ".....#.....", ".....#.....", "....###....", "....###....", "###########", ".#########.",
        "..#######..", "...#####...", "...##.##...", "..##...##..", "..#.....#..",
    };
    for (int k = 0; k < 5; k++)
        for (int r = 0; r < 11; r++)
            for (int q = 0; q < 11; q++) if (star[r][q] == '#') GdiFillRect(s, MakeRect(x + k * 14 + q, y + r, 1, 1), k < n ? On : Off);
}

/* the app's picture: its icon in the middle of a square of its colour */
static VOID AppSquare(PSURFACE s, RECT r, int i, ULONG Back)
{
    GdiFillRect(s, r, Back | 0xFF000000);
    LONG sz = r.right - r.left, ic = sz >= 96 ? 48 : sz >= 48 ? sz * 2 / 3 : 16;
    if (sz >= 72) ic = MIN(sz / 2, 64L);
    PAPXIMAGE im = AppImage(i);
    if (im) GdiDrawImageScaled(s, im, MakeRect(r.left + (sz - ic) / 2, r.top + (r.bottom - r.top - ic) / 2, ic, ic), 255);
}

/* 0..256, quick then settling (Windows' page and panel animations) */
static LONG EaseOut256(ULONGLONG From, LONG Ms)
{
    if (!ShAnimations) return 256;
    LONG t = (LONG)MIN(ShTicks() - From, (ULONGLONG)Ms) * 256 / Ms, u = 256 - t;
    return 256 - u * u / 256 * u / 256;
}

static int Group = -1, Detail = -1, DetailTab;    /* Group: a group's page; -1 the panorama */
static LONG ScrollX, ContentW;
static ULONGLONG PageAt;
static BOOLEAN Full;                                /* showing full screen */
#define PAGE_MS 500

#define GREEN RGB(0, 138, 0)
#define DEEP RGB(0, 100, 0)
#define LEFT 116                                    /* Windows 8's left margin */
#define T 150                                       /* a square tile */
#define G 10                                        /* the gap between tiles */

enum { ID_BACK = EL_FIRST, ID_GET, ID_UNINSTALL, ID_DTAB = 20, ID_GROUP = 30, ID_TILE = 100 };
static struct { RECT R; int Id; } Hits[96];
static int HitN;
static VOID Hit(RECT r, int id) { if (HitN < (int)ARRAYSIZE(Hits)) { Hits[HitN].R = r; Hits[HitN].Id = id; HitN++; } }

#define NGROUPS 5
static PCSTR const GroupNames[NGROUPS] = { "Spotlight", "Top free apps", "Top free games", "Apex discs", "Included with ApexOS" };
static const int Spot[4] = { 1, 0, 2, 3 };          /* Spotlight: Rope Drop big, Apex Office wide, Apex Weather and Word Grid */
static BOOLEAN InGroup(int g, int i)
{
    switch (g) {
    case 0: return i == Spot[0] || i == Spot[1] || i == Spot[2] || i == Spot[3];
    case 1: return (Apps[i].Kind == 3 || Apps[i].Kind == 2) && !Apps[i].Game;
    case 2: return Apps[i].Kind == 3 && Apps[i].Game;
    case 3: return Apps[i].Kind == 0;
    default: return Apps[i].Kind == 1;
    }
}

/* the entrance: each group comes in from the right a little after the one before it */
static LONG Enter(int k) { if (!ShAnimations) return 0; ULONGLONG t = ShTicks() - PageAt; LONG d = (LONG)k * 60; if ((LONG)MIN(t, (ULONGLONG)100000) < d) return 140; return (256 - EaseOut256(PageAt + d, PAGE_MS - 100)) * 140 / 256; }

static VOID Chevron(PSURFACE s, LONG x, LONG y, ULONG c)
{
    for (LONG k = 0; k < 6; k++) { GdiFillRect(s, MakeRect(x + k, y + k, 2, 2), c); GdiFillRect(s, MakeRect(x + k, y + 11 - k, 2, 2), c); }
}

/* a tile: the icon on the app's colour, its name and stars along the bottom */
static VOID Tile(PSHWINDOW w, PSURFACE s, RECT r, int i)
{
    AppSquare(s, MakeRect(r.left, r.top, r.right - r.left, r.bottom - r.top - 0), i, Apps[i].Color);
    if (r.right - r.left > T + G) {                 /* the big ones: the icon larger, to the left */
        GdiFillRect(s, r, Apps[i].Color | 0xFF000000);
        RECT keep = s->Clip, gc;
        if (IntersectRect(&gc, &keep, &r)) { GdiSetClip(s, &gc); GdiSoftGlow(s, r.right - 60, r.top + 60, 120, ARGB(70, 255, 255, 255)); GdiSetClip(s, &keep); }
        PAPXIMAGE im = AppImage(i);
        LONG ic = MIN(96L, r.bottom - r.top - 60);
        if (im) GdiDrawImageScaled(s, im, MakeRect(r.left + 20, r.top + 20, ic, ic), 255);
        if (r.bottom - r.top > T + G) ShDrawWrapped(s, Apxw.FontUi, r.left + 20, r.top + 150, r.right - r.left - 40, Apps[i].About, RGB(255, 255, 255), 4);
    }
    RECT strip = MakeRect(r.left, r.bottom - 40, r.right - r.left, 40);
    GdiFillRect(s, strip, ARGB(130, 0, 0, 0));
    FontDrawFit(s, Apxw.FontUi, strip.left + 8, strip.top + 17, Apps[i].Name, RGB(255, 255, 255), r.right - r.left - 16);
    Stars(s, strip.left + 8, strip.top + 24, Apps[i].Stars, RGB(255, 255, 255), ARGB(110, 255, 255, 255));
    FontDraw(s, Apxw.FontSmall, strip.right - 8 - FontMeasure(Apxw.FontSmall, "Free"), strip.top + 34, "Free", RGB(255, 255, 255));
    if (w->Hot == ID_TILE + i) { GdiRoundFrame(s, r, 0, ARGB(200, 255, 255, 255)); GdiRoundFrame(s, InflateRectR(r, -1), 0, ARGB(200, 255, 255, 255)); GdiRoundFrame(s, InflateRectR(r, -2), 0, ARGB(120, 255, 255, 255)); }
    Hit(r, ID_TILE + i);
}

static VOID Header(PSHWINDOW w, PSURFACE s, LONG x, LONG y, int g)
{
    LONG tw = FontMeasure(ShHeadingFont(), GroupNames[g]);
    RECT r = MakeRect(x - 4, y - 24, tw + 30, 32);
    ULONG c = w->Hot == ID_GROUP + g ? RGB(200, 255, 200) : RGB(255, 255, 255);
    FontDraw(s, ShHeadingFont(), x, y, GroupNames[g], c);
    Chevron(s, x + tw + 10, y - 13, c);
    Hit(r, ID_GROUP + g);
}

static VOID BackButton(PSHWINDOW w, PSURFACE s, RECT c)
{
    RECT b = MakeRect(c.left + 36, c.top + 34, 40, 40);
    BOOLEAN hot = w->Hot == ID_BACK;
    if (hot) GdiRoundRect(s, b, 20, ARGB(60, 255, 255, 255), ARGB(60, 255, 255, 255));
    GdiRoundFrame(s, b, 20, RGB(255, 255, 255)); GdiRoundFrame(s, InflateRectR(b, -1), 19, RGB(255, 255, 255));
    LONG ax = b.left + 12, ay = b.top + 20;
    GdiFillRect(s, MakeRect(ax, ay - 1, 17, 2), RGB(255, 255, 255));
    for (LONG k = 0; k < 7; k++) { GdiFillRect(s, MakeRect(ax + k, ay - 1 - k, 2, 1), RGB(255, 255, 255)); GdiFillRect(s, MakeRect(ax + k, ay + k, 2, 1), RGB(255, 255, 255)); }
    Hit(b, ID_BACK);
}

static VOID PaintDetail(PSHWINDOW w, PSURFACE s, RECT c)
{
    int i = Detail;
    LONG e = Enter(0), x = c.left + LEFT + e, y = c.top + 150;
    /* the left column */
    Stars(s, x, y, Apps[i].Stars, RGB(255, 255, 255), ARGB(110, 255, 255, 255));
    FontDraw(s, Apxw.FontUi, x + 80, y + 10, Apps[i].Stars == 5 ? "(1,208)" : "(436)", RGB(220, 240, 220));
    FontDraw(s, ShHeadingFont(), x, y + 46, "Free", RGB(255, 255, 255));
    RECT g = MakeRect(x, y + 66, 130, 36);
    GdiFillRect(s, g, w->Hot == ID_GET ? RGB(255, 255, 255) : DEEP);
    GdiRoundFrame(s, g, 0, RGB(255, 255, 255)); GdiRoundFrame(s, InflateRectR(g, -1), 0, RGB(255, 255, 255));
    PCSTR t = Installed(i) ? "Open" : Installing == i ? "Installing..." : "Install";
    FontDraw(s, Apxw.FontUi, g.left + (130 - FontMeasure(Apxw.FontUi, t)) / 2, g.top + 23, t, w->Hot == ID_GET ? DEEP : RGB(255, 255, 255));
    Hit(g, ID_GET);
    if (Installing == i) {                          /* Windows 8's dots-and-bar while it installs */
        LONG p = (LONG)MIN(ShTicks() - InstallAt, (ULONGLONG)INSTALL_MS) * 130 / INSTALL_MS;
        GdiFillRect(s, MakeRect(x, y + 108, 130, 4), ARGB(80, 255, 255, 255));
        GdiFillRect(s, MakeRect(x, y + 108, p, 4), RGB(255, 255, 255));
    }
    if (Installed(i)) FontDraw(s, Apxw.FontSmall, x, y + 124, Apps[i].Kind == 1 ? "You have this app." : "You own this. It's installed.", RGB(220, 240, 220));
    if (Installed(i) && Apps[i].Kind == 3) {        /* the Store's apps come off again here */
        RECT u = MakeRect(x + 140, y + 66, 110, 36);
        FontDraw(s, Apxw.FontUi, u.left + 10, u.top + 23, "Uninstall", w->Hot == ID_UNINSTALL ? RGB(255, 255, 255) : RGB(200, 235, 200));
        if (w->Hot == ID_UNINSTALL) GdiFillRect(s, MakeRect(u.left + 10, u.top + 26, FontMeasure(Apxw.FontUi, "Uninstall"), 1), RGB(255, 255, 255));
        Hit(u, ID_UNINSTALL);
    }
    FontDraw(s, Apxw.FontUi, x, y + 160, Apps[i].Category, RGB(255, 255, 255));
    FontDraw(s, Apxw.FontSmall, x, y + 180, Apps[i].Maker, RGB(220, 240, 220));
    AppSquare(s, MakeRect(x, y + 200, 120, 120), i, Apps[i].Color);
    /* the tabs and the page */
    LONG px = x + 290;
    static PCSTR const tabs[2] = { "Overview", "Details" };
    LONG tx = px;
    for (int k = 0; k < 2; k++) {
        LONG tw = FontMeasure(ShHeadingFont(), tabs[k]);
        RECT tr = MakeRect(tx - 4, y - 10, tw + 8, 34);
        FontDraw(s, ShHeadingFont(), tx, y + 14, tabs[k], k == DetailTab ? RGB(255, 255, 255) : w->Hot == ID_DTAB + k ? RGB(220, 240, 220) : RGB(130, 200, 130));
        Hit(tr, ID_DTAB + k);
        tx += tw + 30;
    }
    LONG pw = MAX(240L, c.right - px - 40);
    y += 50;
    if (DetailTab == 0) {
        GdiFillRect(s, MakeRect(px, y, MIN(pw, 420L), 236), ShMix(Apps[i].Color, RGB(0, 0, 0), 60) | 0xFF000000);   /* the screenshot */
        AppSquare(s, MakeRect(px + MIN(pw, 420L) / 2 - 60, y + 58, 120, 120), i, Apps[i].Color);
        FontDraw(s, Apxw.FontUiBold, px, y + 270, "Description", RGB(255, 255, 255));
        ShDrawWrapped(s, Apxw.FontUi, px, y + 292, MIN(pw, 420L), Apps[i].About, RGB(255, 255, 255), 4);
    } else {
        static PCSTR const k[] = { "Published by", "Category", "Installation", "Supported processors", "Languages" };
        PCSTR v[] = { Apps[i].Maker, Apps[i].Category, Apps[i].Kind >= 2 ? "From the Apex Store" : Apps[i].Kind ? "Comes with ApexOS Touch" : "From its own disc", "x86, x64", "English" };
        for (int n = 0; n < 5; n++) {
            FontDraw(s, Apxw.FontUiBold, px, y + 10 + n * 46, k[n], RGB(255, 255, 255));
            FontDraw(s, Apxw.FontUi, px, y + 28 + n * 46, v[n], RGB(220, 240, 220));
        }
    }
}

static VOID PaintPage(PSHWINDOW w, PSURFACE s, RECT c)
{
    GdiFillRect(s, c, GREEN);
    if (Detail >= 0 || Group >= 0) BackButton(w, s, c);
    PCSTR title = Detail >= 0 ? Apps[Detail].Name : Group >= 0 ? GroupNames[Group] : "Store";
    FontDrawFit(s, Apxw.FontDisplay, c.left + LEFT + Enter(0) / 2, c.top + 66, title, RGB(255, 255, 255), c.right - c.left - LEFT - 20);
    if (Detail >= 0) { PaintDetail(w, s, c); return; }

    RECT keep = s->Clip, pc = MakeRect(c.left, c.top + 100, c.right - c.left, c.bottom - c.top - 100), cc;
    if (!IntersectRect(&cc, &keep, &pc)) return;
    GdiSetClip(s, &cc);
    LONG top = c.top + 150, avail = c.bottom - top - 24;
    LONG rows = CLAMP(avail / (T + G), 1L, 3L);
    LONG x = c.left + LEFT - ScrollX;
    if (Group >= 0) {                               /* a group's page: all of it, as a list of tiles */
        int n = 0;
        for (int i = 0; i < NAPPS; i++) {
            if (!InGroup(Group, i)) continue;
            LONG col = n / rows, row = n % rows, e = Enter((int)col);
            RECT r = MakeRect(x + col * (310 + G) + e, top + row * (T + G) - 30, 310, T);
            RECT sq = MakeRect(r.left, r.top, T, T);
            BOOLEAN hot = w->Hot == ID_TILE + i;
            GdiFillRect(s, r, hot ? ARGB(50, 255, 255, 255) : ARGB(24, 0, 0, 0));
            AppSquare(s, sq, i, Apps[i].Color);
            FontDrawFit(s, Apxw.FontUi, r.left + T + 12, r.top + 28, Apps[i].Name, RGB(255, 255, 255), 310 - T - 20);
            Stars(s, r.left + T + 12, r.top + 40, Apps[i].Stars, RGB(255, 255, 255), ARGB(110, 255, 255, 255));
            FontDraw(s, Apxw.FontSmall, r.left + T + 12, r.top + 72, Installed(i) ? "Installed" : "Free", RGB(220, 240, 220));
            ShDrawWrapped(s, Apxw.FontSmall, r.left + T + 12, r.top + 94, 310 - T - 20, Apps[i].About, RGB(220, 240, 220), 3);
            Hit(r, ID_TILE + i);
            n++;
        }
        ContentW = ((n + rows - 1) / rows) * (310 + G) + LEFT + 40;
    } else {                                        /* the panorama */
        for (int g = 0; g < NGROUPS; g++) {
            LONG e = Enter(g), gx = x + e;
            Header(w, s, gx, top - 14, g);
            LONG ty = top + 8;
            if (g == 0) {
                Tile(w, s, MakeRect(gx, ty, 2 * T + G, rows >= 2 ? 2 * T + G : T), Spot[0]);
                LONG cx = gx + 2 * T + 2 * G;
                Tile(w, s, MakeRect(cx, ty, 2 * T + G, T), Spot[1]);
                if (rows >= 2) { Tile(w, s, MakeRect(cx, ty + T + G, T, T), Spot[2]); Tile(w, s, MakeRect(cx + T + G, ty + T + G, T, T), Spot[3]); }
                x += 4 * T + 4 * G + 70;
            } else {
                int n = 0;
                for (int i = 0; i < NAPPS; i++) {
                    if (!InGroup(g, i)) continue;
                    Tile(w, s, MakeRect(gx + (n / rows) * (T + G), ty + (n % rows) * (T + G), T, T), i);
                    n++;
                }
                x += ((n + rows - 1) / rows) * (T + G) + 70;
            }
        }
        ContentW = x + ScrollX - c.left + 40;
    }
    /* the scroll bar along the bottom, Windows 8's thin one */
    LONG vw = c.right - c.left;
    if (ContentW > vw) {
        LONG tw = MAX(40L, vw * vw / ContentW), tx = c.left + (vw - tw) * ScrollX / MAX(1L, ContentW - vw);
        GdiFillRect(s, MakeRect(c.left, c.bottom - 8, vw, 8), ARGB(40, 0, 0, 0));
        GdiFillRect(s, MakeRect(tx, c.bottom - 7, tw, 6), ARGB(150, 255, 255, 255));
    }
    GdiSetClip(s, &keep);
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c) { HitN = 0; PaintPage(w, s, c); }    /* no title bar: the whole screen is the app's */

static VOID Leave(PSHWINDOW w, BOOLEAN Close)
{
    Full = FALSE;
    ShSetFullScreen(w, FALSE);
    if (Close) ShCloseWindow(w); else ShMinimizeWindow(w);
}
/* the Windows key over the Store: it steps aside for the Start screen, as Windows 8's apps did */
VOID StoreLeave(VOID) { if (StoreWindow.Open && Full) Leave(&StoreWindow, FALSE); }

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w); UNREFERENCED_PARAMETER(c);
    for (int k = HitN - 1; k >= 0; k--) if (PtInRect(&Hits[k].R, x, y)) return Hits[k].Id;
    return 0;
}

static VOID Go(int Gr, int D)
{
    if (Gr != Group || D != Detail) PageAt = ShTicks();
    if (D < 0 && Gr != Group) ScrollX = 0;
    Group = Gr; Detail = D; DetailTab = 0;
    if (ShAnimations) ShWantFrames();
}
static int DetailFrom = -1;

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id == ID_BACK) { if (Detail >= 0) Go(Group, -1); else Go(-1, -1); }
    else if (id == ID_GET && Detail >= 0) Get(Detail);
    else if (id == ID_UNINSTALL && Detail >= 0 && Apps[Detail].Kind == 3) StoreAppSetInstalled(Apps[Detail].Run, FALSE);
    else if (id >= ID_DTAB && id < ID_DTAB + 2) DetailTab = id - ID_DTAB;
    else if (id >= ID_GROUP && id < ID_GROUP + NGROUPS) Go(id - ID_GROUP, -1);
    else if (id >= ID_TILE && id < ID_TILE + NAPPS) Go(Group, id - ID_TILE);
    ShInvalidateWindow(w);
}

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (k->Up) return;
    if (k->Alt && k->Code == 0x3E) { Leave(w, TRUE); return; }                     /* Alt+F4 */
    if (k->Code == 0x01 && !k->E0 && Detail < 0 && Group < 0) { Leave(w, TRUE); return; }   /* Esc on the front page */
    if (k->Code == 0x0E || (k->Code == 0x01 && !k->E0) || (k->Alt && k->Code == 0x4B)) { if (Detail >= 0) Go(Group, -1); else if (Group >= 0) Go(-1, -1); }
    else if (k->Code == 0x4D && k->E0) ScrollX += 160;
    else if (k->Code == 0x4B && k->E0) ScrollX -= 160;
    RECT c = ShClientRect(w);
    ScrollX = CLAMP(ScrollX, 0L, MAX(0L, ContentW - (c.right - c.left)));
    ShInvalidateWindow(w);
}

static VOID Wheel(PSHWINDOW w, LONG Delta)
{
    if (Detail >= 0) return;
    RECT c = ShClientRect(w);
    ScrollX = CLAMP(ScrollX - Delta * 120 / 120, 0L, MAX(0L, ContentW - (c.right - c.left)));     /* the wheel scrolls sideways */
    ShInvalidateWindow(w);
}

static VOID Tick(PSHWINDOW w)
{
    if (!w->Open || w->Minimized) return;
    if (!Full) { Full = TRUE; ShSetFullScreen(w, TRUE); PageAt = ShTicks(); }     /* back from the taskbar or the Start screen: full screen again */
    if (Installing >= 0) {
        if (ShTicks() - InstallAt >= INSTALL_MS) { StoreAppSetInstalled(Apps[Installing].Run, TRUE); ShPlaySound(SND_NOTIFY); Installing = -1; }
        ShWantFrames(); ShInvalidateWindow(w);
    }
    if (!ShAnimations) return;
    if (ShTicks() - PageAt < PAGE_MS + 3 * 60 + 40) { ShWantFrames(); ShInvalidateWindow(w); }
}

static VOID Opened(PSHWINDOW w) { UNREFERENCED_PARAMETER(DetailFrom); Group = Detail = -1; ScrollX = 0; PageAt = ShTicks(); Full = TRUE; ShSetFullScreen(w, TRUE); }
static BOOLEAN QueryClose(PSHWINDOW w) { Full = FALSE; ShSetFullScreen(w, FALSE); return TRUE; }

VOID StoreInitialize(VOID)
{
    SHWINDOW *w = &StoreWindow;
    w->Title = "Apex Store";
    w->Icon = ShIcons.Store16 ? ShIcons.Store16 : ShIcons.Setup;
    w->Frameless = TRUE;                            /* full screen, as Windows 8's apps were */
    w->Rect = MakeRect(0, 0, Apxw.Width, Apxw.Height);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->QueryClose = QueryClose;
    w->NoDarkFilter = TRUE;
    ShRegisterWindow(w);
}
