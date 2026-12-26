/*
 * news8.c - Apex News, ApexOS Touch's: Windows 8's news app's way, ApexOS's own drawing
 *
 * One long panorama: the top story big across a picture, then the sections side by side (Top
 * stories, Technology, Sports, Science, Arts, Business), each a header with its chevron and its
 * stories as tiles, picture above and headline below. A story opens as a magazine page that reads
 * sideways: the picture and headline, then the text in columns you scroll along. A right-click
 * brings up the app bar (Sections, Refresh). Its live tile on Start turns through the headlines.
 * The stories are Apex News's own, from the world of ApexOS: there's no news service to ask.
 */
#include "shell.h"
#include "web.h"

SHWINDOW NewsWindow;

typedef struct { UCHAR Section; PCSTR Head, By, Body; } STORY;
enum { SEC_TOP, SEC_TECH, SEC_SPORT, SEC_SCI, SEC_ART, SEC_MONEY, SEC_COUNT };
static PCSTR const SecNames[SEC_COUNT] = { "Top stories", "Technology", "Sports", "Science", "Arts", "Business" };
static PCWSTR const SecPics[SEC_COUNT] = { L"NWTOP", L"NWTECH", L"NWSPORT", L"NWSCI", L"NWART", L"NWMONEY" };
static const ULONG SecColors[SEC_COUNT] = { RGB(165, 0, 38), RGB(0, 114, 198), RGB(0, 138, 0), RGB(0, 130, 120), RGB(130, 40, 140), RGB(40, 60, 90) };
static PAPXIMAGE Pics[SEC_COUNT];

