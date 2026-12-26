/*
 * musichub.c - Apex Music Hub, ApexOS Touch's: Windows 8's music app's way, ApexOS's own drawing
 *
 * Dark, full screen, and sideways: Now playing (big, with the song, the artist and the controls),
 * then your albums as squares, then your artists, then every song. It plays the MP3 and WAV files
 * in the Sample Music folder and in your Music folder (the titles and artists come from their ID3
 * tags). A bar along the bottom always has the song playing, its progress and the buttons; the app
 * bar (a right-click) has Shuffle and Repeat. The music goes on when you go back to Start.
 */
#include "shell.h"
#include "fp_codec.h"

SHWINDOW MusicHubWindow;

typedef struct { WCHAR Path[260]; CHAR Title[80], Artist[48], Album[48]; } SONG;
#define MAX_SONGS 96
static SONG *Songs;
static ULONG SongCount;
static int Playing = -1;
static BOOLEAN Paused, Shuffle, Repeat, BarUp, Loaded;
static LONG ScrollX, ContentW;
static ULONGLONG PageAt, BarAt, LastQuery;
static PVOID Data, Mp3File;
static ULONG DataSize, Mp3Channels, Mp3Total, Mp3Done;
static ApxMp3 *Mp3;
static AUD_STREAM_STATUS Status;

enum { ID_PLAY = EL_FIRST, ID_PREV, ID_NEXT, ID_SHUFFLE = 20, ID_REPEAT, ID_SEEK, ID_ALBUM = 100, ID_ARTIST = 300, ID_SONG = 500 };
static const METRO_BUTTON Bar[] = { { "Shuffle", MG_SHUFFLE, ID_SHUFFLE, FALSE }, { "Repeat", MG_REPEAT, ID_REPEAT, FALSE } };
static struct { RECT R; int Id; } Hits[160];
static int HitN;
static VOID Hit(RECT r, int id) { if (HitN < (int)ARRAYSIZE(Hits)) { Hits[HitN].R = r; Hits[HitN].Id = id; HitN++; } }

#define BG    (RGB(24, 24, 24) | 0xFF000000)
#define WHITE (RGB(255, 255, 255) | 0xFF000000)
#define SOFT  (RGB(160, 160, 160) | 0xFF000000)
#define ACC   (RGB(235, 90, 0) | 0xFF000000)

/* ------------------------------------------------------------ the music */
static PDEVICE_OBJECT Wave(VOID) { return Apxw.WaveDevice; }
static VOID Control(ULONG Op) { if (Wave()) { AUD_STREAM_CONTROL c = { Op, 0 }; IoSyncDeviceControl(Wave(), IOCTL_AUD_STREAM_CONTROL, &c, sizeof(c), NULL, 0, NULL); } }
static VOID Query(VOID) { if (Wave()) IoSyncDeviceControl(Wave(), IOCTL_AUD_STREAM_QUERY, NULL, 0, &Status, sizeof(Status), NULL); else memset(&Status, 0, sizeof(Status)); }

