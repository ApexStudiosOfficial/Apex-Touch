/*
 * weather8.c - Apex Weather, ApexOS Touch's: Windows 8's weather app's way, ApexOS's own drawing
 *
 * Full screen over a picture of the sky as it is (sun, clouds, rain, snow, a starry night): the
 * place in big light letters, the temperature huge, what it's like, then the days ahead as a row of
 * panels you scroll along sideways (the wheel, or the arrow keys), then the hours, then each
 * month's averages. A right-click brings up the app bar: Places (eight to choose from), °F or °C,
 * and Refresh. Its tile on Start is live: the temperature and the sky.
 *
 * ApexOS has no weather service to ask, so the forecasts are made up from each place's usual
 * weather for the time of year (the same all day, different each day); the page says so.
 */
#include "shell.h"

SHWINDOW WeatherWindow;

typedef struct { PCSTR Name, Region; SHORT Avg[12]; UCHAR Wet[12]; } PLACE;     /* monthly average highs (°F), chance of a wet day (%) */
static const PLACE Places[] = {
    { "Seattle", "Washington, United States", { 47, 50, 54, 58, 65, 70, 76, 77, 71, 60, 51, 46 }, { 60, 55, 55, 45, 35, 30, 15, 15, 25, 45, 60, 60 } },
    { "New York", "New York, United States", { 39, 42, 50, 61, 71, 80, 85, 83, 76, 65, 54, 44 }, { 35, 35, 38, 38, 38, 35, 33, 33, 30, 30, 33, 35 } },
    { "Chicago", "Illinois, United States", { 31, 35, 46, 59, 70, 80, 84, 82, 75, 62, 48, 36 }, { 35, 33, 38, 40, 40, 35, 33, 30, 30, 33, 35, 35 } },
    { "Miami", "Florida, United States", { 76, 78, 80, 83, 87, 89, 91, 91, 89, 86, 82, 78 }, { 20, 18, 20, 20, 35, 55, 55, 60, 60, 45, 25, 20 } },
    { "London", "England, United Kingdom", { 47, 48, 53, 58, 64, 70, 74, 73, 67, 59, 52, 47 }, { 50, 45, 42, 40, 40, 35, 35, 38, 40, 48, 50, 50 } },
    { "Paris", "Ile-de-France, France", { 45, 48, 55, 61, 68, 73, 77, 77, 70, 61, 51, 46 }, { 45, 40, 40, 38, 40, 35, 30, 30, 32, 40, 45, 45 } },
    { "Tokyo", "Japan", { 50, 51, 57, 66, 73, 77, 84, 87, 80, 71, 63, 54 }, { 15, 20, 30, 35, 40, 50, 45, 35, 45, 40, 30, 15 } },
    { "Sydney", "New South Wales, Australia", { 79, 79, 77, 73, 68, 64, 63, 65, 70, 72, 75, 77 }, { 40, 42, 45, 40, 40, 40, 35, 30, 30, 35, 38, 38 } },
};
#define NPLACES ((int)ARRAYSIZE(Places))
enum { SKY_SUN, SKY_PART, SKY_CLOUD, SKY_RAIN, SKY_SNOW, SKY_NIGHT, SKY_COUNT };
static PCSTR const SkyNames[SKY_COUNT] = { "Sunny", "Partly Cloudy", "Cloudy", "Rain", "Snow", "Clear" };
static PCWSTR const SkyFiles[SKY_COUNT] = { L"WXSUN", L"WXPART", L"WXCLOUD", L"WXRAIN", L"WXSNOW", L"WXNIGHT" };
static PAPXIMAGE SkyPics[SKY_COUNT];

static int Place, PickPlace = -1;               /* PickPlace >= 0: the places list is open */
static BOOLEAN Celsius, BarUp;
static LONG ScrollX, ContentW;
static ULONGLONG PageAt, BarAt;
enum { ID_BAR = EL_FIRST, ID_PLACE = 100, ID_UNITS = 30, ID_REFRESH, ID_PLACES, ID_PICK = 200 };
static const METRO_BUTTON Bar[] = { { "Places", MG_PLACE, ID_PLACES, FALSE }, { "Change to °C", MG_SETTINGS, ID_UNITS, TRUE }, { "Refresh", MG_REFRESH, ID_REFRESH, TRUE } };

