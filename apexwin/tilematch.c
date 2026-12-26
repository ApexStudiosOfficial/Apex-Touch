/*
 * tilematch.c - Tile Match Saga, an Apex Store game for ApexOS Touch: swap neighbouring tiles to
 * make rows of three or more (2013's bright, flat match-3 look; ApexOS's own)
 *
 * The level map winds sideways across the screen; each level wants a score within so many moves,
 * and gives one to three stars. On the board, click a tile then a neighbour (or drag it onto one)
 * to swap them; matches pop, the tiles above fall into the gaps, and new ones drop in. Four in a
 * row clears the whole row; cascades count double.
 */
#include "shell.h"

SHWINDOW TileMatchWindow;

#define N 8
#define KINDS 6
static signed char Board[N][N];                       /* 0..5, -1 empty */
static LONG Fall[N][N];                         /* how far above its place a tile still is, in 1/256 of a cell */
static BOOLEAN Pop[N][N];
static int Sel = -1, Level, MovesLeft, Unlocked = 1, Combo;
static ULONG Score, StarsOf[12];
enum { S_MAP, S_PLAY, S_POP, S_FALL, S_END };
static int State = S_MAP;
static ULONGLONG PhaseAt;
static LONG MapScroll;
static ULONG Seed;
static const struct { ULONG Target; int Moves; } Levels[12] = {
    { 600, 15 }, { 900, 16 }, { 1200, 18 }, { 1500, 18 }, { 1800, 20 }, { 2200, 20 },
    { 2600, 22 }, { 3000, 22 }, { 3400, 24 }, { 3900, 24 }, { 4400, 25 }, { 5000, 26 },
};
enum { ID_CELL = 100, ID_LEVEL = EL_FIRST, ID_MAP = 40, ID_RETRY, ID_NEXT };
static const ULONG Colors[KINDS] = { RGB(229, 20, 0), RGB(255, 196, 13), RGB(0, 171, 169), RGB(96, 169, 23), RGB(27, 161, 226), RGB(240, 150, 9) };

#define BG    (RGB(110, 0, 180) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)
#define SOFT  (RGB(220, 190, 255) | 0xFF000000)

static int Rnd(VOID) { return (int)(StoreRand(&Seed) % KINDS); }

/* marks every run of three or more; returns how many tiles */
static int FindMatches(VOID)
{
    int n = 0;
    memset(Pop, 0, sizeof(Pop));
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        int k = Board[y][x];
        if (k < 0) continue;
        int run = 1; while (x + run < N && Board[y][x + run] == k) run++;
        if (run >= 3) { for (int i = 0; i < run; i++) Pop[y][x + i] = TRUE; if (run >= 4) for (int i = 0; i < N; i++) Pop[y][i] = TRUE; }
        run = 1; while (y + run < N && Board[y + run][x] == k) run++;
        if (run >= 3) for (int i = 0; i < run; i++) Pop[y + i][x] = TRUE;
    }
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) n += Pop[y][x];
    return n;
}
static VOID Fill(VOID)                              /* a board with no matches to start */
{
    do { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) Board[y][x] = (signed char)Rnd(); } while (FindMatches());
    memset(Fall, 0, sizeof(Fall));
}
static VOID StartLevel(int L) { Level = L; Score = 0; MovesLeft = Levels[L].Moves; Sel = -1; Seed = (ULONG)ShTicks() | 1; Fill(); State = S_PLAY; }

static VOID Collapse(VOID)
{
    for (int x = 0; x < N; x++) {
        int write = N - 1;
        for (int y = N - 1; y >= 0; y--) if (Board[y][x] >= 0) {
            if (write != y) { Board[write][x] = Board[y][x]; Board[y][x] = -1; Fall[write][x] = (LONG)(write - y) * 256; }
            write--;
        }
        for (int y = write; y >= 0; y--) { Board[y][x] = (signed char)Rnd(); Fall[y][x] = (LONG)(write + 1) * 256 + 64; }
    }
}
static VOID Resolve(VOID)                           /* after a swap or a fall: more matches? */
{
    int n = FindMatches();
    if (n) { Combo++; Score += (ULONG)n * 20 * (ULONG)Combo; State = S_POP; PhaseAt = ShTicks(); ShPlaySound(SND_NAVIGATE); }
    else {
        Combo = 0;
        if (Score >= Levels[Level].Target || MovesLeft <= 0) {
            State = S_END;
            if (Score >= Levels[Level].Target) {
                ULONG st = Score >= Levels[Level].Target * 2 ? 3 : Score >= Levels[Level].Target * 3 / 2 ? 2 : 1;
                if (st > StarsOf[Level]) StarsOf[Level] = st;
                if (Level + 2 > Unlocked) Unlocked = MIN(Level + 2, 12);
                ShPlaySound(SND_DING);
            }
        } else State = S_PLAY;
    }
}
static VOID Swap(int a, int b)
{
    signed char t = Board[a / N][a % N]; Board[a / N][a % N] = Board[b / N][b % N]; Board[b / N][b % N] = t;
}
static VOID TrySwap(int a, int b)
{
    int ax = a % N, ay = a / N, bx = b % N, by = b / N;
    if ((ax - bx) * (ax - bx) + (ay - by) * (ay - by) != 1) { Sel = b; return; }
    Swap(a, b);
    if (!FindMatches()) { Swap(a, b); Sel = -1; ShPlaySound(SND_EXCLAIM); return; }      /* no match: it swaps back */
    MovesLeft--;
    Sel = -1;
    Combo = 0;
    Resolve();
}