static VOID Stop(VOID)
{
    if (Data) { Control(AUD_STREAM_STOP); ExFreePool(Data); Data = NULL; }
    if (Mp3) { ApxMp3Close(Mp3); Mp3 = NULL; }
    if (Mp3File) { ExFreePool(Mp3File); Mp3File = NULL; }
    Mp3Total = Mp3Done = 0;
}
static VOID DecodeTo(ULONG Frames)
{
    if (!Mp3 || !Data) return;
    Frames = MIN(Frames, Mp3Total);
    PSHORT pcm = (PSHORT)((PUCHAR)Data + 44);
    while (Mp3Done < Frames) {
        int n = ApxMp3Decode(Mp3, pcm + (SIZE_T)Mp3Done * Mp3Channels, (int)MIN(Frames - Mp3Done, 8192u));
        if (n <= 0) { Mp3Total = Mp3Done; break; }
        Mp3Done += (ULONG)n;
    }
}
static VOID Play(int i)
{
    if (i < 0 || (ULONG)i >= SongCount) return;
    Stop();
    if (!Wave()) { ShErrorBox(NULL, "Apex Music Hub", "There's no sound device to play music on."); return; }
    NTSTATUS st;
    SIZE_T n = wcslen(Songs[i].Path);
    if (n > 4 && !_wcsicmp(Songs[i].Path + n - 4, L".mp3")) {
        ULONG fsize;
        st = IoReadWholeFile(Songs[i].Path, &Mp3File, &fsize);
        int rate = 0, ch = 0, total = 0;
        if (NT_SUCCESS(st)) { ShFpuEnable(); Mp3 = ApxMp3Open(Mp3File, (int)fsize, &rate, &ch, &total); if (!Mp3) st = STATUS_INVALID_PARAMETER; }
        if (NT_SUCCESS(st)) {
            Mp3Channels = (ULONG)ch; Mp3Total = (ULONG)total; Mp3Done = 0;
            ULONG bytes = Mp3Total * Mp3Channels * 2;
            DataSize = 44 + bytes;
            Data = ExAllocatePoolZero(NonPagedPool, DataSize, 'cisM');
            if (!Data) st = STATUS_INSUFFICIENT_RESOURCES;
            else {
                PUCHAR h = Data;
                memcpy(h, "RIFF", 4); *(PULONG)(h + 4) = DataSize - 8; memcpy(h + 8, "WAVEfmt ", 8);
                *(PULONG)(h + 16) = 16; *(PUSHORT)(h + 20) = 1; *(PUSHORT)(h + 22) = (USHORT)ch; *(PULONG)(h + 24) = (ULONG)rate;
                *(PULONG)(h + 28) = (ULONG)rate * ch * 2; *(PUSHORT)(h + 32) = (USHORT)(ch * 2); *(PUSHORT)(h + 34) = 16;
                memcpy(h + 36, "data", 4); *(PULONG)(h + 40) = bytes;
                DecodeTo((ULONG)rate * 3);
            }
        }
    } else st = IoReadWholeFile(Songs[i].Path, &Data, &DataSize);
    if (NT_SUCCESS(st) && Data) {
        AUD_STREAM_START rq = { Data, DataSize, 220, 0 };
        st = IoSyncDeviceControl(Wave(), IOCTL_AUD_STREAM_START, &rq, sizeof(rq), NULL, 0, NULL);
    }
    if (!NT_SUCCESS(st)) { Stop(); Playing = -1; return; }
    Playing = i; Paused = FALSE;
    LastQuery = 0;
}
static int NextSong(int Dir)
{
    if (!SongCount) return -1;
    if (Shuffle && SongCount > 1) { ULONG seed = (ULONG)ShTicks(); int n; do n = (int)(StoreRand(&seed) % SongCount); while (n == Playing); return n; }
    int n = Playing + Dir;
    if (n >= (int)SongCount) return Repeat ? 0 : -1;
    if (n < 0) return 0;
    return n;
}

