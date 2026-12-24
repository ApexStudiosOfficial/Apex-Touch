/*
 * ApexOS Touch: the charms (in the manner of Windows 8 / 8.1), all original drawing.
 *
 * Point at the top or bottom right corner and the five charms - Search, Share, Start, Devices,
 * Settings - slide in over whatever is there, see-through; move down (or up) the edge and the bar
 * turns solid black, with the big clock panel at the bottom left. Win+C shows it at once. Search
 * goes to the Start screen's search, Start to the Start screen; Share, Devices and Settings open
 * a pane that slides in from the right in the Start screen's colour (Win+H, Win+K, Win+I).
 */
#include "apxwin.h"
#include "shell.h"
#include "smint.h"

extern ULONG SmWin8Background(VOID);
extern VOID SmWin8OpenSearch(VOID);
extern BOOLEAN ShStartIsOpen(VOID);

enum { ST_NONE, ST_HINT, ST_BAR, ST_PANE };
enum { PANE_SETTINGS = 1, PANE_DEVICES, PANE_SHARE };
enum { C_SEARCH, C_SHARE, C_START, C_DEVICES, C_SETTINGS, C_COUNT };
enum { EL_CHARM = 1, EL_ITEM = 20, EL_QUICK = 40, EL_PCSET = 60, EL_SLIDER = 61, EL_PANE = 62 };

#define BAR_W   86
#define PANE_W  346

static int State, Pane, Hot, Sel = -1, DevMsg = -1;
static BOOLEAN Leaving, VolOpen;           /* fading away; the volume slider shown in the Settings pane */
static ULONGLONG Since, SolidSince, LeaveSince;
static LONG W_, H_;

static VOID OffsetRect(RECT *r, LONG dx, LONG dy) { r->left += dx; r->right += dx; r->top += dy; r->bottom += dy; }
static ULONGLONG Now(VOID) { return KeQueryTickCount(); }
static LONG Ease(LONG t) { t = CLAMP(t, 0, 256); LONG u = 256 - t; return 256 - u * u / 256 * u / 256; }   /* quick, then settling */
static LONG Prog(ULONGLONG From, LONG Ms) { return ShAnimations ? (LONG)CLAMP((LONG)(Now() - From) * 256 / MAX(Ms, 1), 0, 256) : 256; }
static ULONG A(ULONG c, ULONG a) { return (c & 0xFFFFFF) | ((a > 255 ? 255 : a) << 24); }

static BOOLEAN Usable(VOID) { return ShStyle == STYLE_METRO && !ShSetupMode; }
BOOLEAN ShCharmsActive(VOID) { return State != ST_NONE; }

static RECT BarRect(VOID) { return MakeRect(W_ - BAR_W, 0, BAR_W, H_); }
static RECT PaneRect(VOID) { return MakeRect(W_ - PANE_W, 0, PANE_W, H_); }
static RECT ClockRect(VOID) { return MakeRect(50, H_ - 50 - 140, 470, 140); }
static RECT CharmRect(int i) { LONG h = 86, top = H_ / 2 - C_COUNT * h / 2; return MakeRect(W_ - BAR_W, top + i * h, BAR_W, h); }

static VOID Dirty(VOID)
{
    ShInvalidate(InflateRectR(BarRect(), 2));
    ShInvalidate(PaneRect());
    ShInvalidate(InflateRectR(ClockRect(), 2));
}

