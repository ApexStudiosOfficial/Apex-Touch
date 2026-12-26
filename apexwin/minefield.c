/*
 * minefield.c - Minefield Adventure, an Apex Store game for ApexOS Touch (2013's flat Metro look;
 * ApexOS's own)
 *
 * Two games in one. Classic: clear the field without setting off a mine (left click opens a square,
 * right click flags it; Beginner, Intermediate or Expert). Adventure: lead the explorer across a
 * field with the arrow keys from the camp on the left to the exit on the right. Every square the
 * explorer steps on opens, numbers and all; flag the ones you think are mines. Gems are worth
 * picking up; three lives; each level has more mines.
 */
#include "shell.h"

SHWINDOW MinefieldWindow;

#define MAXW 30
#define MAXH 16
static UCHAR Mine[MAXH][MAXW], Open[MAXH][MAXW], Flag[MAXH][MAXW], Gem[MAXH][MAXW];
static int W = 9, H = 9, Mines = 10, Mode, Diff;          /* Mode: 0 menu, 1 classic, 2 adventure */
static BOOLEAN Started, Lost, Won;
static int Px, Py, Lives, Gems, Level = 1, ExitY;
static ULONGLONG StartAt, EndAt, BoomAt;
static ULONG Best[3];
enum { ID_CELL = 1000, ID_CLASSIC = EL_FIRST, ID_ADVENTURE, ID_DIFF = 20, ID_AGAIN = 30, ID_MENU };

#define BG    (RGB(22, 96, 46) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)
#define SOFT  (RGB(190, 225, 200) | 0xFF000000)

static int Count(int x, int y) { int n = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int a = x + dx, b = y + dy; if (a >= 0 && a < W && b >= 0 && b < H && Mine[b][a]) n++; } return n; }

static VOID Lay(int SafeX, int SafeY, int SafeR)
{
    memset(Mine, 0, sizeof(Mine)); memset(Gem, 0, sizeof(Gem));
    ULONG seed = (ULONG)ShTicks() * 2654435761u;
    for (int n = 0; n < Mines;) {
        int x = (int)(StoreRand(&seed) % (ULONG)W), y = (int)(StoreRand(&seed) % (ULONG)H);
        if (Mine[y][x] || (x >= SafeX - SafeR && x <= SafeX + SafeR && y >= SafeY - SafeR && y <= SafeY + SafeR)) continue;
        if (Mode == 2 && (x == W - 1 && y == ExitY)) continue;
        Mine[y][x] = 1; n++;
    }
    if (Mode == 2) for (int n = 0; n < 6; n++) { int x = 3 + (int)(StoreRand(&seed) % (ULONG)(W - 5)), y = (int)(StoreRand(&seed) % (ULONG)H); if (!Mine[y][x]) Gem[y][x] = 1; }
}

static VOID Reveal(int x, int y)
{
    if (x < 0 || x >= W || y < 0 || y >= H || Open[y][x] || Flag[y][x]) return;
    Open[y][x] = 1;
    if (Mine[y][x]) return;
    if (!Count(x, y) && Mode == 1) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) Reveal(x + dx, y + dy);
}
static BOOLEAN AllClear(VOID) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (!Mine[y][x] && !Open[y][x]) return FALSE; return TRUE; }

static VOID NewClassic(int D)
{
    static const int dims[3][3] = { { 9, 9, 10 }, { 16, 16, 40 }, { 30, 16, 99 } };
    Mode = 1; Diff = D; W = dims[D][0]; H = dims[D][1]; Mines = dims[D][2];
    memset(Open, 0, sizeof(Open)); memset(Flag, 0, sizeof(Flag)); memset(Mine, 0, sizeof(Mine));
    Started = Lost = Won = FALSE;
}
static VOID NewAdventure(int L)
{
    Mode = 2; Level = L; W = 20; H = 12; Mines = 22 + L * 6;
    if (L == 1) { Lives = 3; Gems = 0; }
    memset(Open, 0, sizeof(Open)); memset(Flag, 0, sizeof(Flag));
    ULONG seed = (ULONG)ShTicks();
    ExitY = (int)(StoreRand(&seed) % (ULONG)H);
    Px = 0; Py = H / 2;
    Lay(0, Py, 1);
    for (int dy = -1; dy <= 1; dy++) for (int dx = 0; dx <= 1; dx++) if (Py + dy >= 0 && Py + dy < H) Open[Py + dy][dx] = 1;   /* the camp */
    Lost = Won = FALSE; Started = TRUE;
    StartAt = ShTicks();
}

