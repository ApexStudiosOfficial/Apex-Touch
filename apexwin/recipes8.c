/*
 * recipes8.c - Apex Recipes, ApexOS Touch's: Windows 8's food and drink app's way, ApexOS's own
 * drawing and recipes
 *
 * The hub: today's recipe big across its picture, then Breakfast, Dinner and Baking, each a header
 * and its recipes as tiles (picture, name, time). A recipe opens as a page that reads sideways: the
 * picture and what you need, then the steps. Cooking mode (the app bar, or C) shows one step at a
 * time in giant letters you can read from across the kitchen; the arrow keys or a click go on.
 * The star keeps your favourites (they come first in their group).
 */
#include "shell.h"

SHWINDOW RecipesWindow;

typedef struct { PCSTR Name, Course, Time, Serves, Intro, Ingredients, Steps; PCWSTR Pic; } RECIPE;
static const RECIPE Recipes[] = {
    { "Tomato Basil Spaghetti", "Dinner", "25 min", "Serves 4", "A bright, quick sauce of cherry tomatoes and garlic that cooks while the pasta does.",
      "12 oz spaghetti\n2 tbsp olive oil\n3 cloves garlic, sliced\n1 pint cherry tomatoes, halved\n1/2 tsp salt\nA pinch of chili flakes\nA handful of fresh basil\nGrated hard cheese, to serve",
      "Bring a big pot of salted water to the boil and cook the spaghetti until just tender.\nMeanwhile warm the oil in a wide pan over medium heat. Add the garlic and cook for a minute, until it smells sweet.\nAdd the tomatoes, salt and chili flakes. Cook for 8 to 10 minutes, pressing the tomatoes now and then, until they collapse into a sauce.\nSave a cup of the pasta water, then drain the spaghetti and add it to the pan.\nToss over the heat, adding splashes of pasta water until the sauce coats every strand.\nTear in the basil, and serve with the cheese.", L"RCPASTA" },
    { "Garden Salad with Feta", "Dinner", "15 min", "Serves 2", "Crunchy greens, tomatoes and salty cheese with a lemon dressing you shake in a jar.",
      "1 head of lettuce\n1 cucumber\n1 cup cherry tomatoes\n1/2 red onion, thinly sliced\n4 oz feta cheese\n3 tbsp olive oil\n1 lemon\n1 tsp honey\nSalt and pepper",
      "Wash the lettuce, dry it well and tear it into bite-sized pieces.\nSlice the cucumber, halve the tomatoes and put them in a big bowl with the lettuce and onion.\nIn a jar, shake the oil, the lemon's juice, the honey and a pinch each of salt and pepper.\nPour the dressing over the salad and toss gently.\nCrumble the feta over the top and serve straight away.", L"RCSALAD" },
    { "Carrot Ginger Soup", "Dinner", "40 min", "Serves 4", "Smooth, golden and warming, with a little kick of fresh ginger.",
      "2 tbsp butter\n1 onion, chopped\n2 lb carrots, peeled and sliced\n1 tbsp fresh ginger, grated\n4 cups vegetable stock\n1/2 cup cream\nSalt and pepper\nChopped herbs, to serve",
      "Melt the butter in a large pot and cook the onion gently for 5 minutes, until soft.\nAdd the carrots and ginger and stir for 2 minutes.\nPour in the stock, bring to the boil, then simmer for 25 minutes until the carrots are very tender.\nBlend the soup until smooth.\nStir in the cream, season with salt and pepper, and warm it through.\nServe with herbs scattered on top.", L"RCSOUP" },
    { "Blueberry Pancakes", "Breakfast", "20 min", "Makes 10", "Fluffy, golden pancakes with berries in every bite.",
      "1 1/2 cups flour\n2 tbsp sugar\n2 tsp baking powder\n1/2 tsp salt\n1 1/4 cups milk\n1 egg\n3 tbsp melted butter\n1 cup blueberries\nMaple syrup, to serve",
      "Whisk the flour, sugar, baking powder and salt in a bowl.\nIn another bowl whisk the milk, egg and melted butter.\nPour the wet into the dry and stir just until combined: a few lumps are fine.\nHeat a lightly buttered pan over medium heat. Pour in a quarter cup of batter for each pancake.\nScatter a few blueberries on each. Cook until bubbles form on top, then flip and cook a minute more.\nServe warm with maple syrup.", L"RCPANCK" },
    { "Vegetable Stir-Fry", "Dinner", "25 min", "Serves 3", "Crisp vegetables in a glossy ginger and soy sauce, over rice.",
      "2 cups cooked rice\n2 tbsp oil\n1 red pepper, sliced\n1 head broccoli, in small florets\n2 carrots, cut in sticks\n1 cup snap peas\n3 tbsp soy sauce\n1 tbsp honey\n1 tsp grated ginger\n1 tsp cornstarch",
      "Stir the soy sauce, honey, ginger, cornstarch and 3 tablespoons of water together in a cup.\nHeat the oil in a wok or large pan over high heat until it shimmers.\nAdd the broccoli and carrots and stir-fry for 3 minutes.\nAdd the pepper and snap peas and stir-fry for 2 minutes more.\nPour in the sauce and toss until it thickens and coats the vegetables.\nServe over the rice.", L"RCSTIR" },
    { "Chocolate Chip Cookies", "Baking", "30 min", "Makes 24", "Crisp at the edges, soft in the middle.",
      "1 cup butter, softened\n3/4 cup brown sugar\n1/2 cup white sugar\n2 eggs\n2 tsp vanilla\n2 1/4 cups flour\n1 tsp baking soda\n1 tsp salt\n2 cups chocolate chips",
      "Heat the oven to 375°F (190°C) and line two baking sheets with paper.\nBeat the butter and both sugars until pale and fluffy.\nBeat in the eggs one at a time, then the vanilla.\nStir in the flour, baking soda and salt, then the chocolate chips.\nDrop rounded spoonfuls onto the sheets, two inches apart.\nBake for 9 to 11 minutes, until golden at the edges. Let them cool on the sheet for 5 minutes.", L"RCCOOKY" },
    { "Chickpea Curry", "Dinner", "35 min", "Serves 4", "A mild, creamy curry that comes together from the cupboard.",
      "1 tbsp oil\n1 onion, chopped\n2 cloves garlic\n1 tbsp curry powder\n1 can chopped tomatoes\n2 cans chickpeas, drained\n1 can coconut milk\n2 handfuls spinach\nRice, to serve",
      "Heat the oil and cook the onion for 5 minutes until soft. Add the garlic for a minute more.\nStir in the curry powder and cook for 30 seconds.\nAdd the tomatoes, chickpeas and coconut milk. Simmer for 20 minutes.\nStir in the spinach until it wilts.\nSeason to taste and serve with rice.", L"RCCURRY" },
    { "Fish Tacos", "Dinner", "30 min", "Serves 4", "Crisp fish, crunchy slaw and a squeeze of lime in warm tortillas.",
      "1 lb white fish fillets\n1 tsp paprika\n1/2 tsp cumin\n2 tbsp oil\n8 small tortillas\n2 cups shredded cabbage\n1/4 cup sour cream\n1 lime\nFresh cilantro",
      "Rub the fish with the paprika, cumin and a pinch of salt.\nHeat the oil in a pan and cook the fish for 3 minutes on each side, until it flakes.\nToss the cabbage with the sour cream and half the lime's juice.\nWarm the tortillas in a dry pan.\nFill each with fish and slaw, add cilantro, and squeeze the rest of the lime over.", L"RCTACO" },
};
#define NRECIPES ((int)ARRAYSIZE(Recipes))
static PCSTR const Courses[3] = { "Breakfast", "Dinner", "Baking" };
static PAPXIMAGE Pics[NRECIPES];
static BOOLEAN Fav[NRECIPES];
static int Open = -1, Step = -1;                /* Step >= 0: cooking mode */
static BOOLEAN BarUp;
static LONG ScrollX, ContentW;
static ULONGLONG PageAt, BarAt, StepAt;
enum { ID_BACK = EL_FIRST, ID_COOK = 20, ID_FAV, ID_NEXTSTEP, ID_PREVSTEP, ID_DONE, ID_RECIPE = 100 };
static const METRO_BUTTON Bar[] = { { "Favorite", MG_FAVORITE, ID_FAV, FALSE }, { "Cooking mode", MG_PLAY, ID_COOK, TRUE } };
static struct { RECT R; int Id; } Hits[64];
static int HitN;
static VOID Hit(RECT r, int id) { if (HitN < (int)ARRAYSIZE(Hits)) { Hits[HitN].R = r; Hits[HitN].Id = id; HitN++; } }

