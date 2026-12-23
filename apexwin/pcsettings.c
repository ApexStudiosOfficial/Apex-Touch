/*
 * pcsettings.c - ApexOS Touch: PC settings, Windows 8's full-screen settings app
 *
 * The whole screen, over the taskbar: "PC settings" and the categories down the left on the Start screen's colour,
 * the chosen category's page on white to the right - headings, On/Off switches, swatches and buttons, flat and
 * square, as Windows 8's Metro apps were. Everything here is a real setting (the Start screen's colours and pattern,
 * the theme, notifications, airplane mode, Narrator, animations, the volume...) or opens the program that has it.
 * The arrow at the top left, Esc, or the Windows key leaves it.
 */
#include "shell.h"

SHWINDOW PcSettingsWindow;

enum { CAT_PERSONALIZE, CAT_USERS, CAT_NOTIFY, CAT_GENERAL, CAT_DEVICES, CAT_WIRELESS, CAT_EASE, CAT_UPDATE, CAT_COUNT };
static PCSTR const CatNames[CAT_COUNT] = { "Personalize", "Users", "Notifications", "General", "Devices", "Wireless",
                                           "Ease of Access", "Apex Update" };
enum { SUB_LOCK, SUB_START, SUB_THEME, SUB_PICTURE, SUB_COUNT };
static PCSTR const SubNames[SUB_COUNT] = { "Lock screen", "Start screen", "Theme", "Account picture" };

static int Cat, Sub = SUB_START;

/* element ids */
enum {
    PC_BACK = EL_FIRST, PC_CAT = 20, PC_SUB = 40, PC_PATTERN = 50, PC_START = 60, PC_TILES = 80, PC_WINCOL = 90,
    PC_THEME = 110, PC_TOGGLE = 130, PC_BUTTON = 150, PC_VOLUME = 170,
};

/* the Start screen's background colours (Window Color's Windows 8 page has the same) */
#define NSTART 16
static const ULONG StartCols[NSTART] = {
    0, RGB(30, 30, 34), RGB(24, 18, 40), RGB(10, 40, 80), RGB(14, 50, 30), RGB(60, 20, 80), RGB(70, 14, 40),
    RGB(0, 90, 100), RGB(30, 70, 160), RGB(80, 40, 150), RGB(150, 20, 50), RGB(190, 70, 20), RGB(90, 100, 20),
    RGB(232, 236, 240), RGB(240, 230, 210), RGB(248, 222, 230),
};
#define NWIN 12
static const ULONG WinCols[NWIN] = {
    0, RGB(0, 130, 153), RGB(0, 120, 215), RGB(28, 40, 110), RGB(88, 52, 176), RGB(180, 50, 150),
    RGB(170, 28, 66), RGB(200, 40, 40), RGB(214, 76, 36), RGB(220, 150, 0), RGB(0, 138, 0), RGB(70, 70, 78),
};

/* ------------------------------------------------------------ the switches and buttons of each page */
enum { T_FOCUS, T_AIRPLANE, T_NARRATOR, T_ANIM, T_BIGGER, T_HIDDEN, T_COUNT };
static PCSTR const ToggleNames[T_COUNT] = { "Show app notifications", "Airplane mode", "Narrator", "Play animations in ApexOS",
                                            "Make everything on your screen bigger", "Show hidden files in File Explorer" };
static BOOLEAN ToggleOn(int t)
{
    switch (t) {
    case T_FOCUS: return !ShFocusAssist;
    case T_AIRPLANE: return ShAirplane;
    case T_NARRATOR: return ShNarratorOn;
    case T_ANIM: return ShAnimations;
    case T_BIGGER: return ShDisplayScale > 100;
    case T_HIDDEN: return ShShowHiddenFiles;
    }
    return FALSE;
}
static VOID ToggleFlip(int t)
{
    switch (t) {
    case T_FOCUS: ShFocusAssist = !ShFocusAssist; break;
    case T_AIRPLANE: ShAirplane = !ShAirplane; ShInvalidateTaskbar(); break;
    case T_NARRATOR: ShSetNarrator(!ShNarratorOn); break;
    case T_ANIM: ShAnimations = !ShAnimations; break;
    case T_BIGGER: ShSetDisplayScale(ShDisplayScale > 100 ? 100 : 125); break;
    case T_HIDDEN: ShShowHiddenFiles = !ShShowHiddenFiles; break;
    }
    ShSaveSettings();
}