/* ------------------------------------------------------------ the library */
static VOID Tags(PUCHAR d, ULONG n, SONG *s)
{
    if (n > 10 && !memcmp(d, "ID3", 3) && (d[3] == 3 || d[3] == 4)) {
        ULONG size = ((ULONG)(d[6] & 127) << 21) | ((ULONG)(d[7] & 127) << 14) | ((ULONG)(d[8] & 127) << 7) | (d[9] & 127);
        ULONG pos = 10, end = MIN(n, size + 10);
        while (pos + 10 < end) {
            PUCHAR f = d + pos;
            ULONG fs = d[3] == 4 ? ((ULONG)(f[4] & 127) << 21) | ((ULONG)(f[5] & 127) << 14) | ((ULONG)(f[6] & 127) << 7) | (f[7] & 127)
                                 : ((ULONG)f[4] << 24) | ((ULONG)f[5] << 16) | ((ULONG)f[6] << 8) | f[7];
            if (!f[0] || !fs || pos + 10 + fs > end) break;
            PCHAR out = !memcmp(f, "TIT2", 4) ? s->Title : !memcmp(f, "TPE1", 4) ? s->Artist : !memcmp(f, "TALB", 4) ? s->Album : NULL;
            ULONG cap = out == s->Title ? sizeof(s->Title) : out == s->Artist ? sizeof(s->Artist) : sizeof(s->Album);
            if (out && fs > 1 && (f[10] == 0 || f[10] == 3)) { ULONG k = 0; for (ULONG i = 1; i < fs && k + 1 < cap && f[10 + i]; i++) out[k++] = (CHAR)f[10 + i]; out[k] = 0; }
            pos += 10 + fs;
        }
    }
    if (n > 128 && !memcmp(d + n - 128, "TAG", 3)) {
        if (!s->Title[0]) { ULONG k = 0; while (k < 30 && d[n - 125 + k]) { s->Title[k] = (CHAR)d[n - 125 + k]; k++; } s->Title[k] = 0; }
        if (!s->Artist[0]) { ULONG k = 0; while (k < 30 && d[n - 95 + k]) { s->Artist[k] = (CHAR)d[n - 95 + k]; k++; } s->Artist[k] = 0; }
        if (!s->Album[0]) { ULONG k = 0; while (k < 30 && d[n - 65 + k]) { s->Album[k] = (CHAR)d[n - 65 + k]; k++; } s->Album[k] = 0; }
    }
    for (PCHAR t = s->Title + strlen(s->Title); t > s->Title && t[-1] == ' '; ) *--t = 0;
    for (PCHAR t = s->Artist + strlen(s->Artist); t > s->Artist && t[-1] == ' '; ) *--t = 0;
    for (PCHAR t = s->Album + strlen(s->Album); t > s->Album && t[-1] == ' '; ) *--t = 0;
}
static VOID AddFolder(PCWSTR Dir)
{
    HANDLE h;
    if (!NT_SUCCESS(ZwOpenFile(&h, Dir, FILE_DIRECTORY_FILE))) return;
    PUCHAR buf = ExAllocatePoolWithTag(NonPagedPool, 4096, 'cisM');
    BOOLEAN restart = TRUE;
    ULONG got;
    while (buf && NT_SUCCESS(ZwQueryDirectoryFile(h, buf, 4096, FALSE, restart, &got))) {
        restart = FALSE;
        PFILE_DIRECTORY_INFORMATION d = (PFILE_DIRECTORY_INFORMATION)buf;
        for (;;) {
            WCHAR name[128];
            ULONG nl = MIN(d->FileNameLength / 2, 127u);
            memcpy(name, d->FileName, nl * 2); name[nl] = 0;
            PCWSTR dot = wcsrchr(name, L'.');
            if (!(d->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) && dot && (!_wcsicmp(dot, L".mp3") || !_wcsicmp(dot, L".wav")) && SongCount < MAX_SONGS) {
                SONG *s = &Songs[SongCount];
                memset(s, 0, sizeof(*s));
                ShJoinPath(s->Path, ARRAYSIZE(s->Path), Dir, name);
                PVOID f = NULL; ULONG fn = 0;
                if (!_wcsicmp(dot, L".mp3") && NT_SUCCESS(IoReadWholeFile(s->Path, &f, &fn)) && f) { Tags(f, fn, s); ExFreePool(f); }
                if (!s->Title[0]) { ULONG k = ShUtf16ToUtf8(s->Title, sizeof(s->Title), name, (ULONG)(dot - name)); UNREFERENCED_PARAMETER(k); }
                if (!s->Artist[0]) strcpy(s->Artist, "Unknown artist");
                if (!s->Album[0]) strcpy(s->Album, "Unknown album");
                SongCount++;
            }
            if (!d->NextEntryOffset) break;
            d = (PFILE_DIRECTORY_INFORMATION)((PUCHAR)d + d->NextEntryOffset);
        }
    }
    if (buf) ExFreePool(buf);
    ZwClose(h);
}
static VOID Load(VOID)
{
    if (Loaded) return;
    Loaded = TRUE;
    if (!Songs) Songs = ExAllocatePoolZero(NonPagedPool, sizeof(SONG) * MAX_SONGS, 'cisM');
    if (!Songs) return;
    SongCount = 0;
    AddFolder(L"\\SystemRoot\\MEDIA\\MUSIC");
    WCHAR p[260];
    if (ShGetUserFolder(ShUserFolderNames[UF_MUSIC], p, ARRAYSIZE(p), FALSE)) AddFolder(p);
}