/* ------------------------------------------------------------ the glyphs (white, about 28 px) */
static VOID Disc(PSURFACE s, LONG cx, LONG cy, LONG r, LONG th, ULONG c, LONG GapFrom, LONG GapTo)
{
    /* a ring r across the middle, th thick; GapFrom..GapTo (0..360, clockwise from the top) left out */
    LONG ro = (2 * r + 1) * (2 * r + 1), ri = (2 * (r - th) + 1) * (2 * (r - th) + 1);
    for (LONG dy = -r; dy <= r; dy++)
        for (LONG dx = -r; dx <= r; dx++) {
            LONG d = 4 * (dx * dx + dy * dy);
            if (d > ro || (th < r && d < ri)) continue;
            if (GapFrom != GapTo) {
                /* the angle, roughly, in degrees clockwise from the top */
                LONG ax = dx, ay = -dy, ang;
                LONG adx = ax < 0 ? -ax : ax, ady = ay < 0 ? -ay : ay;
                LONG t = adx + ady ? (adx > ady ? 90 - 45 * ady / adx : 45 * adx / MAX(ady, 1)) : 0;
                if (ax >= 0 && ay >= 0) ang = t; else if (ax >= 0) ang = 180 - t; else if (ay < 0) ang = 180 + t; else ang = 360 - t;
                if (ang >= GapFrom && ang < GapTo) continue;
            }
            GdiFillRect(s, MakeRect(cx + dx, cy + dy, 1, 1), c);
        }
}
static VOID Stroke(PSURFACE s, LONG x0, LONG y0, LONG x1, LONG y1, LONG w, ULONG c)
{
    LONG n = MAX(MAX(x1 - x0, x0 - x1), MAX(y1 - y0, y0 - y1));
    if (n < 1) n = 1;
    for (LONG k = 0; k <= n; k++) GdiFillRect(s, MakeRect(x0 + (x1 - x0) * k / n - w / 2, y0 + (y1 - y0) * k / n - w / 2, w, w), c);
}

static VOID Glyph(PSURFACE s, int i, LONG cx, LONG cy, ULONG c, ULONG Alpha)
{
    ULONG k = A(c, Alpha);
    switch (i) {
    case C_SEARCH:                                       /* a magnifier */
        Disc(s, cx - 3, cy - 3, 9, 2, k, 0, 0);
        Stroke(s, cx + 4, cy + 4, cx + 11, cy + 11, 3, k);
        break;
    case C_SHARE:                                        /* a circle coming round to an arrow */
        Disc(s, cx, cy, 11, 2, k, 20, 110);
        for (LONG j = 0; j < 6; j++) GdiFillRect(s, MakeRect(cx + 4 + j, cy - 13 + j, 1, 11 - 2 * j > 0 ? 11 - 2 * j : 1), k);
        break;
    case C_START: {                                      /* ApexOS's mark */
        PAPXIMAGE m = Apxw.Orb ? Apxw.Orb : Apxw.Logo;
        if (m) GdiDrawImageScaled(s, m, MakeRect(cx - 14, cy - 14, 28, 28), Alpha);
        break;
    }
    case C_DEVICES:                                      /* a screen with a smaller one in front */
        GdiRoundFrame(s, MakeRect(cx - 12, cy - 10, 20, 15), 0, k);
        GdiRoundFrame(s, MakeRect(cx - 11, cy - 9, 18, 13), 0, k);
        GdiFillRect(s, MakeRect(cx - 4, cy + 5, 4, 3), k);
        GdiFillRect(s, MakeRect(cx - 7, cy + 8, 10, 2), k);
        GdiFillRect(s, MakeRect(cx + 4, cy - 2, 9, 13), A(RGB(0, 0, 0), Alpha * 3 / 4));
        GdiRoundFrame(s, MakeRect(cx + 4, cy - 2, 9, 13), 0, k);
        GdiRoundFrame(s, MakeRect(cx + 5, cy - 1, 7, 11), 0, k);
        break;
    case C_SETTINGS: {                                   /* a gear */
        Disc(s, cx, cy, 9, 3, k, 0, 0);
        for (int t = 0; t < 8; t++) {
            LONG ax = GdiSin(t * 128) * 11 / 4096, ay = -GdiCos(t * 128) * 11 / 4096;
            GdiFillRect(s, MakeRect(cx + ax - 2, cy + ay - 2, 5, 5), k);
        }
        break;
    }
    }
}
static PCSTR CharmName(int i) { static PCSTR const n[C_COUNT] = { "Search", "Share", "Start", "Devices", "Settings" }; return n[i]; }