typedef struct { PCSTR Label; PCSTR Run; } PCBUTTON;     /* a button that opens a program ("" = the page's own) */

/* each page: its heading's lines, its switches, then buttons with a line of text over each */
typedef struct { PCSTR Heading; PCSTR Text; } PCLINE;
typedef struct {
    int Toggles[4], ToggleCount;
    struct { PCSTR Heading, Text, Label, Run; } Btn[4];
    int BtnCount;
} PCPAGE;
static const PCPAGE Pages[CAT_COUNT] = {
    [CAT_USERS] = { { 0 }, 0, {
        { "Your account", NULL, "Manage accounts", "nusrmgr.cpl" },
        { "Sign-in options", "Change your password, or give your account one, from User Accounts.", "Change your password", "nusrmgr.cpl" },
        { "Other users", "Anyone with an account on this PC can sign in from the lock screen.", "Add a user", "nusrmgr.cpl" } }, 3 },
    [CAT_NOTIFY] = { { T_FOCUS }, 1, {
        { "Notification center", "Notifications show at the bottom right, and wait in the notification center.", "Open the notification center", "*notes" } }, 1 },
    [CAT_GENERAL] = { { T_ANIM, T_HIDDEN }, 2, {
        { "Time", NULL, "Change date and time", "timedate.cpl" },
        { "Refresh your PC", "Put your PC back the way it was at an earlier restore point. Your files stay.", "Get started", "rstrui.exe" },
        { "Advanced", "Everything else is in Control Panel.", "Open Control Panel", "control.exe" } }, 3 },
    [CAT_DEVICES] = { { 0 }, 0, {
        { "Devices", "The hardware in this PC, and how it's working.", "Open Device Manager", "devmgmt.msc" },
        { "Printers", NULL, "Add a printer", "*printers" },
        { "Game controllers", NULL, "Set up a controller", "joy.cpl" } }, 3 },
    [CAT_WIRELESS] = { { T_AIRPLANE }, 1, {
        { "Networks", "See the networks this PC is on.", "Open Network and Sharing Center", "ncpa.cpl" } }, 1 },
    [CAT_EASE] = { { T_NARRATOR, T_BIGGER }, 2, {
        { "More options", "The Magnifier, the On-Screen Keyboard and the rest are in the Ease of Access Center.", "Open the Ease of Access Center", "utilman.exe" } }, 1 },
    [CAT_UPDATE] = { { 0 }, 0, {
        { "Apex Update", "You're set to get important updates automatically.", "Check for updates now", "wuapp.exe" } }, 1 },
};

/* ------------------------------------------------------------ layout */
static LONG ScrW(RECT c) { return c.right - c.left; }
static LONG LeftW(RECT c) { return CLAMP(ScrW(c) * 30 / 100, 280, 420); }
static RECT BackRect(RECT c) { return MakeRect(c.left + 28, c.top + 48, 36, 36); }
static RECT CatRect(RECT c, int i) { return MakeRect(c.left, c.top + 150 + i * 44, LeftW(c), 44); }
static LONG PageX(RECT c) { return c.left + LeftW(c) + 56; }
static LONG PageW(RECT c) { return MIN(ScrW(c) - LeftW(c) - 100, 640L); }
static RECT SubRect(RECT c, int i)
{
    LONG x = PageX(c);
    for (int k = 0; k < i; k++) x += FontMeasure(Apxw.FontUiBold, SubNames[k]) + 34;
    return MakeRect(x - 6, c.top + 96, FontMeasure(Apxw.FontUiBold, SubNames[i]) + 14, 30);
}
#define CONTENT_Y(c) ((c).top + (Cat == CAT_PERSONALIZE ? 156 : 120))
static RECT ToggleRect(RECT c, int k) { return MakeRect(PageX(c), CONTENT_Y(c) + k * 74 + 26, 50, 22); }
static LONG ButtonsTop(RECT c) { return CONTENT_Y(c) + Pages[Cat].ToggleCount * 74 + (Cat == CAT_GENERAL ? 74 : 0); }   /* General: the volume first */
static RECT ButtonRect(RECT c, int k) { return MakeRect(PageX(c), ButtonsTop(c) + k * 96 + 52, 0, 32); }
static RECT VolumeRect(RECT c) { return MakeRect(PageX(c), CONTENT_Y(c) + Pages[Cat].ToggleCount * 74 + 30, 280, 20); }

