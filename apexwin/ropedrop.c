/*
 * ropedrop.c - Rope Drop, an Apex Store game for ApexOS Touch: cut the ropes so the sweet swings
 * and drops into Nibbo's mouth (in the manner of 2013's physics puzzlers; ApexOS's own, Nibbo too)
 *
 * Swipe across a rope (drag the mouse over it) to cut it. Gather the three stars on the way if you
 * can; keep the sweet off the spikes; click a bubble to pop it once it has carried the sweet up.
 * Eight levels. The physics is Verlet ropes in fixed point (the shell does no floating point).
 */
#include "shell.h"

SHWINDOW RopeDropWindow;

#define FX 16                                   /* positions in sixteenths of a pixel of an 800x600 world */
#define MAXROPES 4
#define MAXNODES 24
typedef struct { LONG X, Y; } PT;
typedef struct { PT Anchor; PT N[MAXNODES], O[MAXNODES]; int Count, Cut; LONG Rest; BOOLEAN Used; } ROPE;
typedef struct { SHORT Ropes[MAXROPES][2]; SHORT Candy[2]; SHORT Nibbo[2]; SHORT Stars[3][2]; SHORT Spikes[2][4]; SHORT Bubble[2]; } LEVEL;
static const LEVEL Levels[] = {
    { { { 400, 70 } }, { 400, 230 }, { 400, 520 }, { { 400, 310 }, { 400, 380 }, { 400, 450 } }, { { 0 } }, { 0 } },
    { { { 250, 70 }, { 550, 70 } }, { 400, 230 }, { 600, 520 }, { { 330, 300 }, { 470, 330 }, { 560, 430 } }, { { 0 } }, { 0 } },
    { { { 200, 80 } }, { 420, 160 }, { 200, 520 }, { { 360, 330 }, { 260, 380 }, { 220, 300 } }, { { 0 } }, { 0 } },
    { { { 150, 70 }, { 650, 70 }, { 400, 60 } }, { 400, 260 }, { 650, 530 }, { { 520, 300 }, { 600, 380 }, { 300, 200 } }, { { 330, 420, 470, 440 } }, { 0 } },
    { { { 400, 300 } }, { 400, 480 }, { 400, 110 }, { { 400, 400 }, { 400, 300 }, { 400, 200 } }, { { 0 } }, { 400, 470 } },
    { { { 120, 80 }, { 680, 80 } }, { 400, 300 }, { 680, 530 }, { { 250, 320 }, { 520, 360 }, { 640, 440 } }, { { 300, 470, 560, 490 } }, { 0 } },
    { { { 160, 100 }, { 400, 60 }, { 640, 100 } }, { 400, 220 }, { 150, 530 }, { { 520, 260 }, { 300, 360 }, { 180, 440 } }, { { 380, 400, 700, 420 } }, { 0 } },
    { { { 650, 380 }, { 300, 80 } }, { 520, 520 }, { 120, 120 }, { { 480, 400 }, { 330, 300 }, { 180, 200 } }, { { 0, 590, 800, 600 } }, { 560, 460 } },
};
#define NLEVELS ((int)ARRAYSIZE(Levels))

static ROPE Ropes[MAXROPES];
static PT Candy, CandyOld;
static BOOLEAN Got[3], InBubble, Bubbled, Won, Lost;
static int Level, StarsTotal[NLEVELS], Unlocked = 1;
static ULONGLONG StepAt, EndAt, LevelAt;
static LONG LastX = -1, LastY;                  /* the swipe's last point, in the world */
enum { S_MENU, S_PLAY };
static int State = S_MENU;
enum { ID_LEVEL = EL_FIRST, ID_RETRY = 60, ID_MENU, ID_NEXT, ID_FIELD };

#define BG    (RGB(27, 161, 226) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)

static LONG Isqrt(LONG v) { if (v <= 0) return 0; LONG r = v, x = (v + 1) / 2; while (x < r) { r = x; x = (x + v / x) / 2; } return r; }
static LONG Dist(PT a, PT b) { LONG dx = (a.X - b.X) / 4, dy = (a.Y - b.Y) / 4; return Isqrt(dx * dx + dy * dy) * 4; }