/* ------------------------------------------------------------ painting */
static LONG CellSize(RECT c) { return MIN(64L, (c.bottom - c.top - 180) / N); }
static RECT CellRect(RECT c, int x, int y) { LONG s = CellSize(c); return MakeRect(c.left + 116 + x * s, c.top + 140 + y * s, s, s); }

static VOID Gem(PSURFACE s, RECT r, int k, LONG Scale)
{
    LONG cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, rr = (r.right - r.left) * 36 / 100 * Scale / 256;
    ULONG c = Colors[k] | 0xFF000000;
    switch (k % 3) {
    case 0: for (LONG i = -rr; i <= rr; i++) { LONG w = rr - (i < 0 ? -i : i); GdiFillRect(s, MakeRect(cx - w, cy + i, 2 * w + 1, 1), c); } break;   /* diamond */
    case 1: GdiRoundRect(s, MakeRect(cx - rr, cy - rr, 2 * rr, 2 * rr), rr, c, c); break;                                                         /* round */
    default: GdiFillRect(s, MakeRect(cx - rr * 8 / 10, cy - rr * 8 / 10, rr * 16 / 10, rr * 16 / 10), c); break;                                  /* square */
    }
    if (k >= 3) GdiFillRect(s, MakeRect(cx - rr / 3, cy - rr / 3, rr * 2 / 3, rr * 2 / 3), ARGB(110, 255, 255, 255));     /* a window in the other three */
    GdiRoundRect(s, MakeRect(cx - rr / 2, cy - rr * 3 / 4, rr / 3, rr / 4), rr / 8, ARGB(150, 255, 255, 255), ARGB(150, 255, 255, 255));
}

static VOID Star(PSURFACE s, LONG x, LONG y, LONG r, ULONG c) { for (LONG k = -r; k <= r; k++) { LONG w = r - (k < 0 ? -k : k); GdiFillRect(s, MakeRect(x - w, y + k, 2 * w + 1, 1), c); } GdiFillRect(s, MakeRect(x - r, y - r / 4, 2 * r + 1, r / 2), c); }