/* Personalize's pages */
static RECT StartPreview(RECT c) { return MakeRect(PageX(c), CONTENT_Y(c), MIN(PageW(c), 440L), 160); }
static RECT PatternRect(RECT c, int i) { RECT p = StartPreview(c); return MakeRect(p.left + i * 106, p.bottom + 20, 96, 60); }
static RECT StartSwatch(RECT c, int i) { RECT p = PatternRect(c, 0); return MakeRect(p.left + (i % 8) * 42, p.bottom + 62 + (i / 8) * 42, 36, 36); }
static RECT TilesRect(RECT c) { RECT s = StartSwatch(c, NSTART - 1); return MakeRect(PageX(c), s.bottom + 44, 50, 22); }
static RECT WinSwatch(RECT c, int i) { return MakeRect(PageX(c) + (i % 6) * 48, CONTENT_Y(c) + 24 + (i / 6) * 48, 40, 40); }
static RECT ThemeRect(RECT c, int i)
{
    LONG y0 = CONTENT_Y(c) + 24 + 2 * 48 + 50;
    return MakeRect(PageX(c) + (i % 4) * 150, y0 + (i / 4) * 128, 140, 105);
}

/* the Metro themes, in the order they're shown */
static int ThemeList(ULONG *Out)
{
    int n = 0;
    for (ULONG t = 0; t < SH_THEME_COUNT && n < 12; t++)
        if (ShThemes[t].Name && !ShThemes[t].Plus && ShThemeAllowed(t) && (ShThemes[t].Style == STYLE_METRO || t == SH_CLASSIC_THEME)) Out[n++] = t;
    return n;
}
static PAPXIMAGE Thumbs[SH_THEME_COUNT];

/* ------------------------------------------------------------ painting */
static ULONG LeftBack(VOID) { return SmWin8Background(); }
static BOOLEAN LeftDark(VOID) { ULONG b = LeftBack(); return (GetR(b) * 30 + GetG(b) * 59 + GetB(b) * 11) / 100 < 150; }
static ULONG Accent(VOID) { return ShColors.Accent | 0xFF000000; }

/* Windows 8's switch: a box with a sliding block, "On" or "Off" beside it */
static VOID PaintToggle(PSURFACE s, RECT r, BOOLEAN On, BOOLEAN Hot)
{
    ULONG ink = Hot ? RGB(0, 0, 0) : RGB(60, 60, 64);
    GdiFillRect(s, r, RGB(255, 255, 255));
    GdiRoundFrame(s, r, 0, ink);
    GdiRoundFrame(s, InflateRectR(r, -1), 0, ink);
    RECT in = InflateRectR(r, -4);
    if (On) GdiFillRect(s, MakeRect(in.left, in.top, in.right - in.left - 10, in.bottom - in.top), Accent());
    LONG kx = On ? r.right - 12 : r.left;
    GdiFillRect(s, MakeRect(kx, r.top - 2, 12, r.bottom - r.top + 4), RGB(0, 0, 0));
    FontDraw(s, Apxw.FontUi, r.right + 14, r.top + 16, On ? "On" : "Off", RGB(30, 30, 30));
}

static VOID PaintMetroButton(PSURFACE s, RECT r, PCSTR Text, BOOLEAN Hot, BOOLEAN Down)
{
    GdiFillRect(s, r, Down ? RGB(0, 0, 0) : Hot ? RGB(222, 222, 222) : RGB(205, 205, 205));
    if (Hot && !Down) GdiRoundFrame(s, r, 0, RGB(130, 130, 130));
    FontDraw(s, Apxw.FontUi, r.left + 16, r.top + 21, Text, Down ? RGB(255, 255, 255) : RGB(0, 0, 0));
}