/* ------------------------------------------------------------ painting */
static LONG Cell(RECT c) { return MIN(48L, MIN((c.right - c.left - 260) / W, (c.bottom - c.top - 180) / H)); }
static RECT CellRect(RECT c, int x, int y) { LONG s = Cell(c); LONG ox = c.left + 116, oy = c.top + 130; return MakeRect(ox + x * s, oy + y * s, s - 2, s - 2); }

static VOID MineGlyph(PSURFACE s, RECT r)
{
    LONG cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, rr = (r.right - r.left) / 4;
    GdiRoundRect(s, MakeRect(cx - rr, cy - rr, 2 * rr, 2 * rr), rr, RGB(30, 30, 30), RGB(0, 0, 0));
    GdiLine(s, cx - rr - 3, cy, cx + rr + 3, cy, RGB(0, 0, 0)); GdiLine(s, cx, cy - rr - 3, cx, cy + rr + 3, RGB(0, 0, 0));
    GdiRoundRect(s, MakeRect(cx - rr / 2, cy - rr / 2, rr / 2, rr / 2), rr / 4, WHITE, WHITE);
}
static VOID FlagGlyph(PSURFACE s, RECT r)
{
    LONG cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, k = (r.right - r.left) / 5;
    GdiFillRect(s, MakeRect(cx - 1, cy - 2 * k, 2, 4 * k), RGB(40, 40, 40) | 0xFF000000);
    for (LONG i = 0; i < k * 2; i++) GdiFillRect(s, MakeRect(cx + 1, cy - 2 * k + i / 2, k * 2 - i, 1), RGB(230, 40, 40) | 0xFF000000);
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    GdiFillRect(s, c, BG);
    FontDraw(s, MetroFont(42), c.left + 116, c.top + 80, "Minefield Adventure", WHITE);
    CHAR t[96];
    if (Mode == 0) {
        RECT a = MakeRect(c.left + 116, c.top + 150, 310, 310), b = MakeRect(c.left + 446, c.top + 150, 310, 310);
        GdiFillRect(s, a, w->Hot == ID_CLASSIC || (w->Hot >= ID_DIFF && w->Hot < ID_DIFF + 3) ? RGB(40, 140, 70) | 0xFF000000 : RGB(30, 120, 60) | 0xFF000000);
        GdiFillRect(s, b, w->Hot == ID_ADVENTURE ? RGB(230, 150, 20) | 0xFF000000 : RGB(200, 120, 10) | 0xFF000000);
        FontDraw(s, MetroFont(30), a.left + 20, a.top + 50, "Classic", WHITE);
        FontDraw(s, Apxw.FontUi, a.left + 22, a.top + 76, "Clear the field.", SOFT);
        static PCSTR const dn[3] = { "Beginner  9 x 9", "Intermediate  16 x 16", "Expert  30 x 16" };
        for (int d = 0; d < 3; d++) {
            RECT r = MakeRect(a.left + 16, a.top + 110 + d * 60, 278, 52);
            GdiFillRect(s, r, w->Hot == ID_DIFF + d ? ARGB(90, 255, 255, 255) : ARGB(40, 255, 255, 255));
            FontDraw(s, Apxw.FontUiBold, r.left + 12, r.top + 22, dn[d], WHITE);
            if (Best[d]) { _snprintf(t, sizeof(t), "Best: %lu seconds", Best[d]); FontDraw(s, Apxw.FontSmall, r.left + 12, r.top + 42, t, SOFT); }
        }
        FontDraw(s, MetroFont(30), b.left + 20, b.top + 50, "Adventure", WHITE);
        ShDrawWrapped(s, Apxw.FontUi, b.left + 22, b.top + 80, 270, "Walk the explorer across the minefield with the arrow keys. Each step opens a square. Flag the mines with a right-click, pick up the gems, and reach the exit.", WHITE, 7);
        for (int y = 0; y < 3; y++) for (int x = 0; x < 5; x++) GdiFillRect(s, MakeRect(b.left + 30 + x * 50, b.top + 210 + y * 30, 46, 26), (x + y) % 3 ? ARGB(60, 255, 255, 255) : ARGB(130, 255, 255, 255));
        return;
    }
    /* the field */
    LONG sz = Cell(c);
    PAPXFONT nf = MetroBold(MAX(12L, sz * 6 / 10));
    static const ULONG nc[9] = { 0, RGB(30, 110, 230), RGB(20, 140, 40), RGB(220, 40, 40), RGB(110, 40, 170), RGB(160, 50, 20), RGB(0, 140, 140), RGB(40, 40, 40), RGB(120, 120, 120) };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        RECT r = CellRect(c, x, y);
        BOOLEAN show = Open[y][x] || ((Lost || Won) && Mine[y][x]);
        if (!show) {
            BOOLEAN hot = w->Hot == ID_CELL + y * MAXW + x && Mode == 1;
            GdiFillRect(s, r, hot ? RGB(130, 210, 150) | 0xFF000000 : RGB(96, 180, 120) | 0xFF000000);
            if (Flag[y][x]) FlagGlyph(s, r);
            continue;
        }
        GdiFillRect(s, r, Mine[y][x] ? (Open[y][x] ? RGB(230, 60, 60) | 0xFF000000 : RGB(200, 210, 200) | 0xFF000000) : RGB(232, 240, 232) | 0xFF000000);
        if (Mine[y][x]) MineGlyph(s, r);
        else {
            int n = Count(x, y);
            if (n) { CHAR d[2] = { (CHAR)('0' + n), 0 }; FontDraw(s, nf, r.left + (r.right - r.left - FontMeasure(nf, d)) / 2, r.top + sz * 7 / 10, d, nc[n] | 0xFF000000); }
            if (Gem[y][x]) { LONG gx = (r.left + r.right) / 2, gy = (r.top + r.bottom) / 2, g = sz / 4; for (LONG k = -g; k <= g; k++) GdiFillRect(s, MakeRect(gx - (g - (k < 0 ? -k : k)), gy + k, 2 * (g - (k < 0 ? -k : k)) + 1, 1), RGB(60, 160, 255) | 0xFF000000); }
        }
    }
    if (Mode == 2) {
        RECT ex = CellRect(c, W - 1, ExitY);                                /* the exit */
        GdiRoundFrame(s, InflateRectR(ex, 1), 0, RGB(255, 210, 40) | 0xFF000000); GdiRoundFrame(s, ex, 0, RGB(255, 210, 40) | 0xFF000000);
        if (!Open[ExitY][W - 1]) FontDraw(s, Apxw.FontUiBold, ex.left + 4, ex.top + sz / 2 + 5, "EXIT", RGB(255, 210, 40) | 0xFF000000);
        RECT pr = CellRect(c, Px, Py);                                     /* the explorer */
        LONG cx = (pr.left + pr.right) / 2, cy = (pr.top + pr.bottom) / 2, k = sz / 6;
        if (!(Lost && (ShTicks() / 200) % 2)) {
            GdiRoundRect(s, MakeRect(cx - k, cy - 3 * k, 2 * k, 2 * k), k, RGB(240, 190, 140) | 0xFF000000, RGB(230, 170, 120) | 0xFF000000);
            GdiFillRect(s, MakeRect(cx - 2 * k, cy - 3 * k - k / 2, 4 * k, k), RGB(150, 100, 40) | 0xFF000000);        /* the hat */
            GdiRoundRect(s, MakeRect(cx - k - k / 2, cy - k, 3 * k, 3 * k), k, RGB(200, 140, 60) | 0xFF000000, RGB(160, 110, 40) | 0xFF000000);
        }
        if (ShTicks() - BoomAt < 600) GdiSoftGlow(s, cx, cy, sz, ARGB(160, 255, 120, 40));
    }
    /* the side panel */
    RECT last = CellRect(c, W - 1, 0);
    LONG px = last.right + 40, py = c.top + 150;
    if (Mode == 1) {
        int flags = 0;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) flags += Flag[y][x];
        _snprintf(t, sizeof(t), "%d", Mines - flags);
        FontDraw(s, MetroFont(40), px, py + 40, t, WHITE); FontDraw(s, Apxw.FontUi, px, py + 62, "mines left", SOFT);
        ULONG sec = Started ? (ULONG)(((Won || Lost) ? EndAt : ShTicks()) - StartAt) / 1000 : 0;
        _snprintf(t, sizeof(t), "%lu", sec);
        FontDraw(s, MetroFont(40), px, py + 130, t, WHITE); FontDraw(s, Apxw.FontUi, px, py + 152, "seconds", SOFT);
    } else {
        _snprintf(t, sizeof(t), "Level %d", Level);
        FontDraw(s, MetroFont(30), px, py + 30, t, WHITE);
        for (int k = 0; k < 3; k++) GdiRoundRect(s, MakeRect(px + k * 26, py + 50, 20, 20), 10, k < Lives ? RGB(230, 60, 60) | 0xFF000000 : ARGB(60, 255, 255, 255), k < Lives ? RGB(200, 30, 30) | 0xFF000000 : ARGB(60, 255, 255, 255));
        _snprintf(t, sizeof(t), "Gems: %d", Gems);
        FontDraw(s, Apxw.FontUiBold, px, py + 100, t, WHITE);
        FontDraw(s, Apxw.FontSmall, px, py + 130, "Arrows: walk", SOFT);
        FontDraw(s, Apxw.FontSmall, px, py + 148, "Right-click: flag", SOFT);
    }
    if (Won || Lost) {
        FontDraw(s, MetroFont(28), px, py + 230, Won ? (Mode == 2 ? "You made it!" : "Field cleared!") : (Mode == 2 ? "Out of lives" : "Boom!"), Won ? RGB(255, 210, 40) | 0xFF000000 : RGB(255, 140, 120) | 0xFF000000);
        RECT a = MakeRect(px, py + 260, 180, 46), m = MakeRect(px, py + 316, 180, 46);
        GdiFillRect(s, a, w->Hot == ID_AGAIN ? ARGB(120, 255, 255, 255) : ARGB(50, 255, 255, 255));
        FontDraw(s, Apxw.FontUiBold, a.left + 16, a.top + 29, Mode == 2 && Won ? "Next level" : "Play again", WHITE);
        GdiFillRect(s, m, w->Hot == ID_MENU ? ARGB(120, 255, 255, 255) : ARGB(50, 255, 255, 255));
        FontDraw(s, Apxw.FontUiBold, m.left + 16, m.top + 29, "Main menu", WHITE);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (Mode == 0) {
        RECT a = MakeRect(c.left + 116, c.top + 150, 310, 310), b = MakeRect(c.left + 446, c.top + 150, 310, 310);
        for (int d = 0; d < 3; d++) { RECT r = MakeRect(a.left + 16, a.top + 110 + d * 60, 278, 52); if (PtInRect(&r, x, y)) return ID_DIFF + d; }
        if (PtInRect(&b, x, y)) return ID_ADVENTURE;
        return 0;
    }
    if (Won || Lost) {
        RECT last = CellRect(c, W - 1, 0);
        LONG px = last.right + 40, py = c.top + 150;
        RECT a = MakeRect(px, py + 260, 180, 46), m = MakeRect(px, py + 316, 180, 46);
        if (PtInRect(&a, x, y)) return ID_AGAIN;
        if (PtInRect(&m, x, y)) return ID_MENU;
    }
    for (int yy = 0; yy < H; yy++) for (int xx = 0; xx < W; xx++) { RECT r = CellRect(c, xx, yy); if (PtInRect(&r, x, y)) return ID_CELL + yy * MAXW + xx; }
    return 0;
}

