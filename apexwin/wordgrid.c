/*
 * wordgrid.c - Word Grid, an Apex Store game for ApexOS Touch: find words in a 4x4 grid of
 * letters before two minutes run out (in the manner of 2013's word games; ApexOS's own)
 *
 * Drag across neighbouring tiles (sideways and corners count) to spell a word, or type it and press
 * Enter. Each tile is worth points by how rare its letter is, and long words earn a bonus. The
 * tiles flip over as a round begins. When time is up the results show your words, how many the
 * grid held, and its best ones. The dictionary is \SystemRoot\APPS\WORDS.TXT.
 */
#include "shell.h"

SHWINDOW WordGridWindow;

#define ROUND_MS 120000
static PCHAR Dict;                              /* the words, sorted, \n-separated */
static PCHAR *Words;                            /* pointers into Dict */
static ULONG WordCount;
static CHAR Grid[16];
static CHAR Found[64][12];
static ULONG FoundCount, Score, Best;
static int Path[16], PathLen;                   /* the tiles being dragged across */
static CHAR Typed[12];
static ULONG TypedLen;
static ULONGLONG RoundAt, FlashAt;
static CHAR Flash[48];                          /* "+12" or "Not a word" */
static BOOLEAN Flashgood;
enum { S_TITLE, S_PLAY, S_DONE };
static int State = S_TITLE;
static CHAR All[200][12];                       /* the grid's words (after the round) */
static ULONG AllCount;
enum { ID_TILE = EL_FIRST, ID_START = 40, ID_AGAIN };
static const UCHAR Points[26] = { 2, 5, 3, 3, 1, 5, 4, 4, 2, 10, 6, 3, 4, 2, 2, 4, 8, 2, 2, 2, 4, 6, 6, 9, 5, 8 };

#define BG    (RGB(0, 120, 118) | 0xFF000000)
#define TILE  (RGB(0, 171, 169) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)
#define SOFT  (RGB(190, 235, 234) | 0xFF000000)

/* ------------------------------------------------------------ the dictionary */
static VOID LoadDict(VOID)
{
    if (Dict) return;
    ULONG n = 0;
    if (!NT_SUCCESS(IoReadWholeFile(L"\\SystemRoot\\APPS\\WORDS.TXT", (PVOID *)&Dict, &n)) || !Dict) { Dict = NULL; return; }
    ULONG lines = 0;
    for (ULONG i = 0; i < n; i++) if (Dict[i] == '\n') lines++;
    Words = ExAllocatePoolWithTag(NonPagedPool, sizeof(PCHAR) * (lines + 1), 'drWG');
    if (!Words) return;
    PCHAR p = Dict;
    for (ULONG i = 0; i < n; i++) if (Dict[i] == '\n' || Dict[i] == '\r') { Dict[i] = 0; if (*p) Words[WordCount++] = p; p = Dict + i + 1; }
}
/* <0 none starts so, 0 a prefix only, 1 a word */
static int Lookup(PCSTR w)
{
    if (!WordCount) return -1;
    ULONG lo = 0, hi = WordCount, n = (ULONG)strlen(w);
    while (lo < hi) { ULONG mid = (lo + hi) / 2; if (strcmp(Words[mid], w) < 0) lo = mid + 1; else hi = mid; }
    if (lo < WordCount && !strcmp(Words[lo], w)) return 1;
    if (lo < WordCount && !strncmp(Words[lo], w, n)) return 0;
    return -1;
}
static BOOLEAN IsWord(PCSTR w)
{
    if (strlen(w) < 3) return FALSE;
    if (Lookup(w) == 1) return TRUE;
    ULONG n = (ULONG)strlen(w);                     /* plurals: the dictionary has the singular */
    if (n > 3 && w[n - 1] == 's') { CHAR b[12]; memcpy(b, w, n - 1); b[n - 1] = 0; if (Lookup(b) == 1) return TRUE; }
    return FALSE;
}
static ULONG WordPoints(PCSTR w) { ULONG p = 0, n = (ULONG)strlen(w); for (ULONG i = 0; i < n; i++) p += Points[(w[i] - 'a') % 26]; return p + (n >= 5 ? (n - 4) * 3 : 0); }