static VOID PaintMap(PSHWINDOW w, PSURFACE s, RECT c)
{
    FontDraw(s, Apxw.FontUi, c.left + 118, c.top + 112, "Pick a level. Each one wants a score within so many moves.", SOFT);
    LONG prevx = 0, prevy = 0;
    for (int l = 0; l < 12; l++) {
        LONG x = c.left + 160 + l * 150 - MapScroll, y = c.top + 330 + (l % 2 ? -90 : 90) + ((l / 2) % 2 ? 30 : -30);
        if (l) for (LONG k = 0; k < 10; k++) GdiRoundRect(s, MakeRect(prevx + (x - prevx) * k / 10 - 3, prevy + (y - prevy) * k / 10 - 3, 6, 6), 3, ARGB(120, 255, 255, 255), ARGB(120, 255, 255, 255));
        prevx = x; prevy = y;
    }
    for (int l = 0; l < 12; l++) {
        LONG x = c.left + 160 + l * 150 - MapScroll, y = c.top + 330 + (l % 2 ? -90 : 90) + ((l / 2) % 2 ? 30 : -30);
        BOOLEAN open = l < Unlocked, hot = w->Hot == ID_LEVEL + l;
        ULONG col = !open ? ARGB(80, 0, 0, 0) : hot ? RGB(255, 196, 13) | 0xFF000000 : Colors[l % KINDS] | 0xFF000000;
        GdiRoundRect(s, MakeRect(x - 40, y - 40, 80, 80), 40, col, col);
        CHAR t[8];
        _snprintf(t, sizeof(t), "%d", l + 1);
        FontDraw(s, MetroBold(30), x - FontMeasure(MetroBold(30), t) / 2, y + 11, t, open ? WHITE : ARGB(120, 255, 255, 255));
        for (ULONG k = 0; k < 3; k++) Star(s, x - 24 + (LONG)k * 24, y + 56, 9, k < StarsOf[l] ? RGB(255, 210, 40) | 0xFF000000 : ARGB(60, 255, 255, 255));
    }
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    GdiGradientRect(s, c, BG, RGB(60, 0, 110) | 0xFF000000);
    FontDraw(s, MetroFont(42), c.left + 116, c.top + 80, "Tile Match Saga", WHITE);
    if (State == S_MAP) { PaintMap(w, s, c); return; }
    LONG sz = CellSize(c);
    RECT bd = MakeRect(c.left + 108, c.top + 132, N * sz + 16, N * sz + 16);
    GdiFillRect(s, bd, ARGB(80, 0, 0, 0));
    LONG popT = State == S_POP ? (LONG)MIN(ShTicks() - PhaseAt, 220ULL) * 256 / 220 : 0;
    RECT keep = s->Clip, cc;
    RECT inner = MakeRect(bd.left + 8, bd.top + 8, N * sz, N * sz);
    IntersectRect(&cc, &keep, &inner);
    GdiSetClip(s, &cc);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        RECT r = CellRect(c, x, y);
        if ((x + y) % 2) GdiFillRect(s, r, ARGB(25, 255, 255, 255));
        if (Board[y][x] < 0) continue;
        r.top -= Fall[y][x] * sz / 256; r.bottom -= Fall[y][x] * sz / 256;
        if (Sel == y * N + x) GdiFillRect(s, InflateRectR(r, -2), ARGB(90, 255, 255, 255));
        else if (w->Hot == ID_CELL + y * N + x && State == S_PLAY) GdiFillRect(s, InflateRectR(r, -2), ARGB(40, 255, 255, 255));
        Gem(s, r, Board[y][x], Pop[y][x] && State == S_POP ? 256 - popT : 256);
    }
    GdiSetClip(s, &keep);
    /* the score, the moves, the goal */
    CHAR t[64];
    LONG px = bd.right + 50, py = c.top + 170;
    _snprintf(t, sizeof(t), "Level %d", Level + 1);
    FontDraw(s, MetroFont(28), px, py, t, WHITE);
    _snprintf(t, sizeof(t), "%lu", Score);
    FontDraw(s, MetroFont(54), px, py + 70, t, WHITE);
    _snprintf(t, sizeof(t), "of %lu to pass", Levels[Level].Target);
    FontDraw(s, Apxw.FontUi, px, py + 94, t, SOFT);
    RECT bar = MakeRect(px, py + 110, 220, 10);
    GdiFillRect(s, bar, ARGB(60, 255, 255, 255));
    GdiFillRect(s, MakeRect(bar.left, bar.top, (LONG)MIN((ULONG)220, Score * 220 / Levels[Level].Target), 10), RGB(255, 196, 13) | 0xFF000000);
    _snprintf(t, sizeof(t), "%d moves left", MovesLeft);
    FontDraw(s, MetroFont(24), px, py + 160, t, MovesLeft <= 3 ? RGB(255, 196, 13) | 0xFF000000 : WHITE);
    if (Combo > 1) { _snprintf(t, sizeof(t), "Combo x%d!", Combo); FontDraw(s, MetroBold(26), px, py + 210, t, RGB(255, 196, 13) | 0xFF000000); }
    if (State == S_END) {
        BOOLEAN pass = Score >= Levels[Level].Target;
        FontDraw(s, MetroFont(32), px, py + 270, pass ? "Level passed!" : "Out of moves", pass ? RGB(255, 210, 40) | 0xFF000000 : WHITE);
        if (pass) for (ULONG k = 0; k < 3; k++) Star(s, px + 20 + (LONG)k * 44, py + 310, 16, k < (Score >= Levels[Level].Target * 2 ? 3u : Score >= Levels[Level].Target * 3 / 2 ? 2u : 1u) ? RGB(255, 210, 40) | 0xFF000000 : ARGB(60, 255, 255, 255));
        static const int ids[3] = { ID_RETRY, ID_MAP, ID_NEXT };
        static PCSTR const nm[3] = { "Retry", "Map", "Next" };
        for (int k = 0; k < (pass && Level < 11 ? 3 : 2); k++) {
            RECT b = MakeRect(px + k * 110, py + 350, 100, 44);
            GdiFillRect(s, b, w->Hot == ids[k] ? RGB(255, 196, 13) | 0xFF000000 : ARGB(70, 255, 255, 255));
            FontDraw(s, Apxw.FontUiBold, b.left + 18, b.top + 28, nm[k], WHITE);
        }
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (State == S_MAP) {
        for (int l = 0; l < Unlocked; l++) {
            LONG lx = c.left + 160 + l * 150 - MapScroll, ly = c.top + 330 + (l % 2 ? -90 : 90) + ((l / 2) % 2 ? 30 : -30);
            RECT r = MakeRect(lx - 40, ly - 40, 80, 80);
            if (PtInRect(&r, x, y)) return ID_LEVEL + l;
        }
        return 0;
    }
    if (State == S_END) {
        LONG sz = CellSize(c), px = c.left + 108 + N * sz + 16 + 50, py = c.top + 170;
        static const int ids[3] = { ID_RETRY, ID_MAP, ID_NEXT };
        for (int k = 0; k < 3; k++) { RECT b = MakeRect(px + k * 110, py + 350, 100, 44); if (PtInRect(&b, x, y)) return ids[k]; }
        return 0;
    }
    for (int yy = 0; yy < N; yy++) for (int xx = 0; xx < N; xx++) { RECT r = CellRect(c, xx, yy); if (PtInRect(&r, x, y)) return ID_CELL + yy * N + xx; }
    return 0;
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id >= ID_LEVEL && id < ID_LEVEL + 12) StartLevel(id - ID_LEVEL);
    else if (id == ID_RETRY) StartLevel(Level);
    else if (id == ID_MAP) State = S_MAP;
    else if (id == ID_NEXT && Level < 11) StartLevel(Level + 1);
    else if (id >= ID_CELL && id < ID_CELL + N * N && State == S_PLAY) {
        int k = id - ID_CELL;
        if (Sel < 0) Sel = k; else if (Sel == k) Sel = -1; else TrySwap(Sel, k);
    }
    ShWantFrames();
    ShInvalidateWindow(w);
}