static VOID StartLevel(int L)
{
    const LEVEL *lv = &Levels[L];
    Level = L;
    memset(Ropes, 0, sizeof(Ropes));
    Candy.X = CandyOld.X = lv->Candy[0] * FX; Candy.Y = CandyOld.Y = lv->Candy[1] * FX;
    for (int r = 0; r < MAXROPES; r++) {
        if (!lv->Ropes[r][0] && !lv->Ropes[r][1]) continue;
        ROPE *rp = &Ropes[r];
        rp->Used = TRUE; rp->Cut = -1;
        rp->Anchor.X = lv->Ropes[r][0] * FX; rp->Anchor.Y = lv->Ropes[r][1] * FX;
        LONG len = Dist(rp->Anchor, Candy);
        rp->Count = (int)CLAMP(len / (24 * FX), 4L, (LONG)MAXNODES - 1);
        rp->Rest = len / rp->Count;
        for (int i = 0; i <= rp->Count; i++) {
            rp->N[i].X = rp->Anchor.X + (Candy.X - rp->Anchor.X) * i / rp->Count;
            rp->N[i].Y = rp->Anchor.Y + (Candy.Y - rp->Anchor.Y) * i / rp->Count;
            rp->O[i] = rp->N[i];
        }
    }
    memset(Got, 0, sizeof(Got));
    InBubble = Bubbled = Won = Lost = FALSE;
    State = S_PLAY;
    StepAt = LevelAt = ShTicks();
    LastX = -1;
}

/* one step of 1/60 s */
static VOID Constrain(PT *a, PT *b, LONG rest, int wa, int wb)    /* w: how much each end moves, of 4 */
{
    LONG dx = b->X - a->X, dy = b->Y - a->Y, d = Isqrt((dx / 4) * (dx / 4) + (dy / 4) * (dy / 4)) * 4;
    if (d <= rest || !d) return;                    /* ropes pull, they don't push */
    LONG diff = d - rest;
    LONG mx = dx * diff / d, my = dy * diff / d;
    a->X += mx * wa / 4; a->Y += my * wa / 4;
    b->X -= mx * wb / 4; b->Y -= my * wb / 4;
}
static VOID Step(VOID)
{
    const LEVEL *lv = &Levels[Level];
    LONG g = InBubble ? -6 : 9;                     /* gravity, or the bubble's lift */
    /* the sweet */
    LONG vx = (Candy.X - CandyOld.X) * 250 / 256, vy = (Candy.Y - CandyOld.Y) * 250 / 256;
    if (InBubble) { vx = vx * 230 / 256; vy = MAX(vy * 230 / 256, -40L); }
    CandyOld = Candy;
    Candy.X += vx; Candy.Y += vy + g;
    /* the ropes */
    for (int r = 0; r < MAXROPES; r++) {
        ROPE *rp = &Ropes[r];
        if (!rp->Used) continue;
        for (int i = 1; i <= rp->Count; i++) {
            if (i == rp->Count && rp->Cut < 0) continue;   /* the last node is the sweet */
            LONG nvx = (rp->N[i].X - rp->O[i].X) * 248 / 256, nvy = (rp->N[i].Y - rp->O[i].Y) * 248 / 256;
            rp->O[i] = rp->N[i];
            rp->N[i].X += nvx; rp->N[i].Y += nvy + 9;
        }
    }
    for (int it = 0; it < 6; it++)
        for (int r = 0; r < MAXROPES; r++) {
            ROPE *rp = &Ropes[r];
            if (!rp->Used) continue;
            rp->N[0] = rp->Anchor;
            if (rp->Cut < 0) rp->N[rp->Count] = Candy;
            for (int i = 0; i < rp->Count; i++) {
                if (i == rp->Cut) continue;
                BOOLEAN aFix = i == 0, bCandy = i + 1 == rp->Count && rp->Cut < 0;
                Constrain(&rp->N[i], &rp->N[i + 1], rp->Rest, aFix ? 0 : 2, bCandy ? 1 : (aFix ? 4 : 2));
            }
            if (rp->Cut < 0) Candy = rp->N[rp->Count];
            rp->N[0] = rp->Anchor;
        }
    /* stars, the bubble, spikes, Nibbo */
    for (int k = 0; k < 3; k++) {
        PT st = { lv->Stars[k][0] * FX, lv->Stars[k][1] * FX };
        if (!Got[k] && Dist(st, Candy) < 34 * FX) { Got[k] = TRUE; ShPlaySound(SND_NAVIGATE); }
    }
    if (lv->Bubble[0] && !Bubbled) { PT b = { lv->Bubble[0] * FX, lv->Bubble[1] * FX }; if (Dist(b, Candy) < 30 * FX) { InBubble = Bubbled = TRUE; } }
    for (int k = 0; k < 2; k++) {
        const SHORT *sp = lv->Spikes[k];
        if (!sp[2]) continue;
        if (Candy.X > sp[0] * FX - 14 * FX && Candy.X < sp[2] * FX + 14 * FX && Candy.Y > sp[1] * FX - 14 * FX && Candy.Y < sp[3] * FX + 14 * FX) { Lost = TRUE; EndAt = ShTicks(); }
    }
    PT nb = { lv->Nibbo[0] * FX, lv->Nibbo[1] * FX };
    if (Dist(nb, Candy) < 40 * FX) {
        Won = TRUE; EndAt = ShTicks();
        int n = Got[0] + Got[1] + Got[2];
        if (n > StarsTotal[Level]) StarsTotal[Level] = n;
        if (Level + 2 > Unlocked) Unlocked = MIN(Level + 2, NLEVELS);
    }
    if (Candy.Y > 680 * FX || Candy.Y < -120 * FX || Candy.X < -100 * FX || Candy.X > 900 * FX) { Lost = TRUE; EndAt = ShTicks(); }
}