/* ------------------------------------------------------------ painting */
static ULONG ArtColor(PCSTR Album) { ULONG h = 5381; for (PCSTR q = Album; *q; q++) h = h * 33 + (UCHAR)*q; static const ULONG c[6] = { RGB(235, 90, 0), RGB(0, 153, 188), RGB(162, 0, 255), RGB(0, 138, 0), RGB(229, 20, 0), RGB(255, 196, 13) }; return c[h % 6] | 0xFF000000; }
static VOID Art(PSURFACE s, RECT r, PCSTR Album)
{
    ULONG c = ArtColor(Album);
    GdiFillRect(s, r, c);
    LONG w = r.right - r.left;
    for (int k = 0; k < 4; k++) GdiFillRect(s, MakeRect(r.left + w * k / 4, r.top + w * (3 - k) / 5, w / 4, r.bottom - r.top - w * (3 - k) / 5), ARGB(30 + k * 10, 0, 0, 0));   /* a skyline of bars */
    MetroGlyph(s, MG_MUSIC, (r.left + r.right) / 2, r.top + w / 3, WHITE);
}

static VOID Transport(PSHWINDOW w, PSURFACE s, RECT c)
{
    RECT b = MakeRect(c.left, c.bottom - 76, c.right - c.left, 76);
    GdiFillRect(s, b, RGB(12, 12, 12) | 0xFF000000);
    if (Playing >= 0) {
        Art(s, MakeRect(b.left + 16, b.top + 8, 60, 60), Songs[Playing].Album);
        FontDrawFit(s, Apxw.FontUiBold, b.left + 90, b.top + 30, Songs[Playing].Title, WHITE, 300);
        FontDrawFit(s, Apxw.FontUi, b.left + 90, b.top + 52, Songs[Playing].Artist, SOFT, 300);
    } else FontDraw(s, Apxw.FontUi, b.left + 24, b.top + 42, "Pick a song to play it.", SOFT);
    LONG cx = (b.left + b.right) / 2;
    static const int ids[3] = { ID_PREV, ID_PLAY, ID_NEXT };
    for (int k = 0; k < 3; k++) {
        LONG x = cx - 70 + k * 70;
        RECT r = MakeRect(x - 22, b.top + 14, 44, 44);
        if (w->Hot == ids[k]) GdiRoundRect(s, r, 22, ARGB(50, 255, 255, 255), ARGB(50, 255, 255, 255));
        GdiRoundFrame(s, r, 22, WHITE); GdiRoundFrame(s, InflateRectR(r, -1), 21, WHITE);
        MetroGlyph(s, k == 0 ? MG_PREV : k == 2 ? MG_SKIP : (Playing >= 0 && !Paused ? MG_PAUSE : MG_PLAY), x, b.top + 36, WHITE);
        Hit(r, ids[k]);
    }
    /* progress */
    RECT pr = MakeRect(cx + 140, b.top + 36, MAX(100L, b.right - cx - 260), 4);
    GdiFillRect(s, pr, ARGB(60, 255, 255, 255));
    if (Playing >= 0 && Status.Rate) {
        ULONG total = Mp3 ? Mp3Total : Status.Frames;
        if (total) GdiFillRect(s, MakeRect(pr.left, pr.top, (LONG)((ULONGLONG)(pr.right - pr.left) * MIN(Status.Position, total) / total), 4), ACC);
        CHAR t[32];
        ULONG sec = Status.Position / Status.Rate, all = total / Status.Rate;
        _snprintf(t, sizeof(t), "%lu:%02lu / %lu:%02lu", sec / 60, sec % 60, all / 60, all % 60);
        FontDraw(s, Apxw.FontSmall, pr.left, pr.top + 22, t, SOFT);
    }
    if (Shuffle) FontDraw(s, Apxw.FontSmall, pr.right - 120, pr.top + 22, "Shuffle", ACC);
    if (Repeat) FontDraw(s, Apxw.FontSmall, pr.right - 60, pr.top + 22, "Repeat", ACC);
}