static const STORY Stories[] = {
    { SEC_TOP, "Harbor City opens its new waterfront park after three years of work", "By Dana Whitfield, Apex News",
      "Thousands turned out on Saturday as Harbor City opened Lantern Point Park, twelve acres of lawns, gardens and boardwalk along the old freight docks.\n\nThe park keeps two of the docks' iron cranes, now lit in colour after dark, and a sloping lawn that faces the sunset over the bay. A playground built around a model tugboat drew a line of children before the ribbon was even cut.\n\n\"For a hundred years you couldn't get to the water here,\" said the city's parks director. \"Now anyone can walk right up to it.\" The boardwalk links to the river trail, so walkers and cyclists can follow the shore for six miles without crossing a road.\n\nFood carts and a weekend market will open in the spring. The city says the park will host free outdoor films every Friday through the summer." },
    { SEC_TOP, "Volunteers plant 10,000 trees along the Millbrook valley", "By Ray Okafor, Apex News",
      "More than eight hundred volunteers spent the weekend planting oaks, maples and river birch along a stretch of the Millbrook valley that was cleared for farming decades ago.\n\nOrganisers say the trees will shade the creek, keep its banks from washing away and give birds and deer a corridor between two state forests. Schools from across the county sent classes, and each child's tree has a tag with their name.\n\nThe group hopes to plant another ten thousand next autumn." },
    { SEC_TOP, "Night trains return to the coast line for the summer", "By Mina Castell, Apex News",
      "The overnight sleeper between the capital and the coast is running again, with refurbished cabins and a dining car that serves breakfast as the train reaches the sea.\n\nTickets for the first month sold out within a day. The rail company says it will add a second train on weekends if the demand holds." },
    { SEC_TECH, "ApexOS Touch brings the Start screen to tablets and PCs alike", "By Lee Harmon, Apex News",
      "Apex Studios' newest system puts live tiles front and centre: the Start screen fills the display, and apps from the new Apex Store run full screen, edge to edge.\n\nSwipe in from the right, or point at a corner, for the charms: Search, Share, Start, Devices and Settings. The traditional desktop is still a tile away for the programs people already use.\n\nEarly reviews praise how quickly it starts and how well it works with touch, and some say the change takes a few days to get used to. The Apex Store opens with dozens of apps and games, many of them free." },
    { SEC_TECH, "The Apex Store passes its first million installs", "By Priya Nand, Apex News",
      "Less than a month after it opened, the Apex Store has delivered its millionth app. Games lead the charts, with Rope Drop and Word Grid in the top five.\n\nDevelopers say the store's simple tile design helps small studios stand out. Every app gets a page with screenshots, ratings and a big Install button." },
    { SEC_TECH, "Solar-powered charging benches arrive downtown", "By Tom Reyes, Apex News",
      "Twenty benches with solar panels and charging ports now line Market Street. Each one can charge four phones at once, and a small screen shows how much sunlight it has gathered that day.\n\nThe city says the benches pay for their own power and will light up the footpath after dark." },
    { SEC_SPORT, "Harbor City Gulls win the championship in extra time", "By Jess Moreau, Apex News",
      "A header in the 112th minute gave the Gulls their first title in eighteen years, sending fifty thousand fans in the stadium to their feet.\n\nThe Gulls had trailed for most of the second half before a late equaliser forced extra time. Their captain, playing her last season, lifted the trophy with tears in her eyes.\n\nA parade along the waterfront is planned for Monday." },
    { SEC_SPORT, "Marathon draws a record field of runners", "By Andre Silva, Apex News",
      "Twenty-two thousand runners started this year's city marathon under clear skies, the most in the race's history.\n\nThe winner crossed the line in two hours and nine minutes, a course record, and waited at the finish to cheer in the last runners after dark." },
    { SEC_SPORT, "Local skate park reopens with a bowl designed by students", "By Kim Laurent, Apex News",
      "The Riverside skate park is open again after a rebuild, and its centrepiece, a deep concrete bowl, was designed by students from the high school's engineering club.\n\nThe club spent a year on drawings and clay models, then worked with the builders as it was poured." },
    { SEC_SCI, "Astronomers spot a comet that will be visible in spring", "By Dr. Elena Voss, Apex News",
      "A newly found comet is heading for the inner solar system and should be bright enough to see without a telescope next April.\n\nIt will be best seen low in the western sky just after sunset. Astronomers say a pair of binoculars will show its tail clearly.\n\nThe comet last passed this way about six thousand years ago." },
    { SEC_SCI, "Bees learn to count, a new study finds", "By Omar Haddad, Apex News",
      "Honeybees can tell three objects from four and learn to pick the larger number to find sugar water, researchers report.\n\nThe team says the finding shows how much a tiny brain can do, and may help engineers build smarter, simpler robots." },
    { SEC_SCI, "Ocean robots map a deep-sea canyon for the first time", "By Grace Lindqvist, Apex News",
      "A pair of underwater robots has mapped a canyon twice as deep as the Grand Canyon, off the northern coast.\n\nThe maps show cliffs, waterfalls of sand and fields of coral that had never been seen. Scientists will return next year to collect samples." },
    { SEC_ART, "The Lantern Festival lights up the old town", "By Sofia Marchetti, Apex News",
      "Paper lanterns in every colour filled the old town's lanes on Friday night for the annual Lantern Festival.\n\nArtists built giant lanterns shaped like whales, dragons and a full-size lighthouse. The festival ends on Sunday with a lantern parade to the harbour." },
    { SEC_ART, "A quiet film about a lighthouse keeper becomes a surprise hit", "By Ben Archer, Apex News",
      "\"The Keeper\", a small film shot on a remote island with a cast of three, has become the most talked-about film of the season.\n\nCritics praise its photography and its gentle score. The director says she wrote it during a winter spent on the island herself." },
    { SEC_ART, "City orchestra plays a free concert in the park", "By Hana Ito, Apex News",
      "The city orchestra played to an audience of fifteen thousand on the lawn of Central Park on Sunday evening.\n\nThe programme ended with a piece written by a local twelve-year-old, who conducted it herself." },
    { SEC_MONEY, "Small businesses open on the new market street", "By Carlos Mendez, Apex News",
      "A bakery, a bike repair shop, a bookshop and a noodle bar are among the first tenants on Union Row, a street of small shops built where an old car park stood.\n\nRents are kept low for the first two years to help new businesses get started." },
    { SEC_MONEY, "Apex Studios reports a strong year", "By Nadia Kowal, Apex News",
      "Apex Studios says sales of ApexOS and Apex Office grew for the fourth year in a row, led by the launch of ApexOS Touch and the Apex Store.\n\nThe company plans to open a new office and hire two hundred people next year." },
    { SEC_MONEY, "Farmers' markets see their busiest season", "By Lucy Tran, Apex News",
      "Farmers' markets across the region had their busiest season yet, as more shoppers bought fruit, vegetables and bread straight from the people who grow and bake them.\n\nSeveral markets now open on weekday evenings too." },
};
#define NSTORIES ((int)ARRAYSIZE(Stories))

static int Open = -1, BarUp;
static LONG ScrollX, ContentW;
static ULONGLONG PageAt, BarAt;
enum { ID_BACK = EL_FIRST, ID_SECTIONS = 20, ID_REFRESH, ID_SEC = 40, ID_STORY = 100 };
static const METRO_BUTTON Bar[] = { { "Top stories", MG_LIST, ID_SECTIONS, FALSE }, { "Refresh", MG_REFRESH, ID_REFRESH, TRUE } };
static struct { RECT R; int Id; } Hits[64];
static int HitN;
static VOID Hit(RECT r, int id) { if (HitN < (int)ARRAYSIZE(Hits)) { Hits[HitN].R = r; Hits[HitN].Id = id; HitN++; } }