#define INK   (RGB(34, 34, 34) | 0xFF000000)
#define SOFT  (RGB(110, 110, 110) | 0xFF000000)
#define ACC   (RGB(96, 169, 23) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)

static VOID Picture(PSURFACE s, RECT r, int i)
{
    if (!Pics[i]) { WCHAR p[48]; _snwprintf(p, 48, L"\\SystemRoot\\APPS\\%s.JPG", Recipes[i].Pic); Pics[i] = StoreLoadPicture(p, 640, 400); }
    if (Pics[i]) GdiDrawImageScaled(s, Pics[i], r, 255); else GdiFillRect(s, r, ACC);
}
/* the n-th line of a list ("a\nb\nc"), and how many there are */
static ULONG LineCount(PCSTR t) { ULONG n = 1; for (; *t; t++) if (*t == '\n') n++; return n; }
static VOID LineOf(PCSTR t, ULONG n, PCHAR Out, ULONG Size)
{
    while (n && *t) { if (*t++ == '\n') n--; }
    ULONG k = 0;
    while (t[k] && t[k] != '\n' && k < Size - 1) { Out[k] = t[k]; k++; }
    Out[k] = 0;
}
static VOID Chevron(PSURFACE s, LONG x, LONG y, ULONG c) { for (LONG k = 0; k < 6; k++) { GdiFillRect(s, MakeRect(x + k, y + k, 2, 2), c); GdiFillRect(s, MakeRect(x + k, y + 11 - k, 2, 2), c); } }