/* every word the grid holds (for the results) */
static VOID Solve(int at, BOOLEAN *used, PCHAR buf, int len)
{
    buf[len] = Grid[at]; buf[len + 1] = 0;
    int r = Lookup(buf);
    if (r < 0) return;
    if (r == 1 && len + 1 >= 3 && AllCount < ARRAYSIZE(All)) {
        BOOLEAN dup = FALSE;
        for (ULONG i = 0; i < AllCount; i++) if (!strcmp(All[i], buf)) dup = TRUE;
        if (!dup) strcpy(All[AllCount++], buf);
    }
    if (len + 1 >= 8) return;
    used[at] = TRUE;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        int x = at % 4 + dx, y = at / 4 + dy;
        if ((dx || dy) && x >= 0 && x < 4 && y >= 0 && y < 4 && !used[y * 4 + x]) Solve(y * 4 + x, used, buf, len + 1);
    }
    used[at] = FALSE;
}

/* can Word be traced on the grid? */
static BOOLEAN Trace(PCSTR Word, int at, BOOLEAN *used)
{
    if (Grid[at] != Word[0]) return FALSE;
    if (!Word[1]) return TRUE;
    used[at] = TRUE;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        int x = at % 4 + dx, y = at / 4 + dy;
        if ((dx || dy) && x >= 0 && x < 4 && y >= 0 && y < 4 && !used[y * 4 + x] && Trace(Word + 1, y * 4 + x, used)) { used[at] = FALSE; return TRUE; }
    }
    used[at] = FALSE;
    return FALSE;
}

static VOID NewRound(VOID)
{
    LoadDict();
    static const char bag[] = "eeeeeeeeeeeeaaaaaaaaaiiiiiiiiioooooooonnnnnnrrrrrrttttttllllssssuuuuddddgggbbccmmppffhhvvwwyykjxqz";
    ULONG seed = (ULONG)ShTicks() * 2654435761u;
    int vowels;
    do {
        vowels = 0;
        for (int i = 0; i < 16; i++) { Grid[i] = bag[StoreRand(&seed) % (sizeof(bag) - 1)]; if (strchr("aeiou", Grid[i])) vowels++; if (Grid[i] == 'q') Grid[i] = 'u'; }
    } while (vowels < 4 || vowels > 8);
    FoundCount = Score = 0; PathLen = 0; TypedLen = 0; Typed[0] = 0; Flash[0] = 0;
    State = S_PLAY;
    RoundAt = ShTicks();
    if (ShAnimations) ShWantFrames();
}

static VOID EndRound(VOID)
{
    State = S_DONE;
    if (Score > Best) Best = Score;
    AllCount = 0;
    BOOLEAN used[16] = { 0 };
    CHAR buf[12];
    for (int i = 0; i < 16; i++) Solve(i, used, buf, 0);
    /* the best (longest) first */
    for (ULONG i = 1; i < AllCount; i++) for (ULONG k = i; k && WordPoints(All[k]) > WordPoints(All[k - 1]); k--) { CHAR t[12]; strcpy(t, All[k]); strcpy(All[k], All[k - 1]); strcpy(All[k - 1], t); }
}

static VOID Submit(PCSTR w)
{
    FlashAt = ShTicks();
    for (ULONG i = 0; i < FoundCount; i++) if (!strcmp(Found[i], w)) { _snprintf(Flash, sizeof(Flash), "Already found \"%s\"", w); Flashgood = FALSE; return; }
    if (!IsWord(w)) { _snprintf(Flash, sizeof(Flash), strlen(w) < 3 ? "Three letters or more" : "\"%s\" isn't a word", w); Flashgood = FALSE; return; }
    ULONG p = WordPoints(w);
    Score += p;
    if (FoundCount < ARRAYSIZE(Found)) strcpy(Found[FoundCount++], w);
    _snprintf(Flash, sizeof(Flash), "%s  +%lu", w, p);
    Flashgood = TRUE;
}