static VOID Swatch(PSURFACE s, RECT r, ULONG Col, BOOLEAN Sel, BOOLEAN Hot)
{
    GdiFillRect(s, r, Col | 0xFF000000);
    if (Sel) { GdiRoundFrame(s, InflateRectR(r, 3), 0, RGB(0, 0, 0)); GdiRoundFrame(s, InflateRectR(r, 2), 0, RGB(0, 0, 0)); }
    else if (Hot) GdiRoundFrame(s, InflateRectR(r, 2), 0, RGB(140, 140, 140));
}

static VOID PaintPersonalize(PSHWINDOW w, PSURFACE s, RECT c)
{
    ULONG ink = RGB(20, 20, 20), soft = RGB(100, 100, 104);
    for (int i = 0; i < SUB_COUNT; i++) {
        RECT r = SubRect(c, i);
        BOOLEAN on = i == Sub, hot = w->Hot == PC_SUB + i;
        FontDraw(s, Apxw.FontUiBold, r.left + 6, r.top + 20, SubNames[i], on ? ink : hot ? RGB(60, 60, 60) : RGB(140, 140, 144));
        if (on) GdiFillRect(s, MakeRect(r.left + 6, r.bottom - 3, r.right - r.left - 12, 3), Accent());
    }
    LONG x = PageX(c), y = CONTENT_Y(c);
    switch (Sub) {
    case SUB_LOCK: {
        RECT p = MakeRect(x, y, MIN(PageW(c), 480L), MIN(PageW(c), 480L) * 9 / 16);
        PSURFACE lp = ShLoadFillPicture(L"\\SystemRoot\\WEB\\LOGON.JPG", p.right - p.left, p.bottom - p.top);
        if (lp) { GdiBlit(s, p.left, p.top, lp); GdiFreeSurface(lp); }
        else GdiFillRect(s, p, RGB(6, 58, 107));
        /* the time and date, as the lock screen shows them */
        TIME_FIELDS tf; HalQueryRealTimeClock(&tf);
        CHAR t[16]; _snprintf(t, sizeof(t), "%u:%02u", tf.Hour % 12 ? tf.Hour % 12 : 12, tf.Minute);
        FontDraw(s, Apxw.FontDisplay, p.left + 18, p.bottom - 36, t, RGB(255, 255, 255));
        FontDraw(s, Apxw.FontUi, p.left + 20, p.bottom - 14, "Press a key or click to sign in", RGB(220, 230, 240));
        FontDrawFit(s, Apxw.FontUi, x, p.bottom + 30, "This is your lock screen. It shows when your PC is locked (Windows logo key+L) and before you sign in.", soft, PageW(c));
        break;
    }
    case SUB_START: {
        RECT pv = StartPreview(c);
        SmWin8PaintPreview(s, pv);
        GdiRoundFrame(s, InflateRectR(pv, 1), 0, RGB(200, 200, 200));
        for (int i = 0; i < SP_COUNT; i++) {
            RECT r = PatternRect(c, i);
            ULONG keep = ShAppearance.StartPattern;
            ShAppearance.StartPattern = (ULONG)i;
            SmWin8PaintPreview(s, r);
            ShAppearance.StartPattern = keep;
            BOOLEAN sel = keep == (ULONG)i;
            if (sel) { GdiRoundFrame(s, InflateRectR(r, 3), 0, RGB(0, 0, 0)); GdiRoundFrame(s, InflateRectR(r, 2), 0, RGB(0, 0, 0)); }
            else if (w->Hot == PC_PATTERN + i) GdiRoundFrame(s, InflateRectR(r, 2), 0, RGB(140, 140, 140));
            FontDraw(s, Apxw.FontSmall, r.left, r.bottom + 14, ShStartPatterns[i], soft);
        }
        RECT s0 = StartSwatch(c, 0);
        FontDraw(s, Apxw.FontUiBold, x, s0.top - 12, "Background color", ink);
        for (int i = 0; i < NSTART; i++) {
            ULONG col = i ? StartCols[i] : (ShDark ? ShMix(Accent(), RGB(12, 10, 16), 200) : ShMix(Accent(), RGB(255, 255, 255), 214));
            BOOLEAN sel = i == 0 ? !ShAppearance.StartCustom : ShAppearance.StartCustom && (ShAppearance.StartColor & 0xFFFFFF) == StartCols[i];
            Swatch(s, StartSwatch(c, i), col, sel, w->Hot == PC_START + i);
        }
        FontDraw(s, Apxw.FontSmall, s0.left + 3, s0.bottom - 4, "Auto", ShDark ? RGB(255, 255, 255) : RGB(30, 30, 30));
        RECT tr = TilesRect(c);
        FontDraw(s, Apxw.FontUiBold, x, tr.top - 8, "Show every tile in the accent color", ink);
        PaintToggle(s, MakeRect(tr.left, tr.top + 4, 50, 22), ShAppearance.StartTilesAccent, w->Hot == PC_TILES);
        break;
    }
    case SUB_THEME: {
        FontDraw(s, Apxw.FontUiBold, x, y + 10, "Window color", ink);
        for (int i = 0; i < NWIN; i++) {
            ULONG col = i ? WinCols[i] : RGB(ShThemes[ShSettings.Theme].Tint[0], ShThemes[ShSettings.Theme].Tint[1], ShThemes[ShSettings.Theme].Tint[2]);
            BOOLEAN sel = i == 0 ? !ShAppearance.CustomColor : ShAppearance.CustomColor && (ShAppearance.Color & 0xFFFFFF) == WinCols[i];
            Swatch(s, WinSwatch(c, i), col, sel, w->Hot == PC_WINCOL + i);
        }
        RECT w0 = WinSwatch(c, 0);
        FontDraw(s, Apxw.FontSmall, w0.left + 3, w0.bottom - 4, "Auto", RGB(255, 255, 255));
        RECT t0 = ThemeRect(c, 0);
        FontDraw(s, Apxw.FontUiBold, x, t0.top - 14, "Theme", ink);
        ULONG l[12]; int n = ThemeList(l);
        for (int i = 0; i < n; i++) {
            RECT r = ThemeRect(c, i), pic = MakeRect(r.left, r.top, r.right - r.left, 80);
            if (!Thumbs[l[i]] && ShThemes[l[i]].Thumbnail) Thumbs[l[i]] = ShLoadImageFile(ShThemes[l[i]].Thumbnail);
            if (Thumbs[l[i]]) GdiDrawImageScaled(s, Thumbs[l[i]], pic, 255);
            else GdiFillRect(s, pic, RGB(0, 128, 128));
            BOOLEAN sel = ShSettings.Theme == l[i];
            if (sel) { GdiRoundFrame(s, InflateRectR(pic, 3), 0, RGB(0, 0, 0)); GdiRoundFrame(s, InflateRectR(pic, 2), 0, RGB(0, 0, 0)); }
            else if (w->Hot == PC_THEME + i) GdiRoundFrame(s, InflateRectR(pic, 2), 0, RGB(140, 140, 140));
            FontDrawFit(s, Apxw.FontUi, r.left, r.bottom - 4, ShThemes[l[i]].Name, ink, r.right - r.left);
        }
        break;
    }
    case SUB_PICTURE: {
        PAPXIMAGE pic = ShUserPicture(ShUserPictureIndex);
        if (pic) GdiDrawImageScaled(s, pic, MakeRect(x, y, 200, 200), 255);
        FontDraw(s, Apxw.FontDisplay, x + 224, y + 40, ShUserName[0] ? ShUserName : "Guest", ink);
        FontDraw(s, Apxw.FontUi, x + 226, y + 66, ShCurrentAccount >= 0 && ShAccounts[ShCurrentAccount].Admin ? "Administrator" : "Local account", soft);
        RECT b = MakeRect(x, y + 226, FontMeasure(Apxw.FontUi, "Browse") + 32, 32);
        PaintMetroButton(s, b, "Browse", w->Hot == PC_BUTTON, w->Pressed == PC_BUTTON);
        break;
    }
    }
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    BOOLEAN dark = LeftDark();
    ULONG lb = LeftBack(), lInk = dark ? RGB(255, 255, 255) : RGB(20, 20, 24);
    /* the left: the Start screen's colour, "PC settings" and the categories */
    RECT left = MakeRect(c.left, c.top, LeftW(c), c.bottom - c.top);
    GdiFillRect(s, left, lb);
    RECT b = BackRect(c);
    {   /* the back arrow in its ring */
        ULONG ring = w->Hot == PC_BACK ? lInk : (dark ? ARGB(200, 255, 255, 255) : ARGB(200, 0, 0, 0));
        if (w->Hot == PC_BACK) GdiRoundRect(s, b, 18, dark ? ARGB(40, 255, 255, 255) : ARGB(30, 0, 0, 0), dark ? ARGB(40, 255, 255, 255) : ARGB(30, 0, 0, 0));
        GdiRoundFrame(s, b, 18, ring);
        GdiRoundFrame(s, InflateRectR(b, -1), 17, ring);
        LONG cx = (b.left + b.right) / 2, cy = (b.top + b.bottom) / 2;
        for (LONG k = 0; k < 7; k++) { GdiFillRect(s, MakeRect(cx - 7 + k, cy - k, 2, 1), lInk); GdiFillRect(s, MakeRect(cx - 7 + k, cy + k, 2, 1), lInk); }
        GdiFillRect(s, MakeRect(cx - 6, cy, 14, 2), lInk);
    }
    FontDraw(s, Apxw.FontDisplay, b.right + 20, b.top + 30, "PC settings", lInk);
    for (int i = 0; i < CAT_COUNT; i++) {
        RECT r = CatRect(c, i);
        if (i == Cat) GdiFillRect(s, r, dark ? ARGB(70, 255, 255, 255) : ARGB(40, 0, 0, 0));
        else if (w->Hot == PC_CAT + i) GdiFillRect(s, r, dark ? ARGB(30, 255, 255, 255) : ARGB(18, 0, 0, 0));
        FontDraw(s, Apxw.FontUiBold, r.left + 44, r.top + 28, CatNames[i], lInk);
    }
    /* the page */
    RECT page = MakeRect(c.left + LeftW(c), c.top, c.right - c.left - LeftW(c), c.bottom - c.top);
    GdiFillRect(s, page, RGB(255, 255, 255));
    ULONG ink = RGB(20, 20, 20), soft = RGB(100, 100, 104);
    LONG x = PageX(c);
    FontDraw(s, Apxw.FontDisplay, x, c.top + 78, CatNames[Cat], ink);
    if (Cat == CAT_PERSONALIZE) { PaintPersonalize(w, s, c); return; }
    const PCPAGE *pg = &Pages[Cat];
    for (int k = 0; k < pg->ToggleCount; k++) {
        RECT t = ToggleRect(c, k);
        FontDraw(s, Apxw.FontUiBold, x, t.top - 10, ToggleNames[pg->Toggles[k]], ink);
        PaintToggle(s, t, ToggleOn(pg->Toggles[k]), w->Hot == PC_TOGGLE + k);
    }
    if (Cat == CAT_GENERAL) {                       /* the volume: a flat track, filled to the level, a black thumb */
        RECT v = VolumeRect(c);
        FontDraw(s, Apxw.FontUiBold, x, v.top - 10, "Volume", ink);
        ULONG vol = ShGetVolume();
        LONG fill = (v.right - v.left) * (LONG)MIN(vol, 100u) / 100;
        GdiFillRect(s, MakeRect(v.left, v.top + 6, v.right - v.left, 8), RGB(205, 205, 205));
        GdiFillRect(s, MakeRect(v.left, v.top + 6, fill, 8), Accent());
        GdiFillRect(s, MakeRect(v.left + fill - 5, v.top, 10, 20), w->Hot == PC_VOLUME ? RGB(60, 60, 60) : RGB(0, 0, 0));
        CHAR t[16]; _snprintf(t, sizeof(t), "%u", vol);
        FontDraw(s, Apxw.FontUi, v.right + 16, v.top + 15, t, soft);
    }
    for (int k = 0; k < pg->BtnCount; k++) {
        RECT r = ButtonRect(c, k);
        FontDraw(s, Apxw.FontUiBold, x, r.top - 34, pg->Btn[k].Heading, ink);
        if (Cat == CAT_USERS && k == 0) {           /* your account: the picture and the name */
            PAPXIMAGE pic = ShUserPicture(ShUserPictureIndex);
            if (pic) GdiDrawImageScaled(s, pic, MakeRect(x + PageW(c) - 64, r.top - 50, 56, 56), 255);
            CHAR t[96]; _snprintf(t, sizeof(t), "%s - %s", ShUserName[0] ? ShUserName : "Guest",
                                  ShCurrentAccount >= 0 && ShAccounts[ShCurrentAccount].Admin ? "Administrator" : "Local account");
            FontDrawFit(s, Apxw.FontUi, x, r.top - 14, t, soft, PageW(c) - 80);
        } else if (Cat == CAT_GENERAL && k == 0) {
            TIME_FIELDS tf; HalQueryRealTimeClock(&tf);
            CHAR t[64]; _snprintf(t, sizeof(t), "%u:%02u %s", tf.Hour % 12 ? tf.Hour % 12 : 12, tf.Minute, tf.Hour < 12 ? "AM" : "PM");
            FontDraw(s, Apxw.FontUi, x, r.top - 14, t, soft);
        } else if (pg->Btn[k].Text) FontDrawFit(s, Apxw.FontUi, x, r.top - 14, pg->Btn[k].Text, soft, PageW(c));
        r.right = r.left + FontMeasure(Apxw.FontUi, pg->Btn[k].Label) + 32;
        PaintMetroButton(s, r, pg->Btn[k].Label, w->Hot == PC_BUTTON + k, w->Pressed == PC_BUTTON + k);
    }
}