static VOID EndGame(BOOLEAN Win)
{
    if (Win) Won = TRUE; else Lost = TRUE;
    EndAt = ShTicks();
    if (Win && Mode == 1) { ULONG sec = (ULONG)(EndAt - StartAt) / 1000; if (!Best[Diff] || sec < Best[Diff]) Best[Diff] = sec; }
    ShPlaySound(Win ? SND_DING : SND_CRITICAL);
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id >= ID_DIFF && id < ID_DIFF + 3) NewClassic(id - ID_DIFF);
    else if (id == ID_ADVENTURE) NewAdventure(1);
    else if (id == ID_MENU) Mode = 0;
    else if (id == ID_AGAIN) { if (Mode == 1) NewClassic(Diff); else NewAdventure(Won ? Level + 1 : 1); }
    else if (id >= ID_CELL && Mode == 1 && !Won && !Lost) {
        int cx = (id - ID_CELL) % MAXW, cy = (id - ID_CELL) / MAXW;
        if (!Started) { Lay(cx, cy, 1); Started = TRUE; StartAt = ShTicks(); }
        if (!Flag[cy][cx]) {
            Reveal(cx, cy);
            if (Mine[cy][cx]) EndGame(FALSE); else if (AllClear()) EndGame(TRUE);
        }
    }
    ShInvalidateWindow(w);
}