/* ------------------------------------------------------------ the clock panel */
static VOID DayDate(PCHAR Day, PCHAR Date, PCHAR Time)
{
    static const PCSTR days[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const PCSTR months[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September",
                                      "October", "November", "December" };
    TIME_FIELDS tf;
    HalQueryRealTimeClock(&tf);
    int y = tf.Year, mo = CLAMP(tf.Month, 1, 12), d = tf.Day;
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int yy = mo < 3 ? y - 1 : y;
    int wd = (yy + yy / 4 - yy / 100 + yy / 400 + t[mo - 1] + d) % 7;
    _snprintf(Day, 16, "%s", days[wd]);
    _snprintf(Date, 24, "%s %d", months[mo - 1], d);
    _snprintf(Time, 8, "%u:%02u", tf.Hour % 12 ? tf.Hour % 12 : 12, tf.Minute);
}

static PAPXFONT BigClock, BigDate;
static BOOLEAN FontsTried;
static VOID LoadFonts(VOID)
{
    if (FontsTried) return;
    FontsTried = TRUE;
    BigClock = FontLoadFile(L"\\SystemRoot\\FONTS\\APXLARGE.FNT");      /* the 48 px light face */
    BigDate = NULL;
}

static VOID PaintClock(PSURFACE s, LONG e)
{
    RECT r = ClockRect();
    LONG dx = -(256 - e) * 60 / 256;                     /* in from the left, settling */
    OffsetRect(&r, dx, 0);
    ULONG a = e ? 255 : 0;
    OffsetRect(&r, -(256 - e) * (r.right + 10) / 256 - dx, 0);   /* slides in from the left edge (no fading) */
    GdiFillRect(s, r, A(RGB(17, 17, 17), 240));
    LoadFonts();
    CHAR day[16], date[24], tm[8];
    DayDate(day, date, tm);
    /* the network (bars) at the left */
    for (int i = 0; i < 4; i++) GdiFillRect(s, MakeRect(r.left + 28 + i * 7, r.bottom - 44 - i * 6, 5, 8 + i * 6), A(RGB(255, 255, 255), a));
    PAPXFONT f = BigClock ? BigClock : Apxw.FontDisplay;
    LONG tx = r.left + 84;
    LONG tw = FontDraw(s, f, tx, r.top + 92, tm, A(RGB(255, 255, 255), a));
    FontDraw(s, Apxw.FontDisplay, tx + tw + 26, r.top + 62, day, A(RGB(255, 255, 255), a));
    FontDraw(s, Apxw.FontDisplay, tx + tw + 26, r.top + 94, date, A(RGB(255, 255, 255), a));
}

/* ------------------------------------------------------------ the bar */
static VOID PaintBar(PSURFACE s)
{
    LONG solid = State == ST_BAR ? Ease(Prog(SolidSince, 180)) : 0;
    LONG out = Leaving ? 256 - Ease(Prog(LeaveSince, 160)) : 256;
    RECT b = BarRect();
    if (solid) { LONG bx = (256 - solid * out / 256) * BAR_W / 256; b.left += bx; b.right += bx; GdiFillRect(s, b, RGB(17, 17, 17) | 0xFF000000); }   /* slides in (no fading) */
    for (int i = 0; i < C_COUNT; i++) {
        /* each charm slides in from the edge, a moment after the one before (from the corner pointed at) */
        int order = i;
        LONG e = Ease(Prog(Since + order * 22, 260)) * out / 256;
        RECT c = CharmRect(i);
        LONG dx = (256 - e) * 46 / 256;
        ULONG a = e ? 255 : 0;                       /* slides, never fades */
        LONG bx = State == ST_BAR ? (256 - solid * out / 256) * BAR_W / 256 : 0;
        dx += bx;
        BOOLEAN hot = Hot == EL_CHARM + i || Sel == i;
        if (State == ST_BAR && hot) GdiFillRect(s, c, A(RGB(255, 255, 255), a * 40 / 255));
        if (i == C_START && State == ST_BAR && solid) {     /* the Start charm: a square of the accent behind it */
            RECT q = MakeRect(c.left + BAR_W / 2 - 22 + dx, c.top + 10, 44, 44);
            GdiFillRect(s, q, A(ShColors.Accent, 255));
        }
        Glyph(s, i, c.left + BAR_W / 2 + dx, c.top + 32, RGB(255, 255, 255), a);
        if (State == ST_BAR) {
            PCSTR n = CharmName(i);
            LONG w = FontMeasure(Apxw.FontUi, n);
            FontDraw(s, Apxw.FontUi, c.left + BAR_W / 2 - w / 2 + dx, c.top + 72, n, RGB(255, 255, 255) | 0xFF000000);
        }
    }
    if (State == ST_BAR) PaintClock(s, Ease(Prog(SolidSince + 40, 300)) * out / 256);
}

/* ------------------------------------------------------------ the panes */
typedef struct { PCSTR Text, Sub; } ITEM;
static const ITEM SettingsItems[] = { { "Control Panel", NULL }, { "Personalization", NULL }, { "PC info", NULL }, { "Help", NULL } };
static const ITEM DeviceItems[] = { { "Play", "Stream to a device" }, { "Print", "Send to a printer" }, { "Project", "Show on a second screen" } };
static int ItemCount(VOID) { return Pane == PANE_SETTINGS ? 4 : Pane == PANE_DEVICES ? 3 : 0; }
static RECT ItemRect(int i) { RECT p = PaneRect(); return MakeRect(p.left + 24, p.top + 132 + i * (Pane == PANE_DEVICES ? 64 : 44), PANE_W - 48, Pane == PANE_DEVICES ? 58 : 40); }
static RECT QuickRect(int i) { RECT p = PaneRect(); LONG w = (PANE_W - 48) / 3; return MakeRect(p.left + 24 + (i % 3) * w, p.bottom - 230 + (i / 3) * 86, w, 80); }
static RECT PcSetRect(VOID) { RECT p = PaneRect(); return MakeRect(p.left + 24, p.bottom - 52, PANE_W - 48, 32); }
static RECT SliderRect(VOID) { RECT p = PaneRect(); return MakeRect(p.left + 40, p.bottom - 290, PANE_W - 80, 24); }
static PCSTR QuickName(int i) { static PCSTR const n[6] = { "Network", "Volume", "Brightness", "Notifications", "Power", "Keyboard" }; return n[i]; }

static BOOLEAN PaneDark(VOID)
{
    ULONG b = SmWin8Background();
    return (GetR(b) * 30 + GetG(b) * 59 + GetB(b) * 11) / 100 < 150;
}

static VOID QuickGlyph(PSURFACE s, int i, LONG cx, LONG cy, ULONG k)
{
    switch (i) {
    case 0: for (int j = 0; j < 4; j++) GdiFillRect(s, MakeRect(cx - 12 + j * 7, cy + 6 - j * 5, 5, 6 + j * 5), k); break;
    case 1:                                              /* a speaker and its waves */
        GdiFillRect(s, MakeRect(cx - 12, cy - 4, 6, 9), k);
        for (int j = 0; j < 6; j++) GdiFillRect(s, MakeRect(cx - 6 + j, cy - 4 - j, 1, 9 + 2 * j), k);
        if (ShGetVolume()) {                             /* two waves, ) ) */
            Stroke(s, cx + 3, cy - 4, cx + 5, cy, 2, k); Stroke(s, cx + 5, cy, cx + 3, cy + 4, 2, k);
            Stroke(s, cx + 7, cy - 8, cx + 10, cy, 2, k); Stroke(s, cx + 10, cy, cx + 7, cy + 8, 2, k);
        }
        break;
    case 2: Disc(s, cx, cy, 6, 6, k, 0, 0); for (int t = 0; t < 8; t++) GdiFillRect(s, MakeRect(cx + GdiSin(t * 128) * 11 / 4096 - 1, cy - GdiCos(t * 128) * 11 / 4096 - 1, 3, 3), k); break;
    case 3: GdiRoundFrame(s, MakeRect(cx - 10, cy - 9, 20, 15), 0, k); Stroke(s, cx - 4, cy + 6, cx - 7, cy + 11, 2, k); if (ShFocusAssist) Stroke(s, cx - 12, cy - 11, cx + 12, cy + 11, 2, k); break;
    case 4: Disc(s, cx, cy + 1, 10, 2, k, 320, 360); Disc(s, cx, cy + 1, 10, 2, k, 0, 40); GdiFillRect(s, MakeRect(cx - 1, cy - 12, 3, 12), k); break;
    case 5: GdiRoundFrame(s, MakeRect(cx - 14, cy - 8, 28, 16), 0, k); for (int j = 0; j < 5; j++) GdiFillRect(s, MakeRect(cx - 11 + j * 5, cy - 5, 3, 3), k); GdiFillRect(s, MakeRect(cx - 7, cy + 2, 14, 2), k); break;
    }
}

static VOID PaintPane(PSURFACE s)
{
    LONG out = Leaving ? 256 - Ease(Prog(LeaveSince, 160)) : 256;
    LONG e = Ease(Prog(Since, 300));
    RECT p = PaneRect();
    LONG dx = (256 - e * out / 256) * PANE_W / 256;
    OffsetRect(&p, dx, 0);
    ULONG back = SmWin8Background();
    BOOLEAN dark = PaneDark();
    ULONG ink = dark ? RGB(255, 255, 255) : RGB(24, 24, 28), dim = dark ? RGB(200, 200, 210) : RGB(90, 90, 100);
    GdiFillRect(s, p, back | 0xFF000000);
    GdiFillRect(s, MakeRect(p.left, p.top, 1, H_), A(RGB(0, 0, 0), 60));
    /* the heading, with a back arrow in a circle */
    LONG hx = p.left + 24;
    Disc(s, hx + 14, p.top + 64, 14, 2, ink, 0, 0);
    Stroke(s, hx + 7, p.top + 64, hx + 21, p.top + 64, 2, ink);
    Stroke(s, hx + 7, p.top + 64, hx + 13, p.top + 58, 2, ink);
    Stroke(s, hx + 7, p.top + 64, hx + 13, p.top + 70, 2, ink);
    PCSTR title = Pane == PANE_SETTINGS ? "Settings" : Pane == PANE_DEVICES ? "Devices" : "Share";
    FontDraw(s, Apxw.FontDisplay, hx + 44, p.top + 74, title, ink);
    if (Pane == PANE_SETTINGS) FontDraw(s, Apxw.FontUi, hx, p.top + 112, ShStartIsOpen() ? "Start" : "Desktop", dim);
    /* the items: each slides in a little after the last, as Windows 8's panes filled in */
    for (int i = 0; i < ItemCount(); i++) {
        LONG ei = Ease(Prog(Since + 80 + i * 40, 320));
        RECT r = ItemRect(i);
        OffsetRect(&r, dx + (256 - ei) * 40 / 256, 0);
        ULONG a = 255;
        if (Hot == EL_ITEM + i || Sel == i) GdiFillRect(s, r, A(dark ? RGB(255, 255, 255) : RGB(0, 0, 0), a * 30 / 255));
        const ITEM *it = Pane == PANE_SETTINGS ? &SettingsItems[i] : &DeviceItems[i];
        FontDraw(s, Pane == PANE_DEVICES ? Apxw.FontDisplay : Apxw.FontUi, r.left + 8, r.top + (Pane == PANE_DEVICES ? 30 : 26), it->Text, A(ink, a));
        if (it->Sub) FontDraw(s, Apxw.FontSmall, r.left + 9, r.top + 50, it->Sub, A(dim, a));
    }
    if (Pane == PANE_DEVICES && DevMsg >= 0) {
        static PCSTR const msg[3] = { "You don't have any devices that can play from the desktop.",
                                      "Open a program, then print from its File menu.", "You don't have a second screen connected." };
        RECT r = ItemRect(3);
        OffsetRect(&r, dx, 10);
        ShDrawWrapped(s, Apxw.FontUi, r.left + 8, r.top + 18, r.right - r.left - 16, msg[DevMsg], dim, 4);
    }
    if (Pane == PANE_SHARE) {
        LONG ei = Ease(Prog(Since + 80, 320));
        RECT r = MakeRect(p.left + 32 + (256 - ei) * 40 / 256, p.top + 140, p.right - 24, p.top + 240);
        ShDrawWrapped(s, Apxw.FontUi, r.left, r.top + 18, r.right - r.left - 8, "Nothing can be shared from the desktop. Open a picture or a page, and share it from there.", A(ink, 255), 5);
    }
    if (Pane == PANE_SETTINGS) {
        LONG eq = Ease(Prog(Since + 160, 340));
        ULONG a = 255;
        for (int i = 0; i < 6; i++) {
            RECT q = QuickRect(i);
            OffsetRect(&q, dx + (256 - eq) * 30 / 256, 0);
            BOOLEAN off = i == 2;                                 /* no brightness control on this PC */
            if (Hot == EL_QUICK + i && !off) GdiFillRect(s, q, A(dark ? RGB(255, 255, 255) : RGB(0, 0, 0), a * 30 / 255));
            ULONG k = A(off ? dim : ink, off ? a / 2 : a);
            QuickGlyph(s, i, (q.left + q.right) / 2, q.top + 28, k);
            CHAR t[24];
            if (i == 1) _snprintf(t, sizeof(t), "%u", ShGetVolume());
            else if (i == 3) _snprintf(t, sizeof(t), "%s", ShFocusAssist ? "Hidden" : "On");
            else if (i == 5) _snprintf(t, sizeof(t), "ENG");
            else _snprintf(t, sizeof(t), "%s", QuickName(i));
            LONG w = FontMeasure(Apxw.FontSmall, t);
            FontDraw(s, Apxw.FontSmall, (q.left + q.right) / 2 - w / 2, q.top + 64, t, k);
        }
        if (VolOpen) {                                            /* the volume, as a slider over the icons */
            RECT sl = SliderRect();
            OffsetRect(&sl, dx, 0);
            GdiFillRect(s, MakeRect(sl.left, sl.top + 10, sl.right - sl.left, 4), A(dim, a));
            LONG fx = sl.left + (sl.right - sl.left) * (LONG)ShGetVolume() / 100;
            GdiFillRect(s, MakeRect(sl.left, sl.top + 10, fx - sl.left, 4), A(ShColors.Accent, a));
            GdiFillRect(s, MakeRect(fx - 5, sl.top, 10, 24), A(ink, a));
        }
        RECT pc = PcSetRect();
        OffsetRect(&pc, dx, 0);
        if (Hot == EL_PCSET) GdiFillRect(s, pc, A(dark ? RGB(255, 255, 255) : RGB(0, 0, 0), a * 30 / 255));
        FontDraw(s, Apxw.FontUi, pc.left + 8, pc.top + 22, "Change PC settings", A(ink, a));
    }
}

VOID ShCharmsPaint(PSURFACE s)
{
    if (!State) return;
    W_ = Apxw.Width; H_ = Apxw.Height;
    if (State == ST_PANE) PaintPane(s); else PaintBar(s);
}

/* ------------------------------------------------------------ opening and closing */
static VOID Go(int St)
{
    Dirty();
    W_ = Apxw.Width; H_ = Apxw.Height;
    if (St != ST_BAR || State != ST_HINT) Since = Now();          /* the hint's icons stay where they are as it turns solid */
    if (St == ST_BAR) SolidSince = Now();
    State = St;
    Leaving = FALSE;
    Hot = 0;
    Dirty();
    ShWantFrames();
}

VOID ShCharmsClose(VOID)
{
    if (!State || Leaving) return;
    Leaving = TRUE;
    LeaveSince = Now();
    Sel = -1;
    ShWantFrames();
}

static VOID OpenPane(int P)
{
    Pane = P;
    VolOpen = FALSE;
    DevMsg = -1;
    Sel = -1;
    Go(ST_PANE);
}

/* Win+C (0), Win+I (1), Win+K (2), Win+H (3), Win+Q (4) */
VOID ShCharmsShow(int What)
{
    if (!Usable()) return;
    switch (What) {
    case 0: if (State == ST_BAR && !Leaving) ShCharmsClose(); else { Sel = C_START; Go(ST_BAR); } break;
    case 1: OpenPane(PANE_SETTINGS); break;
    case 2: OpenPane(PANE_DEVICES); break;
    case 3: OpenPane(PANE_SHARE); break;
    case 4: State = ST_NONE; Dirty(); SmWin8OpenSearch(); break;
    }
}

/* the pointer: the corners bring the charms in, the edge makes them solid, leaving puts them away */
VOID ShCharmsMouse(LONG x, LONG y)
{
    if (!Usable()) return;
    W_ = Apxw.Width; H_ = Apxw.Height;
    BOOLEAN corner = x >= W_ - 2 && (y <= 2 || y >= H_ - 3);
    if (State == ST_NONE || Leaving) { if (corner) Go(ST_HINT); return; }
    if (State == ST_HINT) {
        if (x >= W_ - BAR_W && y > 24 && y < H_ - 24) Go(ST_BAR);
        else if (x < W_ - BAR_W - 20) ShCharmsClose();
    } else if (State == ST_BAR) {
        if (x < W_ - BAR_W - 40 && Sel < 0) ShCharmsClose();
    }
}

BOOLEAN ShCharmsTick(VOID)
{
    if (!State) return FALSE;
    if (Leaving && Prog(LeaveSince, 160) >= 256) { Dirty(); State = ST_NONE; Leaving = FALSE; Pane = 0; return FALSE; }
    BOOLEAN moving = Leaving || Prog(Since, 600) < 256 || (State == ST_BAR && Prog(SolidSince, 400) < 256);
    static ULONGLONG lastMinute;
    if (State == ST_BAR && Now() - lastMinute > 1000) { lastMinute = Now(); ShInvalidate(InflateRectR(ClockRect(), 2)); }
    if (moving) Dirty();
    return moving;
}

int ShCharmsHitTest(LONG x, LONG y)
{
    if (!State || Leaving) return -1;
    if (State == ST_PANE) {
        RECT p = PaneRect();
        if (!PtInRect(&p, x, y)) return -1;
        for (int i = 0; i < ItemCount(); i++) { RECT r = ItemRect(i); if (PtInRect(&r, x, y)) return EL_ITEM + i; }
        if (Pane == PANE_SETTINGS) {
            if (VolOpen) { RECT sl = InflateRectR(SliderRect(), 6); if (PtInRect(&sl, x, y)) return EL_SLIDER; }
            for (int i = 0; i < 6; i++) { RECT q = QuickRect(i); if (PtInRect(&q, x, y)) return EL_QUICK + i; }
            RECT pc = PcSetRect();
            if (PtInRect(&pc, x, y)) return EL_PCSET;
        }
        RECT back = MakeRect(p.left + 20, p.top + 44, 40, 40);
        if (PtInRect(&back, x, y)) return EL_PANE;
        return 0;
    }
    RECT b = BarRect();
    if (!PtInRect(&b, x, y)) return -1;
    for (int i = 0; i < C_COUNT; i++) { RECT c = CharmRect(i); if (PtInRect(&c, x, y)) return EL_CHARM + i; }
    return 0;
}

VOID ShCharmsHover(int El)
{
    if (!State || El == Hot) return;
    Hot = El;
    if (State == ST_HINT && El >= EL_CHARM && El < EL_CHARM + C_COUNT) Go(ST_BAR);
    Dirty();
}

static VOID Charm(int i, LONG x, LONG y)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y);
    switch (i) {
    case C_SEARCH: ShCharmsShow(4); break;
    case C_SHARE: OpenPane(PANE_SHARE); break;
    case C_START: State = ST_NONE; Dirty(); if (ShStartIsOpen()) ShCloseStartMenu(); else ShShowStartScreen(); break;
    case C_DEVICES: OpenPane(PANE_DEVICES); break;
    case C_SETTINGS: OpenPane(PANE_SETTINGS); break;
    }
}