/* ------------------------------------------------------------ input */
static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    RECT r = BackRect(c);
    if (PtInRect(&r, x, y)) return PC_BACK;
    for (int i = 0; i < CAT_COUNT; i++) { r = CatRect(c, i); if (PtInRect(&r, x, y)) return PC_CAT + i; }
    if (Cat == CAT_PERSONALIZE) {
        for (int i = 0; i < SUB_COUNT; i++) { r = SubRect(c, i); if (PtInRect(&r, x, y)) return PC_SUB + i; }
        if (Sub == SUB_START) {
            for (int i = 0; i < SP_COUNT; i++) { r = PatternRect(c, i); if (PtInRect(&r, x, y)) return PC_PATTERN + i; }
            for (int i = 0; i < NSTART; i++) { r = StartSwatch(c, i); if (PtInRect(&r, x, y)) return PC_START + i; }
            r = TilesRect(c); r.right += 40; r.bottom += 8; if (PtInRect(&r, x, y)) return PC_TILES;
        } else if (Sub == SUB_THEME) {
            for (int i = 0; i < NWIN; i++) { r = WinSwatch(c, i); if (PtInRect(&r, x, y)) return PC_WINCOL + i; }
            ULONG l[12]; int n = ThemeList(l);
            for (int i = 0; i < n; i++) { r = ThemeRect(c, i); if (PtInRect(&r, x, y)) return PC_THEME + i; }
        } else if (Sub == SUB_PICTURE) {
            LONG y0 = CONTENT_Y(c);
            r = MakeRect(PageX(c), y0 + 226, FontMeasure(Apxw.FontUi, "Browse") + 32, 32);
            if (PtInRect(&r, x, y)) return PC_BUTTON;
        }
        return 0;
    }
    const PCPAGE *pg = &Pages[Cat];
    for (int k = 0; k < pg->ToggleCount; k++) { r = ToggleRect(c, k); r.right += 40; if (PtInRect(&r, x, y)) return PC_TOGGLE + k; }
    if (Cat == CAT_GENERAL) { r = InflateRectR(VolumeRect(c), 6); if (PtInRect(&r, x, y)) return PC_VOLUME; }
    for (int k = 0; k < pg->BtnCount; k++) {
        r = ButtonRect(c, k);
        r.right = r.left + FontMeasure(Apxw.FontUi, pg->Btn[k].Label) + 32;
        if (PtInRect(&r, x, y)) return PC_BUTTON + k;
    }
    return 0;
}