/* dragging a tile onto its neighbour swaps them too */
static int DragFrom = -1;
static VOID Drag(PSHWINDOW w, int id, LONG x, LONG y, DRAG_PHASE Phase)
{
    if (State != S_PLAY) return;
    if (Phase == DRAG_BEGIN) { DragFrom = id >= ID_CELL && id < ID_CELL + N * N ? id - ID_CELL : -1; return; }
    if (Phase == DRAG_END || DragFrom < 0) { DragFrom = -1; return; }
    RECT c = ShClientRect(w), r = CellRect(c, DragFrom % N, DragFrom / N);
    LONG sz = CellSize(c), dx = x - (r.left + r.right) / 2, dy = y - (r.top + r.bottom) / 2;
    int to = -1;
    if (dx > sz * 2 / 3 && DragFrom % N < N - 1) to = DragFrom + 1;
    else if (dx < -sz * 2 / 3 && DragFrom % N > 0) to = DragFrom - 1;
    else if (dy > sz * 2 / 3 && DragFrom / N < N - 1) to = DragFrom + N;
    else if (dy < -sz * 2 / 3 && DragFrom / N > 0) to = DragFrom - N;
    if (to >= 0) { TrySwap(DragFrom, to); DragFrom = -1; ShWantFrames(); ShInvalidateWindow(w); }
}

static VOID Wheel(PSHWINDOW w, LONG Delta) { if (State == S_MAP) { MapScroll = CLAMP(MapScroll - Delta * 2, 0L, 1000L); ShInvalidateWindow(w); } }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (State != S_MAP) State = S_MAP; else { MetroClose(w); return; } }
    if (State == S_MAP && k->E0 && k->Code == 0x4D) MapScroll = MIN(MapScroll + 300, 1000L);
    if (State == S_MAP && k->E0 && k->Code == 0x4B) MapScroll = MAX(MapScroll - 300, 0L);
    if (State == S_MAP && !k->E0 && k->Code == 0x1C) StartLevel(Unlocked - 1);      /* Enter: the newest level open */
    ShInvalidateWindow(w);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (!w->Open || w->Minimized) return;
    if (State == S_POP && ShTicks() - PhaseAt >= 220) {
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (Pop[y][x]) Board[y][x] = -1;
        memset(Pop, 0, sizeof(Pop));
        Collapse();
        State = S_FALL; PhaseAt = ShTicks();
    }
    if (State == S_FALL) {
        static ULONGLONG last;
        ULONGLONG now = ShTicks();
        LONG step = (LONG)MIN(now - last, 50ULL) * 256 / 90;       /* a cell in ~90 ms */
        last = now;
        BOOLEAN moving = FALSE;
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) if (Fall[y][x] > 0) { Fall[y][x] = MAX(0L, Fall[y][x] - step); moving = TRUE; }
        if (!moving) Resolve();
    }
    if (State == S_POP || State == S_FALL) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { State = S_MAP; MetroOpened(w); }

VOID TileMatchInitialize(VOID)
{
    SHWINDOW *w = &TileMatchWindow;
    MetroInitWindow(w, "Tile Match Saga", StoreIcons.TileMatch16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Drag = Drag; w->Wheel = Wheel; w->Key = Key; w->Tick = Tick; w->Opened = Opened;
    w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