static VOID Paint(PSHWINDOW w, PSURFACE s, RECT c)
{
    HitN = 0;
    GdiFillRect(s, c, BG);
    LONG x = c.left + 116 - ScrollX;
    FontDraw(s, MetroFont(42), x + MetroEnter(PageAt, 0) / 2, c.top + 80, "Apex Music Hub", WHITE);
    LONG top = c.top + 140, bottom = c.bottom - 100;
    RECT keep = s->Clip, area = MakeRect(c.left, c.top, c.right - c.left, c.bottom - 76), cc;
    IntersectRect(&cc, &keep, &area);
    GdiSetClip(s, &cc);
    /* now playing */
    LONG e = MetroEnter(PageAt, 1);
    FontDraw(s, MetroFont(26), x + e, top - 8, "now playing", WHITE);
    RECT np = MakeRect(x + e, top + 10, MIN(420L, bottom - top - 10), MIN(420L, bottom - top - 10));
    if (Playing >= 0) {
        Art(s, np, Songs[Playing].Album);
        GdiGradientRect(s, MakeRect(np.left, np.bottom - 120, np.right - np.left, 120), ARGB(0, 0, 0, 0), ARGB(200, 0, 0, 0));
        FontDrawFit(s, MetroFont(28), np.left + 16, np.bottom - 52, Songs[Playing].Title, WHITE, np.right - np.left - 32);
        FontDrawFit(s, Apxw.FontUi, np.left + 18, np.bottom - 24, Songs[Playing].Artist, SOFT, np.right - np.left - 32);
    } else {
        GdiFillRect(s, np, RGB(40, 40, 40) | 0xFF000000);
        MetroGlyph(s, MG_MUSIC, (np.left + np.right) / 2, (np.top + np.bottom) / 2, SOFT);
        FontDraw(s, Apxw.FontUi, np.left + 20, np.bottom - 24, SongCount ? "Nothing playing" : "No music found", SOFT);
    }
    x = np.right + 70 - e;
    /* albums */
    e = MetroEnter(PageAt, 2);
    FontDraw(s, MetroFont(26), x + e, top - 8, "albums", WHITE);
    LONG tile = 150, rows = MAX(1L, (bottom - top - 10) / (tile + 46)), n = 0;
    for (ULONG i = 0; i < SongCount; i++) {
        BOOLEAN seen = FALSE;
        for (ULONG k = 0; k < i; k++) if (!strcmp(Songs[k].Album, Songs[i].Album)) seen = TRUE;
        if (seen) continue;
        RECT r = MakeRect(x + e + (n / rows) * (tile + 12), top + 10 + (n % rows) * (tile + 46), tile, tile);
        if (r.right > c.left && r.left < c.right) {
            Art(s, r, Songs[i].Album);
            if (w->Hot == ID_ALBUM + (int)i) GdiRoundFrame(s, InflateRectR(r, 2), 0, ACC);
            FontDrawFit(s, Apxw.FontUiBold, r.left, r.bottom + 18, Songs[i].Album, WHITE, tile);
            FontDrawFit(s, Apxw.FontSmall, r.left, r.bottom + 34, Songs[i].Artist, SOFT, tile);
        }
        Hit(MakeRect(r.left, r.top, tile, tile + 40), ID_ALBUM + (int)i);
        n++;
    }
    x += ((n + rows - 1) / rows) * (tile + 12) + 60;
    /* artists */
    e = MetroEnter(PageAt, 3);
    FontDraw(s, MetroFont(26), x + e, top - 8, "artists", WHITE);
    n = 0;
    LONG per = MAX(1L, (bottom - top - 10) / 44);
    for (ULONG i = 0; i < SongCount; i++) {
        BOOLEAN seen = FALSE;
        for (ULONG k = 0; k < i; k++) if (!strcmp(Songs[k].Artist, Songs[i].Artist)) seen = TRUE;
        if (seen) continue;
        RECT r = MakeRect(x + e + (n / per) * 280, top + 14 + (n % per) * 44, 270, 40);
        if (w->Hot == ID_ARTIST + (int)i) GdiFillRect(s, r, ARGB(40, 255, 255, 255));
        FontDrawFit(s, MetroFont(20), r.left + 8, r.top + 27, Songs[i].Artist, WHITE, 254);
        Hit(r, ID_ARTIST + (int)i);
        n++;
    }
    x += ((n + per - 1) / per) * 280 + 60;
    /* songs */
    e = MetroEnter(PageAt, 4);
    FontDraw(s, MetroFont(26), x + e, top - 8, "songs", WHITE);
    for (ULONG i = 0; i < SongCount; i++) {
        RECT r = MakeRect(x + e + ((LONG)i / per) * 420, top + 14 + ((LONG)i % per) * 44, 410, 40);
        if (r.left > c.right) { Hit(r, ID_SONG + (int)i); continue; }
        if ((int)i == Playing) GdiFillRect(s, r, ARGB(60, 235, 90, 0));
        else if (w->Hot == ID_SONG + (int)i) GdiFillRect(s, r, ARGB(40, 255, 255, 255));
        FontDrawFit(s, Apxw.FontUi, r.left + 8, r.top + 18, Songs[i].Title, (int)i == Playing ? ACC : WHITE, 390);
        FontDrawFit(s, Apxw.FontSmall, r.left + 8, r.top + 34, Songs[i].Artist, SOFT, 390);
        Hit(r, ID_SONG + (int)i);
    }
    x += ((SongCount + per - 1) / per) * 420 + 60;
    ContentW = x + ScrollX - c.left;
    GdiSetClip(s, &keep);
    Transport(w, s, c);
    if (BarUp) {
        METRO_BUTTON b[2];
        memcpy(b, Bar, sizeof(b));
        b[0].Label = Shuffle ? "Shuffle: on" : "Shuffle: off";
        b[1].Label = Repeat ? "Repeat: on" : "Repeat: off";
        MetroAppBar(s, MakeRect(c.left, c.top, c.right - c.left, c.bottom - 76), b, 2, w->Hot, RGB(40, 40, 40), WHITE, (256 - MetroEase(BarAt, 250)) * 88 / 256);
    }
}