/* ------------------------------------------------------------ the made-up forecast */
typedef struct { int Hi, Lo, Sky, Wind, Humid; } DAYWX;
static VOID Today(TIME_FIELDS *t) { if (!HalQueryRealTimeClock(t)) { memset(t, 0, sizeof(*t)); t->Year = 2013; t->Month = 6; t->Day = 1; t->Hour = 12; } }
static ULONG DayNumber(int Y, int M, int D) { static const int cum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 }; return (ULONG)(Y * 365 + Y / 4 + cum[(M - 1) % 12] + D); }
static VOID DayWeather(int P, ULONG Day, int Month, DAYWX *o)
{
    ULONG seed = Day * 2654435761u ^ (ULONG)P * 40503u;
    StoreRand(&seed); StoreRand(&seed);
    int avg = Places[P].Avg[(Month - 1) % 12], wet = Places[P].Wet[(Month - 1) % 12];
    o->Hi = avg + (int)(StoreRand(&seed) % 15) - 7;
    o->Lo = o->Hi - 9 - (int)(StoreRand(&seed) % 8);
    int roll = (int)(StoreRand(&seed) % 100);
    o->Sky = roll < wet ? (o->Hi < 36 ? SKY_SNOW : SKY_RAIN) : roll < wet + 18 ? SKY_CLOUD : roll < wet + 40 ? SKY_PART : SKY_SUN;
    o->Wind = 3 + (int)(StoreRand(&seed) % 15);
    o->Humid = 40 + (int)(StoreRand(&seed) % 45) + (o->Sky == SKY_RAIN ? 15 : 0);
    if (o->Humid > 98) o->Humid = 98;
}
static int Deg(int F) { return Celsius ? (F - 32) * 5 / 9 : F; }
static int Now(int P, DAYWX *d, int *Sky)
{
    TIME_FIELDS t;
    Today(&t);
    DayWeather(P, DayNumber(t.Year, t.Month, t.Day), t.Month, d);
    /* through the day: coolest at dawn, warmest mid-afternoon */
    static const SHORT curve[24] = { 20, 15, 10, 6, 3, 0, 2, 12, 28, 45, 60, 74, 86, 95, 100, 98, 90, 78, 64, 52, 42, 34, 28, 24 };
    int temp = d->Lo + (d->Hi - d->Lo) * curve[t.Hour % 24] / 100;
    *Sky = (t.Hour >= 20 || t.Hour < 6) && (d->Sky == SKY_SUN || d->Sky == SKY_PART) ? SKY_NIGHT : d->Sky;
    return temp;
}

VOID WeatherNow(PCHAR Temp, ULONG TS, PCHAR Cond, ULONG CS, PCHAR Plc, ULONG PS)
{
    DAYWX d;
    int sky, t = Now(Place, &d, &sky);
    _snprintf(Temp, TS, "%d°", Deg(t));
    _snprintf(Cond, CS, "%s  %d°/%d°", SkyNames[sky], Deg(d.Hi), Deg(d.Lo));
    _snprintf(Plc, PS, "%s", Places[Place].Name);
}

/* ------------------------------------------------------------ painting */
static VOID SkyGlyph(PSURFACE s, int sky, LONG x, LONG y, LONG r, ULONG c)
{
    ULONG sun = RGB(255, 210, 60) | 0xFF000000;
    if (sky == SKY_SUN || sky == SKY_PART) {
        GdiRoundRect(s, MakeRect(x - r / 2, y - r / 2, r, r), r / 2, sun, sun);
        for (int k = 0; k < 8; k++) {
            static const SHORT dx[8] = { 0, 7, 10, 7, 0, -7, -7, -10 }, dy[8] = { -10, -7, 0, 7, 10, 7, -7, 0 };
            GdiLine(s, x + dx[k] * r / 14, y + dy[k] * r / 14, x + dx[k] * r / 10, y + dy[k] * r / 10, sun);
        }
    }
    if (sky == SKY_NIGHT) { GdiRoundRect(s, MakeRect(x - r / 2, y - r / 2, r, r), r / 2, RGB(240, 240, 220), RGB(240, 240, 220)); GdiRoundRect(s, MakeRect(x - r / 4, y - r / 2 - 2, r, r), r / 2, ARGB(255, 30, 40, 70), ARGB(255, 30, 40, 70)); }
    if (sky != SKY_SUN && sky != SKY_NIGHT) {
        LONG cx = x + (sky == SKY_PART ? r / 3 : 0), cy = y + (sky == SKY_PART ? r / 4 : 0);
        GdiRoundRect(s, MakeRect(cx - r * 2 / 3, cy - r / 6, r * 4 / 3, r / 2), r / 4, c, c);
        GdiRoundRect(s, MakeRect(cx - r / 3, cy - r / 2, r * 2 / 3, r * 2 / 3), r / 3, c, c);
        if (sky == SKY_RAIN) for (int k = 0; k < 3; k++) GdiLine(s, cx - r / 3 + k * r / 3, cy + r / 2, cx - r / 3 + k * r / 3 - 3, cy + r / 2 + 8, RGB(140, 190, 255) | 0xFF000000);
        if (sky == SKY_SNOW) for (int k = 0; k < 3; k++) GdiRoundRect(s, MakeRect(cx - r / 3 + k * r / 3 - 2, cy + r / 2 + 2, 4, 4), 2, c, c);
    }
}