PCSTR NewsHeadline(ULONG n) { return Stories[n % 6 * 3 % NSTORIES].Head; }

static PAPXIMAGE Pic(int sec)
{
    if (!Pics[sec]) { WCHAR p[48]; _snwprintf(p, 48, L"\\SystemRoot\\APPS\\%s.JPG", SecPics[sec]); Pics[sec] = StoreLoadPicture(p, 640, 400); }
    return Pics[sec];
}
static VOID Picture(PSURFACE s, RECT r, int sec)
{
    PAPXIMAGE p = Pic(sec);
    if (p) GdiDrawImageScaled(s, p, r, 255); else GdiFillRect(s, r, SecColors[sec] | 0xFF000000);
}

static VOID Chevron(PSURFACE s, LONG x, LONG y, ULONG c) { for (LONG k = 0; k < 6; k++) { GdiFillRect(s, MakeRect(x + k, y + k, 2, 2), c); GdiFillRect(s, MakeRect(x + k, y + 11 - k, 2, 2), c); } }

#define INK   (RGB(34, 34, 34) | 0xFF000000)
#define SOFT  (RGB(110, 110, 110) | 0xFF000000)

static VOID PaintStory(PSHWINDOW w, PSURFACE s, RECT c)
{
    const STORY *st = &Stories[Open];
    LONG e = MetroEnter(PageAt, 0), x = c.left + 116 - ScrollX + e;
    MetroHeader(s, c, SecNames[st->Section], TRUE, w->Hot == ID_BACK, INK, 0);
    Hit(MetroBackRect(c), ID_BACK);
    RECT pic = MakeRect(x, c.top + 120, 520, 325);
    Picture(s, pic, st->Section);
    ShDrawWrapped(s, MetroFont(30), x, c.top + 488, 520, st->Head, INK, 4);
    FontDraw(s, Apxw.FontUi, x, c.bottom - 60, st->By, SOFT);
    /* the text, in columns that go on to the right */
    LONG colw = 380, cx = x + 580, cy = c.top + 140, bottom = c.bottom - 50;
    PCSTR p = st->Body;
    PAPXFONT f = WebFont(FF_SERIF, FALSE, FALSE, 17);
    LONG lh = 26;
    CHAR line[200];
    while (*p) {
        if (*p == '\n') { cy += lh / 2; p++; if (cy > bottom) { cy = c.top + 140; cx += colw + 40; } continue; }
        ULONG n = 0, last = 0;
        while (p[n] && p[n] != '\n' && n < sizeof(line) - 1) {
            if (FontMeasureN(f, p, n + 1) > colw) break;
            if (p[n] == ' ') last = n;
            n++;
        }
        if (p[n] && p[n] != '\n' && last) n = last;
        memcpy(line, p, n); line[n] = 0;
        if (cx < c.right && cx + colw > c.left) FontDraw(s, f, cx, cy, line, INK);
        cy += lh;
        p += n;
        while (*p == ' ') p++;
        if (cy > bottom) { cy = c.top + 140; cx += colw + 40; }
    }
    ContentW = cx + colw + 80 + ScrollX - c.left - e;
}