static int HitTest(PSHWINDOW w, LONG x, LONG y, RECT c)
{
    UNREFERENCED_PARAMETER(w);
    if (BarUp) { int h = MetroAppBarHit(MakeRect(c.left, c.top, c.right - c.left, c.bottom - 76), Bar, 2, x, y); if (h) return h; }
    for (int k = HitN - 1; k >= 0; k--) if (PtInRect(&Hits[k].R, x, y)) return Hits[k].Id;
    return 0;
}

static VOID ShowBar(BOOLEAN On) { BarUp = On; BarAt = ShTicks(); if (ShAnimations) ShWantFrames(); }

static VOID Click(PSHWINDOW w, int id, LONG x, LONG y, BOOLEAN Dbl)
{
    UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); UNREFERENCED_PARAMETER(Dbl);
    if (BarUp && id != ID_SHUFFLE && id != ID_REPEAT) ShowBar(FALSE);
    if (id == ID_PLAY) { if (Playing < 0) Play(0); else { Paused = !Paused; Control(Paused ? AUD_STREAM_PAUSE : AUD_STREAM_RESUME); } }
    else if (id == ID_NEXT) Play(NextSong(1) >= 0 ? NextSong(1) : 0);
    else if (id == ID_PREV) Play(Playing > 0 ? Playing - 1 : 0);
    else if (id == ID_SHUFFLE) Shuffle = !Shuffle;
    else if (id == ID_REPEAT) Repeat = !Repeat;
    else if (id >= ID_SONG && id < ID_SONG + (int)SongCount) Play(id - ID_SONG);
    else if (id >= ID_ALBUM && id < ID_ALBUM + (int)SongCount) Play(id - ID_ALBUM);         /* the album's first song */
    else if (id >= ID_ARTIST && id < ID_ARTIST + (int)SongCount) Play(id - ID_ARTIST);
    ShInvalidateWindow(w);
}
static VOID ContextMenu(PSHWINDOW w, int id, LONG x, LONG y) { UNREFERENCED_PARAMETER(id); UNREFERENCED_PARAMETER(x); UNREFERENCED_PARAMETER(y); ShowBar(!BarUp); ShInvalidateWindow(w); }
static VOID Scroll(PSHWINDOW w, LONG d) { RECT c = ShClientRect(w); ScrollX = CLAMP(ScrollX + d, 0L, MAX(0L, ContentW - (c.right - c.left) + 40)); ShInvalidateWindow(w); }
static VOID Wheel(PSHWINDOW w, LONG Delta) { Scroll(w, -Delta * 2); }