static VOID Launch(PCSTR Exe)
{
    const SH_PROGRAM *p = ShFindProgram(Exe);
    if (p) ShLaunchProgram(p);
}

static VOID Volume(LONG x)
{
    RECT sl = SliderRect();
    ShSetVolume((ULONG)CLAMP((x - sl.left) * 100 / MAX(sl.right - sl.left, 1), 0, 100));
    ShVolumeChanged();
    Dirty();
}

VOID ShCharmsClick(int El, LONG x, LONG y)
{
    if (El >= EL_CHARM && El < EL_CHARM + C_COUNT) { Charm(El - EL_CHARM, x, y); return; }
    if (El == EL_PANE) { Pane = 0; Since = Now(); SolidSince = Now(); State = ST_BAR; Dirty(); ShWantFrames(); return; }   /* back: to the charms */
    if (El == EL_SLIDER) { Volume(x); return; }
    if (El >= EL_ITEM && El < EL_ITEM + 8) {
        int i = El - EL_ITEM;
        if (Pane == PANE_SETTINGS) {
            ShCharmsClose();
            ShCloseStartMenu();
            if (i == 0) { ShOpenWindow(&ControlPanelWindow); ShBringToFront(&ControlPanelWindow); }
            else if (i == 1) { ShOpenWindow(&PersonalizeWindow); ShBringToFront(&PersonalizeWindow); }
            else if (i == 2) Launch("sysdm.cpl");
            else Launch("winhelp.exe");
        } else if (Pane == PANE_DEVICES) { DevMsg = i; Dirty(); }
        return;
    }
    if (El >= EL_QUICK && El < EL_QUICK + 6) {
        switch (El - EL_QUICK) {
        case 0: ShCharmsClose(); ShShowNetworkChooser(); break;
        case 1: VolOpen = !VolOpen; Dirty(); break;
        case 3: ShFocusAssist = !ShFocusAssist; ShSaveSettings(); Dirty(); break;
        case 4: { RECT q = QuickRect(4); ShCharmsClose(); SmPowerMenu(q.left, q.top - 4); break; }
        default: break;
        }
        return;
    }
    if (El == EL_PCSET) { ShCharmsClose(); ShCloseStartMenu(); ShOpenWindow(&PcSettingsWindow); }
}

VOID ShCharmsDrag(LONG x) { if (State == ST_PANE && VolOpen) Volume(x); }

/* Esc puts them away; up, down and Enter go through the charms (or the pane's items) */
BOOLEAN ShCharmsKey(UCHAR Code, BOOLEAN E0)
{
    if (!State || Leaving) return FALSE;
    if (Code == 0x01 && !E0) { if (State == ST_PANE) { Pane = 0; State = ST_NONE; Dirty(); } else ShCharmsClose(); return TRUE; }
    int n = State == ST_PANE ? ItemCount() : C_COUNT;
    if (E0 && (Code == 0x48 || Code == 0x50) && n) {
        if (State == ST_HINT) Go(ST_BAR);
        Sel = Sel < 0 ? (Code == 0x50 ? 0 : n - 1) : (Sel + (Code == 0x50 ? 1 : n - 1)) % n;
        Dirty();
        return TRUE;
    }
    if (Code == 0x1C && !E0 && Sel >= 0) {
        if (State == ST_PANE) ShCharmsClick(EL_ITEM + Sel, 0, 0);
        else Charm(Sel, 0, 0);
        return TRUE;
    }
    return FALSE;
}