static VOID Panel(PSURFACE s, RECT r) { GdiFillRect(s, r, ARGB(110, 0, 0, 0)); }

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    DAYWX d;
    int sky, temp = Now(Place, &d, &sky);
    if (!SkyPics[sky]) { WCHAR p[48]; _snwprintf(p, 48, L"\\SystemRoot\\APPS\\%s.JPG", SkyFiles[sky]); SkyPics[sky] = StoreLoadPicture(p, 1024, 768); }
    if (SkyPics[sky]) GdiDrawImageScaled(s, SkyPics[sky], c, 255); else GdiFillRect(s, c, RGB(38, 114, 236));
    GdiGradientRect(s, MakeRect(c.left, c.top, c.right - c.left, 220), ARGB(90, 0, 0, 0), ARGB(0, 0, 0, 0));
    ULONG white = RGB(255, 255, 255) | 0xFF000000, soft = ARGB(220, 255, 255, 255);
    LONG e0 = MetroEnter(PageAt, 0);
    LONG x = c.left + 116 - ScrollX;
    RECT keep = s->Clip;
    /* the place, and now */
    FontDraw(s, MetroFont(42), x + e0 / 2, c.top + 80, Places[Place].Name, white);
    FontDraw(s, Apxw.FontUi, x + e0 / 2 + 2, c.top + 104, Places[Place].Region, soft);
    CHAR t[64];
    LONG e1 = MetroEnter(PageAt, 1);
    _snprintf(t, sizeof(t), "%d°", Deg(temp));
    FontDraw(s, MetroFont(120), x + e1, c.top + 250, t, white);
    LONG tw = FontMeasure(MetroFont(120), t);
    SkyGlyph(s, sky, x + e1 + tw + 60, c.top + 190, 56, white);
    FontDraw(s, MetroFont(28), x + e1, c.top + 292, SkyNames[sky], white);
    _snprintf(t, sizeof(t), "Today: %d° / %d°", Deg(d.Hi), Deg(d.Lo));
    FontDraw(s, Apxw.FontUi, x + e1 + 2, c.top + 320, t, soft);
    _snprintf(t, sizeof(t), "Feels like %d°", Deg(temp + (d.Humid > 70 && temp > 75 ? 4 : d.Wind > 12 && temp < 50 ? -5 : 0)));
    FontDraw(s, Apxw.FontUi, x + e1 + 2, c.top + 344, t, soft);
    _snprintf(t, sizeof(t), "Wind %d %s    Humidity %d%%", Celsius ? d.Wind * 16 / 10 : d.Wind, Celsius ? "km/h" : "mph", d.Humid);
    FontDraw(s, Apxw.FontUi, x + e1 + 2, c.top + 368, t, soft);
    /* the days ahead */
    LONG dx = x + 420 + MetroEnter(PageAt, 2), dy = c.top + 140;
    FontDraw(s, MetroFont(24), dx, dy - 12, "Daily forecast", white);
    TIME_FIELDS tf;
    Today(&tf);
    ULONG day0 = DayNumber(tf.Year, tf.Month, tf.Day);
    static PCSTR const dn[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    for (int k = 0; k < 10; k++) {
        RECT r = MakeRect(dx + k * 128, dy, 120, 250);
        if (r.right < c.left || r.left > c.right) continue;
        Panel(s, r);
        DAYWX f;
        int fm = tf.Month, fd = tf.Day + k;            /* the date k days on, across the month's end */
        for (;;) {
            static const int ml[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
            int n = ml[(fm - 1) % 12] + (fm == 2 && tf.Year % 4 == 0);
            if (fd <= n) break;
            fd -= n; fm = fm % 12 + 1;
        }
        DayWeather(Place, day0 + (ULONG)k, fm, &f);
        FontDraw(s, MetroFont(22), r.left + 12, r.top + 36, k == 0 ? "Today" : dn[((tf.Weekday % 7) + k) % 7], white);
        _snprintf(t, sizeof(t), "%d/%d", fm, fd);
        FontDraw(s, Apxw.FontSmall, r.left + 12, r.top + 56, t, soft);
        SkyGlyph(s, f.Sky, r.left + 60, r.top + 106, 40, white);
        _snprintf(t, sizeof(t), "%d°", Deg(f.Hi));
        FontDraw(s, MetroFont(30), r.left + 12, r.top + 178, t, white);
        _snprintf(t, sizeof(t), "%d°", Deg(f.Lo));
        FontDraw(s, MetroFont(20), r.left + 70, r.top + 178, t, soft);
        FontDrawFit(s, Apxw.FontSmall, r.left + 12, r.top + 204, SkyNames[f.Sky], soft, 100);
        _snprintf(t, sizeof(t), "Rain %d%%", f.Sky == SKY_RAIN ? 60 + f.Humid % 30 : f.Sky == SKY_CLOUD ? 20 : 5);
        FontDraw(s, Apxw.FontSmall, r.left + 12, r.top + 224, t, soft);
    }
    /* the hours */
    LONG hx = dx + 10 * 128 + 60, hy = dy;
    FontDraw(s, MetroFont(24), hx, hy - 12, "Hourly forecast", white);
    static const SHORT curve[24] = { 20, 15, 10, 6, 3, 0, 2, 12, 28, 45, 60, 74, 86, 95, 100, 98, 90, 78, 64, 52, 42, 34, 28, 24 };
    for (int k = 0; k < 12; k++) {
        int hr = (tf.Hour + k) % 24;
        RECT r = MakeRect(hx, hy + k * 34, 340, 32);
        if (r.left > c.right || r.right < c.left) break;
        Panel(s, r);
        _snprintf(t, sizeof(t), "%d %s", hr % 12 ? hr % 12 : 12, hr < 12 ? "AM" : "PM");
        FontDraw(s, Apxw.FontUi, r.left + 10, r.top + 21, t, white);
        int hs = (hr >= 20 || hr < 6) && (d.Sky == SKY_SUN || d.Sky == SKY_PART) ? SKY_NIGHT : d.Sky;
        SkyGlyph(s, hs, r.left + 100, r.top + 16, 18, white);
        _snprintf(t, sizeof(t), "%d°", Deg(d.Lo + (d.Hi - d.Lo) * curve[hr] / 100));
        FontDraw(s, Apxw.FontUiBold, r.left + 150, r.top + 21, t, white);
        FontDraw(s, Apxw.FontSmall, r.left + 200, r.top + 21, SkyNames[hs], soft);
    }
    /* each month's averages */
    LONG mx = hx + 400, my = dy;
    FontDraw(s, MetroFont(24), mx, my - 12, "Historical weather", white);
    RECT ch = MakeRect(mx, my, 520, 300);
    Panel(s, ch);
    static PCSTR const mn[12] = { "J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D" };
    for (int m = 0; m < 12; m++) {
        int a = Places[Place].Avg[m];
        LONG h = (a + 10) * 2, bx = ch.left + 20 + m * 41;
        GdiFillRect(s, MakeRect(bx, ch.bottom - 40 - h, 28, h), m + 1 == tf.Month ? RGB(255, 210, 60) | 0xFF000000 : ARGB(200, 255, 255, 255));
        _snprintf(t, sizeof(t), "%d", Deg(a));
        FontDraw(s, Apxw.FontSmall, bx + 2, ch.bottom - 46 - h, t, white);
        FontDraw(s, Apxw.FontSmall, bx + 9, ch.bottom - 18, mn[m], soft);
    }
    FontDraw(s, Apxw.FontSmall, ch.left + 20, ch.top + 22, "Average highs by month", soft);
    ContentW = mx + 560 + ScrollX - c.left;
    /* the note, and the places list, and the app bar */
    FontDraw(s, Apxw.FontSmall, c.left + 116, c.bottom - 16, "Forecasts are made up from each place's usual weather: ApexOS has no weather service to ask.", ARGB(170, 255, 255, 255));
    GdiSetClip(s, &keep);
    if (PickPlace >= 0) {
        RECT pl = MakeRect(c.left + 116, c.top + 120, 380, 40 + NPLACES * 44);
        GdiFillRect(s, pl, RGB(29, 29, 29) | 0xFF000000);
        FontDraw(s, MetroFont(22), pl.left + 16, pl.top + 30, "Places", white);
        for (int i = 0; i < NPLACES; i++) {
            RECT r = MakeRect(pl.left + 8, pl.top + 40 + i * 44, 364, 42);
            if (w->Hot == ID_PICK + i) GdiFillRect(s, r, ARGB(60, 255, 255, 255));
            if (i == Place) GdiFillRect(s, MakeRect(r.left, r.top, 4, r.bottom - r.top), RGB(38, 114, 236) | 0xFF000000);
            FontDraw(s, Apxw.FontUiBold, r.left + 14, r.top + 18, Places[i].Name, white);
            FontDraw(s, Apxw.FontSmall, r.left + 14, r.top + 34, Places[i].Region, soft);
        }
    }
    if (BarUp) {
        METRO_BUTTON b[3];
        memcpy(b, Bar, sizeof(b));
        b[1].Label = Celsius ? "Change to °F" : "Change to °C";
        MetroAppBar(s, c, b, 3, w->Hot, RGB(25, 70, 150), white, (256 - MetroEase(BarAt, 250)) * 88 / 256);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (PickPlace >= 0) {
        RECT pl = MakeRect(c.left + 116, c.top + 120, 380, 40 + NPLACES * 44);
        for (int i = 0; i < NPLACES; i++) { RECT r = MakeRect(pl.left + 8, pl.top + 40 + i * 44, 364, 42); if (PtInRect(&r, x, y)) return ID_PICK + i; }
        return PtInRect(&pl, x, y) ? -1 : ID_BAR;
    }
    if (BarUp) { int h = MetroAppBarHit(c, Bar, 3, x, y); if (h) return h; }
    return 0;
}

static VOID ShowBar(BOOLEAN On) { BarUp = On; BarAt = ShTicks(); if (ShAnimations) ShWantFrames(); }

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id >= ID_PICK && id < ID_PICK + NPLACES) { Place = id - ID_PICK; PickPlace = -1; ScrollX = 0; PageAt = ShTicks(); }
    else if (id == ID_PLACES) { PickPlace = Place; ShowBar(FALSE); }
    else if (id == ID_UNITS) Celsius = !Celsius;
    else if (id == ID_REFRESH) { PageAt = ShTicks(); ShowBar(FALSE); }
    else { PickPlace = -1; if (BarUp) ShowBar(FALSE); }
    if (ShAnimations) ShWantFrames();
    ShInvalidateWindow(w);
    ShInvalidateStartMenu();                        /* the live tile */
}