static VOID Key(PSHWINDOW w, PKEY_EVENT k)
{
    if (MetroKey(w, k) || k->Up) return;
    if (k->Code == 0x01 && !k->E0) { if (BarUp) { ShowBar(FALSE); ShInvalidateWindow(w); } else MetroClose(w); return; }
    if (k->Code == 0x39) { Click(w, ID_PLAY, 0, 0, FALSE); return; }      /* Space */
    if (k->E0 && k->Code == 0x4D) Scroll(w, 240);
    if (k->E0 && k->Code == 0x4B) Scroll(w, -240);
}

static VOID Tick(PSHWINDOW w)
{
    MetroTick(w);
    if (Playing >= 0 && ShTicks() - LastQuery > 250) {
        LastQuery = ShTicks();
        Query();
        if (Mp3 && Mp3Done < Mp3Total) { ULONG rate = Status.Rate ? Status.Rate : 44100; ULONG want = Status.Position + rate * 6; if (want > Mp3Done) DecodeTo(MIN(want, Mp3Done + rate * 2)); }
        if (!Status.Active && !Paused) { int n = NextSong(1); if (n >= 0) Play(n); else { Stop(); Playing = -1; } }
        if (w->Open && !w->Minimized) ShInvalidateWindow(w);
    }
    if (w->Open && !w->Minimized && (MetroAnimating(PageAt) || MetroAnimating(BarAt))) { ShWantFrames(); ShInvalidateWindow(w); }
}
static VOID Opened(PSHWINDOW w) { Load(); ScrollX = 0; BarUp = FALSE; PageAt = ShTicks(); MetroOpened(w); }
static BOOLEAN QueryClose(PSHWINDOW w) { Stop(); Playing = -1; Loaded = FALSE; return MetroQueryClose(w); }

VOID MusicHubInitialize(VOID)
{
    SHWINDOW *w = &MusicHubWindow;
    MetroInitWindow(w, "Apex Music Hub", StoreIcons.Music16);
    w->Paint = Paint; w->HitTest = HitTest; w->Click = Click; w->Key = Key; w->Wheel = Wheel; w->Tick = Tick; w->Opened = Opened;
    w->ContextMenu = ContextMenu; w->QueryClose = QueryClose;
    ShRegisterWindow(w);
}