static VOID Leave(PSHWINDOW w)
{
    ShSetFullScreen(w, FALSE);
    ShCloseWindow(w);
}

/* a program from a page's button: PC settings steps aside for it */
static VOID RunFromPage(PSHWINDOW w, PCSTR Run)
{
    Leave(w);
    if (!strcmp(Run, "*notes")) ShAcShow(1);
    else if (!strcmp(Run, "*printers")) ShOpenWindow(&PrintersWindow);
    else ShLaunch(Run);
}

static VOID SetVolumeAt(RECT c, LONG x)
{
    RECT v = VolumeRect(c);
    LONG p = CLAMP((x - v.left) * 100 / MAX(1L, v.right - v.left), 0, 100);
    ShSetVolume((ULONG)p);
    ShVolumeChanged();
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    RECT c = ShClientRect(w);
    if (id == PC_BACK) { Leave(w); return; }
    if (id >= PC_CAT && id < PC_CAT + CAT_COUNT) { Cat = id - PC_CAT; ShSpeak(CatNames[Cat]); }
    else if (id >= PC_SUB && id < PC_SUB + SUB_COUNT) Sub = id - PC_SUB;
    else if (id >= PC_PATTERN && id < PC_PATTERN + SP_COUNT) { ShAppearance.StartPattern = (ULONG)(id - PC_PATTERN); ShSaveSettings(); }
    else if (id >= PC_START && id < PC_START + NSTART) {
        ShAppearance.StartCustom = id != PC_START;
        ShAppearance.StartColor = StartCols[id - PC_START];
        ShSaveSettings();
    }
    else if (id == PC_TILES) { ShAppearance.StartTilesAccent = !ShAppearance.StartTilesAccent; ShSaveSettings(); }
    else if (id >= PC_WINCOL && id < PC_WINCOL + NWIN) {
        ShAppearance.CustomColor = id != PC_WINCOL;
        ShAppearance.Color = WinCols[id - PC_WINCOL];
        ShApplyAppearance(FALSE);
        ShSaveSettings();
    }
    else if (id >= PC_THEME && id < PC_THEME + 12) {
        ULONG l[12]; int n = ThemeList(l);
        if (id - PC_THEME < n && l[id - PC_THEME] != ShSettings.Theme) ShApplyThemeEx(l[id - PC_THEME]);
    }
    else if (id >= PC_TOGGLE && id < PC_TOGGLE + 4) { if (id - PC_TOGGLE < Pages[Cat].ToggleCount) ToggleFlip(Pages[Cat].Toggles[id - PC_TOGGLE]); }
    else if (id == PC_VOLUME) SetVolumeAt(c, x);
    else if (id >= PC_BUTTON && id < PC_BUTTON + 4) {
        if (Cat == CAT_PERSONALIZE) { RunFromPage(w, "nusrmgr.cpl"); return; }
        if (id - PC_BUTTON < Pages[Cat].BtnCount) { RunFromPage(w, Pages[Cat].Btn[id - PC_BUTTON].Run); return; }
    }
    ShInvalidateWindow(w);
}