static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y) { UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); ShowBar(!BarUp); ShInvalidateWindow(w); }

static VOID Scroll(PSHWINDOW w, LONG d)
{
    RECT c = ShClientRect(w);
    ScrollX = CLAMP(ScrollX + d, 0L, MAX(0L, ContentW - (c.right - c.left) + 40));
    ShInvalidateWindow(w);
}
static VOID Wheel(PSHWINDOW w, LONG Delta) { Scroll(w, -Delta * 2); }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (PickPlace >= 0 || BarUp) { PickPlace = -1; ShowBar(FALSE); ShInvalidateWindow(w); } else MetroClose(w); return; }
    if (k->Code == 0x4D && k->E0) Scroll(w, 200);
    if (k->Code == 0x4B && k->E0) Scroll(w, -200);
    if (k->Code == 0x2C && k->Ctrl) { ShowBar(!BarUp); ShInvalidateWindow(w); }      /* Win8's Win+Z; here Ctrl+Z */
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (w->Open && !w->Minimized && (MetroAnimating(PageAt) || MetroAnimating(BarAt))) { ShWantFrames(); ShInvalidateWindow(w); }
}

static VOID Opened(PSHWINDOW w) { PageAt = ShTicks(); ScrollX = 0; BarUp = FALSE; PickPlace = -1; MetroOpened(w); }

VOID WeatherInitialize(VOID)
{
    SHWINDOW *w = &WeatherWindow;
    MetroInitWindow(w, "Apex Weather", StoreIcons.Weather16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