/* does the swipe from a to b cross the segment p-q? */
static BOOLEAN Crosses(PT a, PT b, PT p, PT q)
{
    LONG d1 = ((b.X - a.X) / FX) * ((p.Y - a.Y) / FX) - ((b.Y - a.Y) / FX) * ((p.X - a.X) / FX);
    LONG d2 = ((b.X - a.X) / FX) * ((q.Y - a.Y) / FX) - ((b.Y - a.Y) / FX) * ((q.X - a.X) / FX);
    LONG d3 = ((q.X - p.X) / FX) * ((a.Y - p.Y) / FX) - ((q.Y - p.Y) / FX) * ((a.X - p.X) / FX);
    LONG d4 = ((q.X - p.X) / FX) * ((b.Y - p.Y) / FX) - ((q.Y - p.Y) / FX) * ((b.X - p.X) / FX);
    return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0));
}

/* ------------------------------------------------------------ painting */
static LONG Sc, Ox, Oy;                         /* world to screen: Sc/256 */
static VOID World(RECT c) { LONG cw = c.right - c.left, ch = c.bottom - c.top - 110; Sc = MIN(cw * 256 / 800, ch * 256 / 600); Ox = c.left + (cw - 800 * Sc / 256) / 2; Oy = c.top + 100; }
static LONG SX(LONG x) { return Ox + x / FX * Sc / 256; }
static LONG SY(LONG y) { return Oy + y / FX * Sc / 256; }
static LONG SL(LONG v) { return v * Sc / 256; }