static VOID Drag(PSHWINDOW w, int id, LONG x, LONG y, DRAG_PHASE Phase)
{
    UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Phase);
    if (id == PC_VOLUME) { SetVolumeAt(ShClientRect(w), x); ShInvalidateWindow(w); }
}

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (k->Code == 0x01 && !k->E0) { Leave(w); return; }                    /* Esc */
    if (k->E0 && (k->Code == 0x48 || k->Code == 0x50)) {                     /* Up and Down: the categories */
        Cat = (Cat + (k->Code == 0x48 ? CAT_COUNT - 1 : 1)) % CAT_COUNT;
        ShSpeak(CatNames[Cat]);
        ShInvalidateWindow(w);
    }
}

static BOOLEAN QueryClose(PSHWINDOW w) { ShSetFullScreen(w, FALSE); return TRUE; }   /* Alt+F4 */

static VOID Opened(PSHWINDOW w)
{
    ShSetFullScreen(w, TRUE);
    ShSpeak("PC settings");
}

/* the Windows key over PC settings goes to the Start screen, as it did in Windows 8 */
VOID PcSettingsLeave(VOID) { if (PcSettingsWindow.Open) Leave(&PcSettingsWindow); }

VOID PcSettingsInitialize(VOID)
{
    SHWINDOW *w = &PcSettingsWindow;
    w->Title = "PC settings";
    w->Icon = ShIcons.CPanel16;
    w->Frameless = TRUE;
    w->NoDarkFilter = TRUE;
    w->Rect = MakeRect(0, 0, Apxw.Width, Apxw.Height);
    w->Paint = Paint;
    w->HitTest = HitTest;
    w->Click = Click;
    w->Drag = Drag;
    w->Key = Key;
    w->Opened = Opened;
    w->QueryClose = QueryClose;
}