/* ------------------------------------------------------------ painting */
static RECT TileRect(RECT c, int i)
{
    LONG sz = MIN(110L, (c.bottom - c.top - 220) / 4), gx = c.left + 116;
    return MakeRect(gx + (i % 4) * (sz + 10), c.top + 150 + (i / 4) * (sz + 10), sz, sz);
}
static BOOLEAN InPath(int i) { for (int k = 0; k < PathLen; k++) if (Path[k] == i) return TRUE; return FALSE; }

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    GdiFillRect(s, c, BG);
    FontDraw(s, MetroFont(42), c.left + 116, c.top + 80, "Word Grid", WHITE);
    CHAR t[96];
    if (State == S_TITLE) {
        ShDrawWrapped(s, MetroFont(22), c.left + 116, c.top + 160, 560, "Find as many words as you can in two minutes. Drag across neighbouring letters (corners count), or type a word and press Enter. Rare letters and long words score more.", SOFT, 6);
        RECT b = MakeRect(c.left + 116, c.top + 330, 220, 56);
        GdiFillRect(s, b, w->Hot == ID_START ? RGB(255, 255, 255) | 0xFF000000 : TILE);
        FontDraw(s, MetroFont(24), b.left + 50, b.top + 38, "Play", w->Hot == ID_START ? BG : WHITE);
        if (Best) { _snprintf(t, sizeof(t), "Best score: %lu", Best); FontDraw(s, Apxw.FontUi, c.left + 116, c.top + 420, t, SOFT); }
        if (!WordCount && Dict == NULL) { LoadDict(); }
        return;
    }
    /* the grid: each tile flips over as the round begins */
    for (int i = 0; i < 16; i++) {
        RECT r = TileRect(c, i);
        LONG flip = ShAnimations ? (LONG)MIN(ShTicks() - RoundAt - (ULONGLONG)MIN((LONG)(ShTicks() - RoundAt), (i % 4 + i / 4) * 60), 300ULL) : 300;
        if (ShAnimations && ShTicks() - RoundAt < (ULONGLONG)(i % 4 + i / 4) * 60) flip = 0;
        LONG half = (r.right - r.left) / 2, cx = (r.left + r.right) / 2;
        LONG wd = flip < 150 ? half * (150 - flip) / 150 : half * (flip - 150) / 150;
        BOOLEAN face = flip >= 150 || State == S_DONE;
        RECT fr = MakeRect(cx - wd, r.top, 2 * wd, r.bottom - r.top);
        if (State == S_DONE) fr = r;
        GdiFillRect(s, fr, InPath(i) ? RGB(255, 196, 13) | 0xFF000000 : face ? TILE : RGB(0, 90, 88) | 0xFF000000);
        if (face && fr.right - fr.left > 30) {
            CHAR l[2] = { (CHAR)(Grid[i] - 32), 0 };
            PAPXFONT f = MetroBold(44);
            FontDraw(s, f, cx - FontMeasure(f, l) / 2, r.top + (r.bottom - r.top) / 2 + 16, l, InPath(i) ? BG : WHITE);
            _snprintf(t, sizeof(t), "%u", Points[Grid[i] - 'a']);
            FontDraw(s, Apxw.FontSmall, r.right - 16, r.top + 16, t, InPath(i) ? BG : SOFT);
        }
    }
    RECT g15 = TileRect(c, 15);
    LONG rx = g15.right + 60;
    if (State == S_PLAY) {
        LONG left = (LONG)MAX(0LL, (LONGLONG)ROUND_MS - (LONGLONG)(ShTicks() - RoundAt)) / 1000;
        _snprintf(t, sizeof(t), "%ld:%02ld", left / 60, left % 60);
        FontDraw(s, MetroFont(48), rx, c.top + 190, t, left <= 10 ? RGB(255, 196, 13) | 0xFF000000 : WHITE);
        _snprintf(t, sizeof(t), "Score %lu", Score);
        FontDraw(s, MetroFont(26), rx, c.top + 232, t, WHITE);
        /* the word being made */
        CHAR cur[20] = "";
        if (PathLen) { for (int k = 0; k < PathLen; k++) cur[k] = (CHAR)(Grid[Path[k]] - 32); cur[PathLen] = 0; }
        else for (ULONG k = 0; k <= TypedLen; k++) cur[k] = Typed[k] >= 'a' ? (CHAR)(Typed[k] - 32) : Typed[k];
        FontDraw(s, MetroBold(30), rx, c.top + 290, cur[0] ? cur : "", RGB(255, 196, 13) | 0xFF000000);
        if (Flash[0] && ShTicks() - FlashAt < 1600) FontDraw(s, Apxw.FontUiBold, rx, c.top + 318, Flash, Flashgood ? WHITE : RGB(255, 170, 160) | 0xFF000000);
        FontDraw(s, Apxw.FontUiBold, rx, c.top + 370, "Your words", SOFT);
        for (ULONG i = 0; i < FoundCount; i++) {
            LONG col = (LONG)i / 12, row = (LONG)i % 12;
            FontDraw(s, Apxw.FontUi, rx + col * 120, c.top + 392 + row * 20, Found[i], WHITE);
        }
    } else {
        _snprintf(t, sizeof(t), "Time's up!  Score %lu", Score);
        FontDraw(s, MetroFont(30), rx, c.top + 180, t, WHITE);
        _snprintf(t, sizeof(t), "You found %lu of the %lu words in this grid.%s", FoundCount, AllCount, Score >= Best && Score ? "  A new best!" : "");
        FontDraw(s, Apxw.FontUi, rx, c.top + 210, t, SOFT);
        FontDraw(s, Apxw.FontUiBold, rx, c.top + 250, "The grid's best words", SOFT);
        for (ULONG i = 0; i < MIN(AllCount, 36u); i++) {
            BOOLEAN got = FALSE;
            for (ULONG k = 0; k < FoundCount; k++) if (!strcmp(Found[k], All[i])) got = TRUE;
            _snprintf(t, sizeof(t), "%s %lu", All[i], WordPoints(All[i]));
            FontDraw(s, got ? Apxw.FontUiBold : Apxw.FontUi, rx + ((LONG)i / 12) * 150, c.top + 274 + ((LONG)i % 12) * 20, t, got ? RGB(255, 196, 13) | 0xFF000000 : WHITE);
        }
        RECT b = MakeRect(rx, c.bottom - 110, 220, 56);
        GdiFillRect(s, b, w->Hot == ID_AGAIN ? WHITE : TILE);
        FontDraw(s, MetroFont(22), b.left + 34, b.top + 37, "Play again", w->Hot == ID_AGAIN ? BG : WHITE);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (State == S_TITLE) { RECT b = MakeRect(c.left + 116, c.top + 330, 220, 56); return PtInRect(&b, x, y) ? ID_START : 0; }
    if (State == S_DONE) { RECT g15 = TileRect(c, 15); RECT b = MakeRect(g15.right + 60, c.bottom - 110, 220, 56); return PtInRect(&b, x, y) ? ID_AGAIN : 0; }
    for (int i = 0; i < 16; i++) { RECT r = InflateRectR(TileRect(c, i), -8); if (PtInRect(&r, x, y)) return ID_TILE + i; }
    RECT area = MakeRect(TileRect(c, 0).left, TileRect(c, 0).top, TileRect(c, 15).right - TileRect(c, 0).left, TileRect(c, 15).bottom - TileRect(c, 0).top);
    return PtInRect(&area, x, y) ? ID_TILE + 16 : 0;
}

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (id == ID_START || id == ID_AGAIN) NewRound();
    ShInvalidateWindow(w);
}

