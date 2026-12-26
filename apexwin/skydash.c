/*
 * skydash.c - Sky Dash, an Apex Store game for ApexOS Touch: fly the jetpack pilot as far as you
 * can (2013's endless-runner fun in a flat, bright look; ApexOS's own)
 *
 * Hold Space (or the mouse button) to fire the jetpack and rise; let go to fall. Zappers block the
 * way, missiles come in from the right after a warning, and coins float in rows to collect. The
 * world speeds up the further you go. Your best distance is kept until ApexOS restarts.
 */
#include "shell.h"

SHWINDOW SkyDashWindow;

#define FX 16
#define MAXOBS 12
#define MAXCOIN 48
typedef struct { LONG X, Y, Len; int Kind, Angle; BOOLEAN Live; } OBS;   /* Kind 0 zapper, 1 missile; Angle 0 upright, 1 flat, 2 slanted */
typedef struct { LONG X, Y; BOOLEAN Live; } COIN;
static OBS Obs[MAXOBS];
static COIN Coins[MAXCOIN];
static LONG Py, Vy, Dist, Speed, NextObs, NextCoin, Scroll;
static ULONG Coins_, Best, BestCoins, Seed;
static BOOLEAN Thrust, Dead, Playing;
static ULONGLONG StepAt, DeadAt;
enum { ID_FIELD = EL_FIRST, ID_PLAY };

#define WORLD_H 480
#define PX 160
static LONG Ground(VOID) { return (WORLD_H - 40) * FX; }

static VOID Start(VOID)
{
    memset(Obs, 0, sizeof(Obs)); memset(Coins, 0, sizeof(Coins));
    Py = Ground(); Vy = 0; Dist = 0; Speed = 5 * FX; NextObs = 700 * FX; NextCoin = 400 * FX; Coins_ = 0; Scroll = 0;
    Dead = FALSE; Playing = TRUE; Thrust = FALSE;
    Seed = (ULONG)ShTicks() | 1;
    StepAt = ShTicks();
}

static VOID Spawn(VOID)
{
    if (Dist * 1 >= NextObs) {
        for (int i = 0; i < MAXOBS; i++) if (!Obs[i].Live) {
            OBS *o = &Obs[i];
            o->Live = TRUE;
            o->Kind = Dist > 3000 * FX && StoreRand(&Seed) % 4 == 0 ? 1 : 0;
            o->X = Dist + 900 * FX;
            if (o->Kind == 1) { o->Y = Py; o->X = Dist + 1400 * FX; o->Len = 0; }
            else {
                o->Angle = (int)(StoreRand(&Seed) % 3);
                o->Len = (90 + (LONG)(StoreRand(&Seed) % 90)) * FX;
                o->Y = (40 + (LONG)(StoreRand(&Seed) % (WORLD_H - 200))) * FX;
            }
            break;
        }
        NextObs = Dist + (LONG)(380 + StoreRand(&Seed) % 360) * FX * Speed / (5 * FX);
    }
    if (Dist >= NextCoin) {
        LONG y = (60 + (LONG)(StoreRand(&Seed) % (WORLD_H - 160))) * FX;
        int n = 0;
        for (int i = 0; i < MAXCOIN && n < 8; i++) if (!Coins[i].Live) { Coins[i].Live = TRUE; Coins[i].X = Dist + (900 + n * 34) * FX; Coins[i].Y = y + (n % 2) * 0; n++; }
        NextCoin = Dist + (LONG)(700 + StoreRand(&Seed) % 600) * FX;
    }
}

/* the distance from point p to the segment a-b, squared (in pixels) */
static LONG SegDist2(LONG px, LONG py, LONG ax, LONG ay, LONG bx, LONG by)
{
    LONG dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 ? ((px - ax) * dx + (py - ay) * dy) * 256 / l2 : 0;
    t = CLAMP(t, 0L, 256L);
    LONG cx = ax + dx * t / 256 - px, cy = ay + dy * t / 256 - py;
    return cx * cx + cy * cy;
}
static VOID Ends(const OBS *o, PLONG ax, PLONG ay, PLONG bx, PLONG by)    /* in pixels, world */
{
    LONG x = (o->X - Dist) / FX + PX, y = o->Y / FX, l = o->Len / FX;
    if (o->Angle == 0) { *ax = x; *ay = y; *bx = x; *by = y + l; }
    else if (o->Angle == 1) { *ax = x; *ay = y; *bx = x + l; *by = y; }
    else { *ax = x; *ay = y; *bx = x + l * 7 / 10; *by = y + l * 7 / 10; }
}