static VOID Star(PSURFACE s, LONG x, LONG y, LONG r, ULONG c)
{
    for (LONG k = -r; k <= r; k++) {                /* a plump star: a diamond and its cross */
        LONG w = r - (k < 0 ? -k : k);
        GdiFillRect(s, MakeRect(x - w, y + k, 2 * w + 1, 1), c);
    }
    GdiFillRect(s, MakeRect(x - r, y - r / 4, 2 * r + 1, r / 2), c);
}
static VOID Nibbo(PSURFACE s, LONG x, LONG y, LONG r, LONG Open)
{
    ULONG body = RGB(110, 200, 60) | 0xFF000000;
    GdiRoundRect(s, MakeRect(x - r, y - r, 2 * r, 2 * r), r, RGB(140, 220, 80) | 0xFF000000, body);
    GdiRoundRect(s, MakeRect(x - r * 6 / 10, y - r * 7 / 10, r / 2, r / 2), r / 4, WHITE, WHITE);
    GdiRoundRect(s, MakeRect(x + r / 10, y - r * 7 / 10, r / 2, r / 2), r / 4, WHITE, WHITE);
    GdiRoundRect(s, MakeRect(x - r * 4 / 10, y - r * 5 / 10, r / 5, r / 5), r / 10, RGB(0, 0, 0), RGB(0, 0, 0));
    GdiRoundRect(s, MakeRect(x + r * 3 / 10, y - r * 5 / 10, r / 5, r / 5), r / 10, RGB(0, 0, 0), RGB(0, 0, 0));
    LONG mh = r / 8 + Open * r / 2 / 256;
    GdiRoundRect(s, MakeRect(x - r / 2, y + r / 8, r, mh), mh / 2, RGB(120, 20, 40) | 0xFF000000, RGB(160, 30, 50) | 0xFF000000);
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    GdiGradientRect(s, c, BG, RGB(10, 110, 170) | 0xFF000000);
    FontDraw(s, MetroFont(42), c.left + 116, c.top + 80, "Rope Drop", WHITE);
    CHAR t[64];
    if (State == S_MENU) {
        FontDraw(s, Apxw.FontUi, c.left + 118, c.top + 110, "Cut the ropes (drag across them) to get the sweet to Nibbo. Pick a level:", RGB(220, 240, 255));
        for (int l = 0; l < NLEVELS; l++) {
            RECT r = MakeRect(c.left + 116 + (l % 4) * 170, c.top + 150 + (l / 4) * 170, 150, 150);
            BOOLEAN open = l < Unlocked;
            GdiFillRect(s, r, !open ? ARGB(60, 0, 0, 0) : w->Hot == ID_LEVEL + l ? RGB(255, 196, 13) | 0xFF000000 : ARGB(90, 255, 255, 255));
            _snprintf(t, sizeof(t), "%d", l + 1);
            FontDraw(s, MetroFont(48), r.left + 16, r.top + 64, open ? t : "", WHITE);
            if (!open) FontDraw(s, Apxw.FontUi, r.left + 16, r.top + 80, "Locked", ARGB(160, 255, 255, 255));
            for (int k = 0; k < 3; k++) Star(s, r.left + 30 + k * 40, r.bottom - 30, 12, k < StarsTotal[l] ? RGB(255, 210, 40) | 0xFF000000 : ARGB(70, 255, 255, 255));
        }
        Nibbo(s, c.right - 220, c.top + 330, 90, 0);
        return;
    }
    const LEVEL *lv = &Levels[Level];
    World(c);
    _snprintf(t, sizeof(t), "Level %d", Level + 1);
    FontDraw(s, MetroFont(24), c.left + 116, c.top + 116, t, RGB(220, 240, 255));
    /* spikes */
    for (int k = 0; k < 2; k++) {
        const SHORT *sp = lv->Spikes[k];
        if (!sp[2]) continue;
        LONG x0 = SX(sp[0] * FX), x1 = SX(sp[2] * FX), y0 = SY(sp[1] * FX), y1 = SY(sp[3] * FX);
        GdiFillRect(s, MakeRect(x0, y0, x1 - x0, y1 - y0), RGB(80, 80, 90) | 0xFF000000);
        for (LONG x = x0; x < x1; x += 14) for (LONG k2 = 0; k2 < 7; k2++) GdiFillRect(s, MakeRect(x + k2, y0 - 10 + k2 * 10 / 7, 14 - 2 * k2, 1), RGB(200, 200, 210) | 0xFF000000);
    }
    /* stars */
    for (int k = 0; k < 3; k++) if (!Got[k]) {
        LONG sx = SX(lv->Stars[k][0] * FX), sy = SY(lv->Stars[k][1] * FX);
        GdiSoftGlow(s, sx, sy, SL(30), ARGB(90, 255, 230, 120));
        Star(s, sx, sy, SL(16), RGB(255, 210, 40) | 0xFF000000);
    }
    /* Nibbo, opening wide as the sweet gets near */
    LONG nd = Dist((PT){ lv->Nibbo[0] * FX, lv->Nibbo[1] * FX }, Candy) / FX;
    Nibbo(s, SX(lv->Nibbo[0] * FX), SY(lv->Nibbo[1] * FX), SL(40), Won ? 0 : (LONG)CLAMP(256 - (nd - 40) * 2, 0L, 256L));
    /* the ropes */
    for (int r = 0; r < MAXROPES; r++) {
        ROPE *rp = &Ropes[r];
        if (!rp->Used) continue;
        GdiRoundRect(s, MakeRect(SX(rp->Anchor.X) - 7, SY(rp->Anchor.Y) - 7, 14, 14), 7, RGB(90, 60, 30) | 0xFF000000, RGB(60, 40, 20) | 0xFF000000);
        for (int i = 0; i < rp->Count; i++) {
            if (i == rp->Cut) continue;
            PT a = rp->N[i], b = (i + 1 == rp->Count && rp->Cut < 0) ? Candy : rp->N[i + 1];
            ULONG col = i % 2 ? RGB(170, 120, 60) | 0xFF000000 : RGB(140, 95, 45) | 0xFF000000;
            for (int o = -1; o <= 1; o++) { GdiLine(s, SX(a.X) + o, SY(a.Y), SX(b.X) + o, SY(b.Y), col); GdiLine(s, SX(a.X), SY(a.Y) + o, SX(b.X), SY(b.Y) + o, col); }
        }
    }
    /* the bubble */
    if (lv->Bubble[0] && !Bubbled) { LONG bx = SX(lv->Bubble[0] * FX), by = SY(lv->Bubble[1] * FX); GdiRoundFrame(s, MakeRect(bx - SL(26), by - SL(26), SL(52), SL(52)), SL(26), ARGB(200, 255, 255, 255)); GdiRoundRect(s, MakeRect(bx - SL(14), by - SL(18), SL(10), SL(8)), SL(4), ARGB(160, 255, 255, 255), ARGB(160, 255, 255, 255)); }
    /* the sweet */
    if (!Won) {
        LONG cx = SX(Candy.X), cy = SY(Candy.Y), cr = SL(16);
        for (int sd = -1; sd <= 1; sd += 2) for (LONG k = 0; k < cr; k++) GdiFillRect(s, MakeRect(cx + sd * (cr + k) - (sd < 0 ? 1 : 0), cy - k / 2 - 2, 1, k + 4), RGB(240, 80, 120) | 0xFF000000);
        GdiRoundRect(s, MakeRect(cx - cr, cy - cr, 2 * cr, 2 * cr), cr, RGB(255, 140, 170) | 0xFF000000, RGB(230, 60, 100) | 0xFF000000);
        GdiRoundRect(s, MakeRect(cx - cr / 2, cy - cr * 2 / 3, cr / 2, cr / 3), cr / 6, ARGB(180, 255, 255, 255), ARGB(180, 255, 255, 255));
        if (InBubble) GdiRoundFrame(s, MakeRect(cx - SL(28), cy - SL(28), SL(56), SL(56)), SL(28), ARGB(200, 255, 255, 255));
    }
    /* the stars so far, and the end of the level */
    for (int k = 0; k < 3; k++) Star(s, c.right - 160 + k * 40, c.top + 100, 13, Got[k] ? RGB(255, 210, 40) | 0xFF000000 : ARGB(80, 255, 255, 255));
    if (Won || Lost) {
        RECT p = MakeRect(c.left, c.top + (c.bottom - c.top) / 2 - 90, c.right - c.left, 180);
        GdiFillRect(s, p, ARGB(200, 0, 50, 80));
        FontDraw(s, MetroFont(40), p.left + 116, p.top + 64, Won ? (Level + 1 == NLEVELS ? "You finished every level!" : "Yum! Level complete") : "Oops! Try again", WHITE);
        static const int ids[3] = { ID_RETRY, ID_MENU, ID_NEXT };
        static PCSTR const names[3] = { "Retry", "Levels", "Next" };
        for (int k = 0; k < (Won && Level + 1 < NLEVELS ? 3 : 2); k++) {
            RECT b = MakeRect(p.left + 116 + k * 170, p.top + 96, 150, 50);
            GdiFillRect(s, b, w->Hot == ids[k] ? RGB(255, 196, 13) | 0xFF000000 : ARGB(90, 255, 255, 255));
            FontDraw(s, MetroFont(22), b.left + 20, b.top + 34, names[k], WHITE);
        }
    } else FontDraw(s, Apxw.FontSmall, c.left + 116, c.bottom - 16, "Drag across a rope to cut it.  R: start again   Esc: levels", RGB(200, 230, 250));
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (State == S_MENU) {
        for (int l = 0; l < Unlocked; l++) { RECT r = MakeRect(c.left + 116 + (l % 4) * 170, c.top + 150 + (l / 4) * 170, 150, 150); if (PtInRect(&r, x, y)) return ID_LEVEL + l; }
        return 0;
    }
    if (Won || Lost) {
        RECT p = MakeRect(c.left, c.top + (c.bottom - c.top) / 2 - 90, c.right - c.left, 180);
        static const int ids[3] = { ID_RETRY, ID_MENU, ID_NEXT };
        for (int k = 0; k < (Won && Level + 1 < NLEVELS ? 3 : 2); k++) { RECT b = MakeRect(p.left + 116 + k * 170, p.top + 96, 150, 50); if (PtInRect(&b, x, y)) return ids[k]; }
        return -1;
    }
    return ID_FIELD;
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(Dbl);
    if (id >= ID_LEVEL && id < ID_LEVEL + NLEVELS) StartLevel(id - ID_LEVEL);
    else if (id == ID_RETRY) StartLevel(Level);
    else if (id == ID_MENU) State = S_MENU;
    else if (id == ID_NEXT) StartLevel(Level + 1);
    else if (id == ID_FIELD && InBubble) {          /* pop the bubble */
        RECT c = ShClientRect(w);
        World(c);
        LONG dx = x - SX(Candy.X), dy = y - SY(Candy.Y);
        if (dx * dx + dy * dy < SL(40) * SL(40)) { InBubble = FALSE; ShPlaySound(SND_NAVIGATE); }
    }
    if (ShAnimations || State == S_PLAY) ShWantFrames();
    ShInvalidateWindow(w);
}