/* dragging across the tiles */
static VOID Drag(PSHWINDOW w, int id, LONG x, LONG y, DRAG_PHASE Phase)
{
    UNREFERENCED_PARAMETER(id);
    if (State != S_PLAY) return;
    RECT c = ShClientRect(w);
    int at = -1;
    for (int i = 0; i < 16; i++) { RECT r = InflateRectR(TileRect(c, i), -12); if (PtInRect(&r, x, y)) at = i; }
    if (Phase == DRAG_BEGIN) PathLen = 0;
    if (at >= 0 && Phase != DRAG_END) {
        if (PathLen >= 2 && Path[PathLen - 2] == at) PathLen--;            /* back over the last one */
        else if (!InPath(at) && PathLen < 12) {
            int ddx = at % 4 - Path[PathLen ? PathLen - 1 : 0] % 4, ddy = at / 4 - Path[PathLen ? PathLen - 1 : 0] / 4;
            BOOLEAN next = !PathLen || (ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1);
            if (next) Path[PathLen++] = at;
        }
    }
    if (Phase == DRAG_END) {
        if (PathLen >= 1) { CHAR wd[16]; for (int k = 0; k < PathLen; k++) wd[k] = Grid[Path[k]]; wd[PathLen] = 0; if (PathLen >= 2) Submit(wd); }
        PathLen = 0;
    }
    ShInvalidateWindow(w);
}

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (State == S_PLAY) { EndRound(); ShInvalidateWindow(w); } else MetroClose(w); return; }
    if (State != S_PLAY) { if (k->Code == 0x1C || k->Code == 0x39) NewRound(); ShInvalidateWindow(w); return; }
    if (k->Code == 0x1C && TypedLen) {
        BOOLEAN used[16] = { 0 }, ok = FALSE;
        for (int i = 0; i < 16 && !ok; i++) ok = Trace(Typed, i, used);
        if (ok) Submit(Typed); else { _snprintf(Flash, sizeof(Flash), "\"%s\" isn't in the grid", Typed); Flashgood = FALSE; FlashAt = ShTicks(); }
        TypedLen = 0; Typed[0] = 0;
    } else if (k->Code == 0x0E) { if (TypedLen) Typed[--TypedLen] = 0; }
    else if (k->Ch >= 'a' && k->Ch <= 'z' && TypedLen < 10) { Typed[TypedLen++] = (CHAR)k->Ch; Typed[TypedLen] = 0; }
    else if (k->Ch >= 'A' && k->Ch <= 'Z' && TypedLen < 10) { Typed[TypedLen++] = (CHAR)(k->Ch + 32); Typed[TypedLen] = 0; }
    ShInvalidateWindow(w);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (!w->Open || w->Minimized) return;
    if (State == S_PLAY) {
        if (ShTicks() - RoundAt >= ROUND_MS) { EndRound(); ShInvalidateWindow(w); return; }
        static ULONG lastSec;
        ULONG sec = (ULONG)((ShTicks() - RoundAt) / 1000);
        if (sec != lastSec) { lastSec = sec; ShInvalidateWindow(w); }
        if (ShAnimations && ShTicks() - RoundAt < 900) { ShWantFrames(); ShInvalidateWindow(w); }
        if (Flash[0] && ShTicks() - FlashAt < 1700) ShInvalidateWindow(w);
    }
}
static VOID Opened(PSHWINDOW w) { State = S_TITLE; LoadDict(); MetroOpened(w); }

VOID WordGridInitialize(VOID)
{
    SHWINDOW *w = &WordGridWindow;
    MetroInitWindow(w, "Word Grid", StoreIcons.WordGrid16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Drag = Drag; w->Key = Key; w->Tick = Tick; w->Opened = Opened;
    w->QueryClose = MetroQueryClose;
    ShRegisterWindow(w);
}