static VOID Step(VOID)
{
    Vy += Thrust ? -14 : 12;
    Vy = CLAMP(Vy, -9L * FX, 11L * FX);
    Py += Vy;
    if (Py > Ground()) { Py = Ground(); Vy = 0; }
    if (Py < 24 * FX) { Py = 24 * FX; Vy = 0; }
    Dist += Speed;
    Speed = 5 * FX + Dist / 900;                     /* faster and faster */
    if (Speed > 14 * FX) Speed = 14 * FX;
    Spawn();
    LONG py = Py / FX;
    for (int i = 0; i < MAXOBS; i++) {
        OBS *o = &Obs[i];
        if (!o->Live) continue;
        if (o->Kind == 1) { if (o->X - Dist < 900 * FX) o->X -= 6 * FX; else o->Y += (Py - o->Y) / 20; }   /* the missile homes in, then flies */
        LONG ax, ay, bx, by;
        Ends(o, &ax, &ay, &bx, &by);
        if (bx < -100 && ax < -100) { o->Live = FALSE; continue; }
        LONG hit = o->Kind == 1 ? ((ax - PX) * (ax - PX) + (ay - py) * (ay - py) < 26 * 26) : SegDist2(PX, py - 14, ax, ay, bx, by) < 20 * 20;
        if (hit) { Dead = TRUE; DeadAt = ShTicks(); if (Dist / FX / 10 > (LONG)Best) Best = (ULONG)(Dist / FX / 10); if (Coins_ > BestCoins) BestCoins = Coins_; ShPlaySound(SND_CRITICAL); return; }
    }
    for (int i = 0; i < MAXCOIN; i++) {
        COIN *cn = &Coins[i];
        if (!cn->Live) continue;
        LONG cx = (cn->X - Dist) / FX + PX, cy = cn->Y / FX;
        if (cx < -40) { cn->Live = FALSE; continue; }
        if ((cx - PX) * (cx - PX) + (cy - (py - 14)) * (cy - (py - 14)) < 28 * 28) { cn->Live = FALSE; Coins_++; }
    }
}