/* the right button: a flag */
static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y);
    if (id >= ID_CELL && Mode && !Won && !Lost) { int cx = (id - ID_CELL) % MAXW, cy = (id - ID_CELL) / MAXW; if (!Open[cy][cx]) Flag[cy][cx] = !Flag[cy][cx]; }
    ShInvalidateWindow(w);
}

static VOID Walk(int dx, int dy)
{
    int nx = Px + dx, ny = Py + dy;
    if (nx < 0 || nx >= W || ny < 0 || ny >= H || Won || Lost) return;
    if (Flag[ny][nx]) return;                       /* it won't step on a flag */
    Px = nx; Py = ny;
    if (!Open[ny][nx]) {
        Open[ny][nx] = 1;
        if (Mine[ny][nx]) { Lives--; BoomAt = ShTicks(); ShPlaySound(SND_EXCLAIM); Px -= dx; Py -= dy; if (Lives <= 0) EndGame(FALSE); return; }
    }
    if (Gem[ny][nx]) { Gem[ny][nx] = 0; Gems++; ShPlaySound(SND_NAVIGATE); }
    if (nx == W - 1 && ny == ExitY) EndGame(TRUE);
}

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (Mode) Mode = 0; else { MetroClose(w); return; } }
    if (Mode == 2 && k->E0) {
        if (k->Code == 0x48) Walk(0, -1); else if (k->Code == 0x50) Walk(0, 1); else if (k->Code == 0x4B) Walk(-1, 0); else if (k->Code == 0x4D) Walk(1, 0);
    }
    if (Mode == 2 && !k->E0 && k->Code == 0x21) {   /* F: flag the square ahead (the one to the right) */
        if (Px + 1 < W && !Open[Py][Px + 1]) Flag[Py][Px + 1] = !Flag[Py][Px + 1];
    }
    ShInvalidateWindow(w);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (!w->Open || w->Minimized || !Mode) return;
    static ULONG lastSec;
    ULONG sec = (ULONG)(ShTicks() / 1000);
    if (sec != lastSec && Started && !Won && !Lost) { lastSec = sec; ShInvalidateWindow(w); }
    if (ShTicks() - BoomAt < 700 || (Lost && Mode == 2)) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { Mode = 0; MetroOpened(w); }

VOID MinefieldInitialize(VOID)
{
    SHWINDOW *w = &MinefieldWindow;
    MetroInitWindow(w, "Minefield Adventure", StoreIcons.Minefield16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