static VOID PaintCooking(PSHWINDOW w, PSURFACE s, RECT c)
{
    const RECIPE *r = &Recipes[Open];
    GdiFillRect(s, c, RGB(30, 60, 10) | 0xFF000000);
    ULONG n = LineCount(r->Steps);
    CHAR t[400], h[64];
    LineOf(r->Steps, (ULONG)Step, t, sizeof(t));
    LONG off = (256 - MetroEase(StepAt, 300)) * 80 / 256;
    _snprintf(h, sizeof(h), "Step %d of %lu", Step + 1, n);
    FontDraw(s, MetroFont(28), c.left + 116 + off, c.top + 90, h, RGB(190, 230, 150));
    FontDraw(s, Apxw.FontUi, c.left + 118 + off, c.top + 116, r->Name, RGB(190, 230, 150));
    ShDrawWrapped(s, MetroFont(44), c.left + 116 + off, c.top + 210, c.right - c.left - 232, t, WHITE, 6);
    /* back and on */
    RECT pb = MakeRect(c.left + 116, c.bottom - 110, 160, 56), nb = MakeRect(c.right - 276, c.bottom - 110, 160, 56), db = MakeRect(c.right - 120, c.top + 40, 80, 40);
    if (Step > 0) {
        GdiRoundFrame(s, pb, 0, WHITE); if (w->Hot == ID_PREVSTEP) GdiFillRect(s, pb, ARGB(50, 255, 255, 255));
        FontDraw(s, MetroFont(22), pb.left + 30, pb.top + 36, "Back", WHITE);
        Hit(pb, ID_PREVSTEP);
    }
    GdiFillRect(s, nb, w->Hot == ID_NEXTSTEP ? RGB(120, 200, 40) | 0xFF000000 : ACC);
    FontDraw(s, MetroFont(22), nb.left + 30, nb.top + 36, (ULONG)Step + 1 < n ? "Next step" : "All done", WHITE);
    Hit(nb, ID_NEXTSTEP);
    FontDraw(s, Apxw.FontUi, db.left + 14, db.top + 26, "Close", w->Hot == ID_DONE ? WHITE : RGB(190, 230, 150));
    Hit(db, ID_DONE);
    for (ULONG k = 0; k < n; k++) GdiRoundRect(s, MakeRect(c.left + (c.right - c.left) / 2 - (LONG)n * 10 + (LONG)k * 20, c.bottom - 86, 10, 10), 5,
                                               (int)k == Step ? WHITE : ARGB(90, 255, 255, 255), (int)k == Step ? WHITE : ARGB(90, 255, 255, 255));
}