static VOID PaintHub(PSHWINDOW w, PSURFACE s, RECT c)
{
    LONG x = c.left + 116 - ScrollX;
    FontDraw(s, MetroFont(42), x + MetroEnter(PageAt, 0) / 2, c.top + 80, "Apex News", INK);
    LONG top = c.top + 130, h = c.bottom - top - 60;
    /* the top story, big */
    LONG e = MetroEnter(PageAt, 0);
    RECT hero = MakeRect(x + e, top, MIN(760L, h * 16 / 10), h);
    Picture(s, hero, Stories[0].Section);
    GdiGradientRect(s, MakeRect(hero.left, hero.bottom - 170, hero.right - hero.left, 170), ARGB(0, 0, 0, 0), ARGB(200, 0, 0, 0));
    ShDrawWrapped(s, MetroFont(30), hero.left + 24, hero.bottom - 100, hero.right - hero.left - 48, Stories[0].Head, RGB(255, 255, 255), 2);
    FontDraw(s, Apxw.FontUi, hero.left + 24, hero.bottom - 22, Stories[0].By, ARGB(220, 255, 255, 255));
    if (w->Hot == ID_STORY) GdiRoundFrame(s, InflateRectR(hero, 2), 0, SecColors[0] | 0xFF000000);
    Hit(hero, ID_STORY + 0);
    x = hero.right + 60 - e;
    /* the sections */
    LONG tileW = 250, picH = (h - 40) / 2 - 70;
    for (int sec = 0; sec < SEC_COUNT; sec++) {
        LONG ex = x + MetroEnter(PageAt, sec + 1);
        LONG tw = FontMeasure(MetroFont(26), SecNames[sec]);
        ULONG hc = w->Hot == ID_SEC + sec ? SecColors[sec] | 0xFF000000 : INK;
        FontDraw(s, MetroFont(26), ex, top + 4, SecNames[sec], hc);
        Chevron(s, ex + tw + 10, top - 12, hc);
        Hit(MakeRect(ex, top - 24, tw + 30, 34), ID_SEC + sec);
        int n = 0;
        for (int i = (sec == SEC_TOP ? 1 : 0); i < NSTORIES; i++) {
            if (Stories[i].Section != sec) continue;
            LONG col = n / 2, row = n % 2;
            RECT r = MakeRect(ex + col * (tileW + 14), top + 24 + row * (picH + 80), tileW, picH + 70);
            if (r.left < c.right && r.right > c.left) {
                RECT pr = MakeRect(r.left, r.top, tileW, picH);
                Picture(s, pr, sec);
                ShDrawWrapped(s, Apxw.FontUiBold, r.left, pr.bottom + 20, tileW, Stories[i].Head, w->Hot == ID_STORY + i ? SecColors[sec] | 0xFF000000 : INK, 3);
            }
            Hit(r, ID_STORY + i);
            n++;
        }
        x += ((n + 1) / 2) * (tileW + 14) + 60;
    }
    ContentW = x + ScrollX - c.left;
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    HitN = 0;
    GdiFillRect(s, c, RGB(255, 255, 255) | 0xFF000000);
    if (Open >= 0) PaintStory(w, s, c); else PaintHub(w, s, c);
    if (BarUp) MetroAppBar(s, c, Bar, 2, w->Hot, RGB(165, 0, 38), RGB(255, 255, 255) | 0xFF000000, (256 - MetroEase(BarAt, 250)) * 88 / 256);
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (BarUp) { int h = MetroAppBarHit(c, Bar, 2, x, y); if (h) return h; }
    for (int k = HitN - 1; k >= 0; k--) if (PtInRect(&Hits[k].R, x, y)) return Hits[k].Id;
    return 0;
}

static VOID Go(int Story) { Open = Story; ScrollX = 0; PageAt = ShTicks(); if (ShAnimations) ShWantFrames(); }
static VOID ShowBar(BOOLEAN On) { BarUp = On; BarAt = ShTicks(); if (ShAnimations) ShWantFrames(); }

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (BarUp && id != ID_SECTIONS && id != ID_REFRESH) { ShowBar(FALSE); ShInvalidateWindow(w); return; }
    if (id == ID_BACK) Go(-1);
    else if (id >= ID_STORY && id < ID_STORY + NSTORIES) Go(id - ID_STORY);
    else if (id >= ID_SEC && id < ID_SEC + SEC_COUNT) {          /* the section's first story */
        for (int i = 0; i < NSTORIES; i++) if (Stories[i].Section == id - ID_SEC) { Go(i); break; }
    } else if (id == ID_SECTIONS) { ShowBar(FALSE); Go(-1); }
    else if (id == ID_REFRESH) { ShowBar(FALSE); PageAt = ShTicks(); }
    ShInvalidateWindow(w);
}

static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y) { UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); ShowBar(!BarUp); ShInvalidateWindow(w); }
static VOID Scroll(PSHWINDOW w, LONG d) { RECT c = ShClientRect(w); ScrollX = CLAMP(ScrollX + d, 0L, MAX(0L, ContentW - (c.right - c.left) + 60)); ShInvalidateWindow(w); }
static VOID Wheel(PSHWINDOW w, LONG Delta) { Scroll(w, -Delta * 2); }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if ((k->Code == 0x01 && !k->E0) || k->Code == 0x0E) {
        if (BarUp) ShowBar(FALSE); else if (Open >= 0) Go(-1); else if (k->Code == 0x01) { MetroClose(w); return; }
        ShInvalidateWindow(w);
        return;
    }
    if (k->Code == 0x4D && k->E0) Scroll(w, 240);
    if (k->Code == 0x4B && k->E0) Scroll(w, -240);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (w->Open && !w->Minimized && (MetroAnimating(PageAt) || MetroAnimating(BarAt))) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { Open = -1; ScrollX = 0; BarUp = FALSE; PageAt = ShTicks(); MetroOpened(w); }

VOID NewsInitialize(VOID)
{
    SHWINDOW *w = &NewsWindow;
    MetroInitWindow(w, "Apex News", StoreIcons.News16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