/* ------------------------------------------------------------ painting */
static LONG Sc, Ox, Oy;
static VOID World(RECT c) { LONG ch = c.bottom - c.top - 120; Sc = ch * 256 / WORLD_H; Ox = c.left; Oy = c.top + 110; }

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    World(c);
    GdiGradientRect(s, c, RGB(255, 170, 40) | 0xFF000000, RGB(255, 230, 140) | 0xFF000000);
    FontDraw(s, MetroFont(42), c.left + 116, c.top + 80, "Sky Dash", RGB(255, 255, 255));
    /* the city, far and near (parallax) */
    for (int layer = 0; layer < 2; layer++) {
        ULONG col = layer ? RGB(200, 90, 20) | 0xFF000000 : RGB(235, 140, 40) | 0xFF000000;
        LONG off = (Dist / FX) * (layer ? 2 : 1) / 4;
        for (int i = 0; i < 40; i++) {
            LONG bw = 60 + (i * 37 % 50), bh = (layer ? 110 : 180) + (i * 53 % 90);
            LONG x = c.left + ((i * 97 - off) % 2000 + 2000) % 2000 - 100;
            if (x > c.right) continue;
            GdiFillRect(s, MakeRect(x, Oy + (WORLD_H - 40) * Sc / 256 - bh * Sc / 256, bw * Sc / 256, bh * Sc / 256 + 40), col);
        }
    }
    GdiFillRect(s, MakeRect(c.left, Oy + (WORLD_H - 40) * Sc / 256, c.right - c.left, c.bottom), RGB(120, 60, 20) | 0xFF000000);
    CHAR t[64];
    if (!Playing) {
        RECT b = MakeRect(c.left + 116, c.top + 260, 220, 60);
        GdiFillRect(s, b, w->Hot == ID_PLAY ? RGB(255, 255, 255) | 0xFF000000 : RGB(230, 100, 0) | 0xFF000000);
        FontDraw(s, MetroFont(26), b.left + 74, b.top + 42, "Play", w->Hot == ID_PLAY ? RGB(230, 100, 0) | 0xFF000000 : RGB(255, 255, 255) | 0xFF000000);
        FontDraw(s, MetroFont(22), c.left + 116, c.top + 150, "Hold Space or the mouse button to fly. Let go to fall.", RGB(255, 255, 255) | 0xFF000000);
        FontDraw(s, Apxw.FontUi, c.left + 118, c.top + 180, "Dodge the zappers and the missiles; grab the coins.", RGB(255, 245, 225) | 0xFF000000);
        if (Best) { _snprintf(t, sizeof(t), "Best: %lu m, %lu coins", Best, BestCoins); FontDraw(s, Apxw.FontUiBold, c.left + 118, c.top + 230, t, RGB(255, 255, 255) | 0xFF000000); }
        return;
    }
    /* coins */
    for (int i = 0; i < MAXCOIN; i++) if (Coins[i].Live) {
        LONG x = Ox + ((Coins[i].X - Dist) / FX + PX) * Sc / 256, y = Oy + Coins[i].Y / FX * Sc / 256, r = 10 * Sc / 256;
        GdiRoundRect(s, MakeRect(x - r, y - r, 2 * r, 2 * r), r, RGB(255, 230, 60) | 0xFF000000, RGB(230, 170, 0) | 0xFF000000);
    }
    /* zappers and missiles */
    for (int i = 0; i < MAXOBS; i++) if (Obs[i].Live) {
        LONG ax, ay, bx, by;
        Ends(&Obs[i], &ax, &ay, &bx, &by);
        LONG sax = Ox + ax * Sc / 256, say = Oy + ay * Sc / 256, sbx = Ox + bx * Sc / 256, sby = Oy + by * Sc / 256;
        if (Obs[i].Kind == 1) {
            if (Obs[i].X - Dist >= 900 * FX) {      /* the warning, at the right edge */
                if ((ShTicks() / 150) % 2) { GdiRoundRect(s, MakeRect(c.right - 60, say - 18, 36, 36), 18, RGB(230, 30, 30) | 0xFF000000, RGB(200, 0, 0) | 0xFF000000); FontDraw(s, MetroBold(24), c.right - 48, say + 9, "!", RGB(255, 255, 255) | 0xFF000000); }
            } else {
                GdiRoundRect(s, MakeRect(sax - 22, say - 8, 44, 16), 8, RGB(90, 90, 100) | 0xFF000000, RGB(50, 50, 60) | 0xFF000000);
                GdiSoftGlow(s, sax + 26, say, 14, ARGB(200, 255, 200, 60));
            }
            continue;
        }
        for (int o = -3; o <= 3; o++) GdiLine(s, sax + (Obs[i].Angle == 1 ? 0 : o), say + (Obs[i].Angle == 1 ? o : 0), sbx + (Obs[i].Angle == 1 ? 0 : o), sby + (Obs[i].Angle == 1 ? o : 0), (ShTicks() / 80 + (ULONG)o) % 3 ? RGB(255, 255, 140) | 0xFF000000 : RGB(255, 255, 255) | 0xFF000000);
        GdiRoundRect(s, MakeRect(sax - 9, say - 9, 18, 18), 9, RGB(80, 80, 90) | 0xFF000000, RGB(40, 40, 50) | 0xFF000000);
        GdiRoundRect(s, MakeRect(sbx - 9, sby - 9, 18, 18), 9, RGB(80, 80, 90) | 0xFF000000, RGB(40, 40, 50) | 0xFF000000);
    }
    /* the pilot */
    LONG px = Ox + PX * Sc / 256, py = Oy + Py / FX * Sc / 256, k = 6 * Sc / 256 + 2;
    if (Thrust && !Dead) for (int f = 0; f < 3; f++) GdiSoftGlow(s, px - 3 * k, py - k + f * k * 2, 2 * k, ARGB(180, 255, 120 + f * 40, 20));
    if (!(Dead && (ShTicks() / 120) % 2)) {
        GdiFillRect(s, MakeRect(px - 4 * k, py - 6 * k, 2 * k, 5 * k), RGB(110, 110, 120) | 0xFF000000);               /* the jetpack */
        GdiRoundRect(s, MakeRect(px - 2 * k, py - 7 * k, 4 * k, 6 * k), k, RGB(30, 110, 220) | 0xFF000000, RGB(20, 80, 180) | 0xFF000000);   /* body */
        GdiRoundRect(s, MakeRect(px - 2 * k, py - 10 * k, 4 * k, 4 * k), 2 * k, RGB(250, 210, 170) | 0xFF000000, RGB(240, 190, 150) | 0xFF000000);   /* head */
        GdiFillRect(s, MakeRect(px, py - 9 * k, 2 * k, k), RGB(40, 40, 40) | 0xFF000000);                              /* goggles */
        GdiFillRect(s, MakeRect(px - 2 * k, py - k, k + k / 2, 2 * k), RGB(40, 40, 60) | 0xFF000000);
        GdiFillRect(s, MakeRect(px + k / 2, py - k, k + k / 2, 2 * k), RGB(40, 40, 60) | 0xFF000000);
    }
    _snprintf(t, sizeof(t), "%ld m", Dist / FX / 10);
    FontDraw(s, MetroFont(36), c.right - 260, c.top + 70, t, RGB(255, 255, 255) | 0xFF000000);
    _snprintf(t, sizeof(t), "%lu coins", Coins_);
    FontDraw(s, Apxw.FontUiBold, c.right - 258, c.top + 96, t, RGB(255, 245, 200) | 0xFF000000);
    if (Dead) {
        RECT p = MakeRect(c.left, c.top + (c.bottom - c.top) / 2 - 80, c.right - c.left, 160);
        GdiFillRect(s, p, ARGB(190, 120, 40, 0));
        _snprintf(t, sizeof(t), "Zapped!  %ld m and %lu coins", Dist / FX / 10, Coins_);
        FontDraw(s, MetroFont(34), p.left + 116, p.top + 60, t, RGB(255, 255, 255) | 0xFF000000);
        _snprintf(t, sizeof(t), "Best: %lu m.   Space or click to fly again, Esc for the menu.", Best);
        FontDraw(s, Apxw.FontUi, p.left + 118, p.top + 100, t, RGB(255, 235, 200) | 0xFF000000);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (!Playing) { RECT b = MakeRect(c.left + 116, c.top + 260, 220, 60); return PtInRect(&b, x, y) ? ID_PLAY : 0; }
    return ID_FIELD;
}
static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id == ID_PLAY || (Dead && ShTicks() - DeadAt > 600)) Start();
    ShWantFrames();
    ShInvalidateWindow(w);
}
static VOID Drag(PSHWINDOW w, int id, LONG x, LONG y, DRAG_PHASE Phase)
{
    UNREFERENCED_PARAMETER(w); UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y);
    if (Playing && !Dead) Thrust = Phase != DRAG_END;
}
static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (!k->Up && MetroKey(w, k)) return;
    if (k->Code == 0x39) {                          /* Space: fly while it's held */
        if (!k->Up && (!Playing || (Dead && ShTicks() - DeadAt > 600))) { Start(); Thrust = TRUE; }
        else if (Playing && !Dead) Thrust = !k->Up;
    }
    if (!k->Up && k->Code == 0x01 && !k->E0) { if (Playing) Playing = FALSE; else { MetroClose(w); return; } }
    ShWantFrames();
    ShInvalidateWindow(w);
}
static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (!w->Open || w->Minimized || !Playing) return;
    ULONGLONG now = ShTicks();
    int n = 0;
    while (StepAt + 16 <= now && n < 6) { StepAt += 16; if (!Dead) Step(); n++; }
    if (StepAt + 100 < now) StepAt = now;
    ShWantFrames();
    ShInvalidateWindow(w);
}
static VOID Opened(PSHWINDOW w) { Playing = FALSE; MetroOpened(w); }

VOID SkyDashInitialize(VOID)
{
    SHWINDOW *w = &SkyDashWindow;
    MetroInitWindow(w, "Sky Dash", StoreIcons.SkyDash16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Drag = Drag; w->Key = Key; w->Tick = Tick; w->Opened = Opened;
    w->QueryClose = MetroQueryClose;
    w->WantKeyUp = TRUE;
    ShRegisterWindow(w);
}