static VOID PaintRecipe(PSHWINDOW w, PSURFACE s, RECT c)
{
    const RECIPE *r = &Recipes[Open];
    LONG e = MetroEnter(PageAt, 0), x = c.left + 116 - ScrollX + e;
    MetroHeader(s, c, r->Name, TRUE, w->Hot == ID_BACK, INK, 0);
    Hit(MetroBackRect(c), ID_BACK);
    if (Fav[Open]) MetroGlyph(s, MG_FAVORITE, c.left + 116 + FontMeasure(MetroFont(42), r->Name) + 24, c.top + 64, ACC);
    LONG top = c.top + 130;
    RECT pic = MakeRect(x, top, 480, 300);
    Picture(s, pic, Open);
    CHAR t[160];
    _snprintf(t, sizeof(t), "%s  |  %s  |  %s", r->Course, r->Time, r->Serves);
    FontDraw(s, Apxw.FontUiBold, x, pic.bottom + 30, t, ACC);
    ShDrawWrapped(s, MetroFont(18), x, pic.bottom + 60, 480, r->Intro, INK, 3);
    RECT cook = MakeRect(x, c.bottom - 80, 200, 44);
    GdiFillRect(s, cook, w->Hot == ID_COOK ? RGB(120, 200, 40) | 0xFF000000 : ACC);
    FontDraw(s, Apxw.FontUiBold, cook.left + 40, cook.top + 28, "Start cooking", WHITE);
    Hit(cook, ID_COOK);
    /* what you need */
    LONG ix = x + 540 + MetroEnter(PageAt, 1);
    FontDraw(s, MetroFont(26), ix, top + 20, "Ingredients", INK);
    for (ULONG i = 0; i < LineCount(r->Ingredients); i++) {
        LineOf(r->Ingredients, i, t, sizeof(t));
        GdiRoundRect(s, MakeRect(ix, top + 58 + (LONG)i * 32, 7, 7), 3, ACC, ACC);
        FontDraw(s, Apxw.FontUi, ix + 18, top + 66 + (LONG)i * 32, t, INK);
    }
    /* the steps, in a column, then another */
    LONG sx = ix + 360 + MetroEnter(PageAt, 2), sy = top + 58;
    FontDraw(s, MetroFont(26), sx, top + 20, "Directions", INK);
    for (ULONG i = 0; i < LineCount(r->Steps); i++) {
        CHAR st[400], num[8];
        LineOf(r->Steps, i, st, sizeof(st));
        if (sy > c.bottom - 160) { sy = top + 58; sx += 420; }
        _snprintf(num, sizeof(num), "%lu", i + 1);
        FontDraw(s, MetroFont(30), sx, sy + 26, num, ACC);
        LONG lines = ShDrawWrapped(s, Apxw.FontUi, sx + 40, sy + 12, 340, st, INK, 6);
        sy += MAX(54L, 20 * MAX(lines, 1L) + 24);
    }
    ContentW = sx + 420 + ScrollX - c.left - e;
}