/* the swipe: cut the ropes it crosses */
static VOID Drag(PSHWINDOW w, int id, LONG x, LONG y, DRAG_PHASE Phase)
{
    UNREFERENCED_PARAMETER(id);
    if (State != S_PLAY || Won || Lost) return;
    RECT c = ShClientRect(w);
    World(c);
    LONG wx = (x - Ox) * 256 / Sc * FX, wy = (y - Oy) * 256 / Sc * FX;
    if (Phase != DRAG_BEGIN && LastX >= 0) {
        PT a = { LastX, LastY }, b = { wx, wy };
        for (int r = 0; r < MAXROPES; r++) {
            ROPE *rp = &Ropes[r];
            if (!rp->Used || rp->Cut >= 0) continue;
            for (int i = 0; i < rp->Count; i++) {
                PT q = i + 1 == rp->Count ? Candy : rp->N[i + 1];
                if (Crosses(a, b, rp->N[i], q)) { rp->Cut = i; rp->N[rp->Count] = Candy; ShPlaySound(SND_NAVIGATE); break; }
            }
        }
    }
    LastX = Phase == DRAG_END ? -1 : wx; LastY = wy;
}

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (State == S_PLAY) State = S_MENU; else { MetroClose(w); return; } }
    else if (k->Code == 0x13 && State == S_PLAY) StartLevel(Level);      /* R */
    else if ((k->Code == 0x1C || k->Code == 0x39) && State == S_PLAY && Won && Level + 1 < NLEVELS) StartLevel(Level + 1);
    ShInvalidateWindow(w);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (!w->Open || w->Minimized || State != S_PLAY) return;
    ULONGLONG now = ShTicks();
    int steps = 0;
    while (StepAt + 16 <= now && steps < 6) {       /* 60 steps a second, whatever the frame rate */
        StepAt += 16;
        if (!Won && !Lost) Step();
        steps++;
    }
    if (StepAt + 100 < now) StepAt = now;
    ShWantFrames();
    ShInvalidateWindow(w);
}
static VOID Opened(PSHWINDOW w) { State = S_MENU; MetroOpened(w); }

VOID RopeDropInitialize(VOID)
{
    SHWINDOW *w = &RopeDropWindow;
    MetroInitWindow(w, "Rope Drop", StoreIcons.RopeDrop16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Drag = Drag; w->Key = Key; w->Tick = Tick; w->Opened = Opened;
    w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