static VOID PaintHub(PSHWINDOW w, PSURFACE s, RECT c)
{
    LONG x = c.left + 116 - ScrollX;
    FontDraw(s, MetroFont(42), x + MetroEnter(PageAt, 0) / 2, c.top + 80, "Apex Recipes", INK);
    LONG top = c.top + 130, h = c.bottom - top - 50;
    TIME_FIELDS tf;
    int today = HalQueryRealTimeClock(&tf) ? (tf.Day % NRECIPES) : 0;
    LONG e = MetroEnter(PageAt, 0);
    RECT hero = MakeRect(x + e, top, MIN(720L, h * 16 / 10), h);
    Picture(s, hero, today);
    GdiGradientRect(s, MakeRect(hero.left, hero.bottom - 150, hero.right - hero.left, 150), ARGB(0, 0, 0, 0), ARGB(200, 0, 0, 0));
    FontDraw(s, Apxw.FontUiBold, hero.left + 24, hero.bottom - 100, "Today's recipe", RGB(190, 230, 150));
    FontDraw(s, MetroFont(34), hero.left + 24, hero.bottom - 56, Recipes[today].Name, WHITE);
    FontDraw(s, Apxw.FontUi, hero.left + 26, hero.bottom - 24, Recipes[today].Time, ARGB(220, 255, 255, 255));
    if (w->Hot == ID_RECIPE + today) GdiRoundFrame(s, InflateRectR(hero, 2), 0, ACC);
    Hit(hero, ID_RECIPE + today);
    x = hero.right + 60 - e;
    LONG tw = 230, ph = (h - 30) / 2 - 64;
    for (int g = 0; g < 3; g++) {
        LONG gx = x + MetroEnter(PageAt, g + 1);
        FontDraw(s, MetroFont(26), gx, top + 4, Courses[g], INK);
        Chevron(s, gx + FontMeasure(MetroFont(26), Courses[g]) + 10, top - 12, INK);
        int n = 0;
        for (int pass = 0; pass < 2; pass++)          /* the favourites first */
            for (int i = 0; i < NRECIPES; i++) {
                if (strcmp(Recipes[i].Course, Courses[g]) || Fav[i] != (pass == 0)) continue;
                RECT r = MakeRect(gx + (n / 2) * (tw + 14), top + 24 + (n % 2) * (ph + 74), tw, ph + 64);
                RECT pr = MakeRect(r.left, r.top, tw, ph);
                if (r.right > c.left && r.left < c.right) {
                    Picture(s, pr, i);
                    if (Fav[i]) { GdiFillRect(s, MakeRect(pr.right - 34, pr.top, 34, 34), ACC); MetroGlyph(s, MG_FAVORITE, pr.right - 17, pr.top + 17, WHITE); }
                    FontDrawFit(s, Apxw.FontUiBold, r.left, pr.bottom + 22, Recipes[i].Name, w->Hot == ID_RECIPE + i ? ACC : INK, tw);
                    FontDraw(s, Apxw.FontSmall, r.left, pr.bottom + 42, Recipes[i].Time, SOFT);
                }
                Hit(r, ID_RECIPE + i);
                n++;
            }
        x += ((n + 1) / 2) * (tw + 14) + 60;
    }
    ContentW = x + ScrollX - c.left;
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    HitN = 0;
    if (Step >= 0 && Open >= 0) { PaintCooking(w, s, c); return; }
    GdiFillRect(s, c, WHITE);
    if (Open >= 0) PaintRecipe(w, s, c); else PaintHub(w, s, c);
    if (BarUp && Open >= 0) {
        METRO_BUTTON b[2];
        memcpy(b, Bar, sizeof(b));
        b[0].Label = Fav[Open] ? "Unfavorite" : "Favorite";
        MetroAppBar(s, c, b, 2, w->Hot, RGB(60, 120, 10), WHITE, (256 - MetroEase(BarAt, 250)) * 88 / 256);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (BarUp && Open >= 0 && Step < 0) { int h = MetroAppBarHit(c, Bar, 2, x, y); if (h) return h; }
    for (int k = HitN - 1; k >= 0; k--) if (PtInRect(&Hits[k].R, x, y)) return Hits[k].Id;
    return 0;
}

static VOID Go(int R) { Open = R; Step = -1; ScrollX = 0; PageAt = ShTicks(); if (ShAnimations) ShWantFrames(); }
static VOID ShowBar(BOOLEAN On) { BarUp = On; BarAt = ShTicks(); if (ShAnimations) ShWantFrames(); }
static VOID SetStep(int S) { Step = S; StepAt = ShTicks(); if (ShAnimations) ShWantFrames(); }

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (BarUp && id != ID_FAV && id != ID_COOK) { ShowBar(FALSE); ShInvalidateWindow(w); return; }
    if (BarUp) ShowBar(FALSE);
    if (id == ID_BACK) Go(-1);
    else if (id >= ID_RECIPE && id < ID_RECIPE + NRECIPES) Go(id - ID_RECIPE);
    else if (id == ID_FAV && Open >= 0) Fav[Open] = !Fav[Open];
    else if (id == ID_COOK && Open >= 0) SetStep(0);
    else if (id == ID_NEXTSTEP) { if ((ULONG)Step + 1 < LineCount(Recipes[Open].Steps)) SetStep(Step + 1); else Step = -1; }
    else if (id == ID_PREVSTEP && Step > 0) SetStep(Step - 1);
    else if (id == ID_DONE) Step = -1;
    ShInvalidateWindow(w);
}
static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y) { UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); if (Open >= 0 && Step < 0) ShowBar(!BarUp); ShInvalidateWindow(w); }
static VOID Scroll(PSHWINDOW w, LONG d) { RECT c = ShClientRect(w); ScrollX = CLAMP(ScrollX + d, 0L, MAX(0L, ContentW - (c.right - c.left) + 40)); ShInvalidateWindow(w); }
static VOID Wheel(PSHWINDOW w, LONG Delta) { if (Step < 0) Scroll(w, -Delta * 2); }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (Step >= 0) {
        if ((k->E0 && (k->Code == 0x4D || k->Code == 0x50)) || k->Code == 0x39 || k->Code == 0x1C) Click(w, ID_NEXTSTEP, 0, 0, FALSE);
        else if (k->E0 && (k->Code == 0x4B || k->Code == 0x48)) Click(w, ID_PREVSTEP, 0, 0, FALSE);
        else if (k->Code == 0x01) { Step = -1; ShInvalidateWindow(w); }
        return;
    }
    if ((k->Code == 0x01 && !k->E0) || k->Code == 0x0E) {
        if (BarUp) ShowBar(FALSE); else if (Open >= 0) Go(-1); else if (k->Code == 0x01) { MetroClose(w); return; }
        ShInvalidateWindow(w);
        return;
    }
    if (k->Code == 0x2E && Open >= 0) { SetStep(0); ShInvalidateWindow(w); return; }        /* C: cooking mode */
    if (k->E0 && k->Code == 0x4D) Scroll(w, 240);
    if (k->E0 && k->Code == 0x4B) Scroll(w, -240);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (w->Open && !w->Minimized && (MetroAnimating(PageAt) || MetroAnimating(BarAt) || MetroAnimating(StepAt))) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { Open = -1; Step = -1; ScrollX = 0; BarUp = FALSE; PageAt = ShTicks(); MetroOpened(w); }

VOID RecipesInitialize(VOID)
{
    SHWINDOW *w = &RecipesWindow;
    MetroInitWindow(w, "Apex Recipes", StoreIcons.Recipes16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
