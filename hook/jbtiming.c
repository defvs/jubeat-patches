// jbtiming.dll: per-card timing offsets and more for jubeat ave (L44-011 2023-08-08) and beyond the Ave.
// (L44-013 2025-02-05), loaded with spice2x's Inject DLL Hooks (-k jbtiming.dll). Built with mingw i686, no CRT, kernel32 only (runs on XP Embedded).
//
// The game has two built-in latency values (floats, in 60 Hz frames), reset at each credit:
//   display clock (default 1.0)  markers, beat UI, LEDs, music bar = frame clock - v * 5
//   judge clock   (default 1.6)  judgment                          = bgm_pos - v * 5   (1/300 s units)
// Two independent settings, one per value, in ms on top of the game's default (0 = untouched):
//   AUDIO  +N: markers N ms later against the music (for sound that arrives late)    display += 0.06 * N
//   JUDGE  +N: hits judged N ms later against the music                              judge   += 0.06 * N
// They are kept per card in timing_offsets.txt next to this DLL ("CARDUID:audio:judge" lines).
//
// Buttons on the FREE OPTIONS settings page (empty panels; column,row from the top left; hold to repeat):
//   (2,0) AUDIO -1 ms   (3,0) AUDIO +1 ms   (2,1) JUDGE -1 ms   (3,1) JUDGE +1 ms
// Labels and values are drawn with gftools' debug text at the end of the frame.
//
// Results screen: EARLY and LATE counts of the song just played, over the non-PERFECT hits (GREAT, GOOD, POOR) of
// taps and long-note presses, by the sign of the game's own judge error (the same rule as its GREAT-and-below
// early/late display). Counted from score.dll's score_add_judge, which only the judge calls.
//
// Song abort: hold exactly 3 of the 4 corner panels for 0.5 s during a song. The music stops, every note not judged yet
// is judged MISS through score.dll's own score_add_judge (so score, clear and full combo come out exactly as if the rest
// of the song had been missed: a late abort no longer keeps a clear it did not earn), and the game takes its normal
// song-over path (results), as if the song had reached its end.
#include <windows.h>

#define JB_BASE      0x10000000u
// Build-specific addresses (preferred-base VAs). The build is picked by jubeat.dll's PE TimeDateStamp; an unknown
// build hooks nothing.
typedef struct {
    DWORD stamp; const char *name;
    DWORD card_uid;      // 16 upper-case hex chars, set at card read, empty for guests
    DWORD lat_judge;     // judge clock latency float (default 1.6 frames)
    DWORD lat_display;   // display clock latency float (default 1.0)
    DWORD play_enter;    // MUSIC_PLAY enter, right after sound_bgm_play: add esp,4; xorps xmm0,xmm0
    DWORD fo_input;      // FREE OPTIONS per-frame input, before the exit check: mov ecx,3
    DWORD iat_statemap;  // gftools GFInputDDevGetStateMap
    DWORD iat_se_play;   // sound.dll sound_se_play
    DWORD iat_glfinish;  // the frame tail calls exactly one of these two
    DWORD iat_glflush;
    DWORD font_face;     // the game's debug font face (Shift-JIS)
    DWORD iat_add_judge; // score.dll score_add_judge(score, grade), called only by the judge:
    DWORD call_tap;      //   tap note          } call [iat_add_judge]; the judge's [ebp - judge_err] holds the error
    DWORD call_hold;     //   long note press   } (1/300 s, + = late); the third call (release) is not counted
    DWORD judge_err;     //   2023 [ebp-8]; 2025 keeps the chosen error (short-trigger one included) in [ebp-0x10]
    DWORD result_call;   // MUSIC_RESULT render message (every frame of the results screen): call result_fn
    DWORD result_fn;
    const char *result_bytes;
    DWORD end_call;      // MUSIC_PLAY per frame: call [iat_bgm_pos]; song over once that is >= the charts' end
    DWORD iat_bgm_pos;   // sound.dll sound_bgm_get_position
    DWORD iat_bgm_stop;  // sound.dll sound_bgm_stop (no-op unless playing; MUSIC_PLAY's leave calls it too)
} build_t;
static const build_t builds[] = {
    { 0x64cb3e88, "L44-011-2023080800",
      0x10fadbd8, 0x10f9b610, 0x10f9b614, 0x10098a98, 0x100405b8, 0x10230ac0, 0x102311dc, 0x1023017c, 0x10230180,
      0x1029c5dc, 0x10231074, 0x10099d6a, 0x10099a06, 8, 0x1009c78b, 0x100a3b50, "e8c0730000",
      0x10098b4b, 0x102311d0, 0x102311e0 },
    { 0x67a05b54, "L44-013-2025020500",
      0x10fc1eb8, 0x10faf820, 0x10faf824, 0x1009dff8, 0x100425ce, 0x10242ac0, 0x102431f0, 0x1024217c, 0x10242180,
      0x102af6c0, 0x10243088, 0x1009f307, 0x1009ef81, 0x10, 0x100a1d5b, 0x100a94c0, "e860770000",
      0x1009e0ab, 0x102431e4, 0x102431f4 },
};
static const build_t *B;
#define CARD_UID      (B->card_uid)
#define LAT_JUDGE     (B->lat_judge)
#define LAT_DISPLAY   (B->lat_display)
#define PLAY_ENTER    (B->play_enter)
#define FO_INPUT      (B->fo_input)
#define IAT_STATEMAP  (B->iat_statemap)
#define IAT_SE_PLAY   (B->iat_se_play)
#define IAT_GLFINISH  (B->iat_glfinish)
#define IAT_GLFLUSH   (B->iat_glflush)
#define FONT_FACE     (B->font_face)
#define IAT_ADD_JUDGE (B->iat_add_judge)
#define CALL_TAP      (B->call_tap)
#define CALL_HOLD     (B->call_hold)
#define JUDGE_ERR     (B->judge_err)
#define RESULT_CALL   (B->result_call)
#define RESULT_FN     (B->result_fn)
#define END_CALL      (B->end_call)
#define IAT_BGM_POS   (B->iat_bgm_pos)
#define IAT_BGM_STOP  (B->iat_bgm_stop)
#define CORNERS      0x9009u       // panel bits 1 << (col + 4 * row): (0,0) (3,0) (0,3) (3,3)
#define ABORT_FRAMES 30            // 0.5 s at 60 Hz
#define SE_CHANGE    0x90005       // FREE OPTIONS item change
#define SE_LIMIT     0x12          // buzz
// the last note of the tightest chart ends 65 units (217 ms) before the song end, which is not shifted
#define OFS_MIN      (-150)
#define OFS_MAX      150
#define MAX_CARDS    512
enum { AUDIO, JUDGE };

static BYTE *base;
#define VA(x) (base + ((x) - JB_BASE))

// ---------------------------------------------------------------------------------------------- tiny libc
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static char *scpy(char *d, const char *s) { while ((*d = *s)) d++, s++; return d; }
static char *sint(char *d, int v)
{
    char t[12]; int n = 0; unsigned u = v < 0 ? -(unsigned)v : (unsigned)v;
    if (v < 0) *d++ = '-';
    do t[n++] = '0' + u % 10; while (u /= 10);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}

// ---------------------------------------------------------------------------------------------- log
static char log_path[MAX_PATH];
static void logs(const char *a, const char *b, int v, int has_v)
{
    char line[256], *p = line;
    HANDLE h = CreateFileA(log_path, FILE_APPEND_DATA, FILE_SHARE_READ, 0, OPEN_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    p = scpy(p, a);
    if (b) p = scpy(p, b);
    if (has_v) p = sint(p, v);
    p = scpy(p, "\r\n");
    DWORD w; WriteFile(h, line, p - line, &w, 0);
    CloseHandle(h);
}
#define LOG(s) logs(s, 0, 0, 0)

// ---------------------------------------------------------------------------------------------- offsets file
typedef struct { char uid[17]; int ms[2]; } card;
static card cards[MAX_CARDS];
static int ncards, def_ms[2];
static char ofs_path[MAX_PATH], tmp_path[MAX_PATH];
static char cur_uid[17];   // card the current values belong to ("" = guest / no card)
static int cur[2], have_cur, dirty;

static int clamp(int v) { return v < OFS_MIN ? OFS_MIN : v > OFS_MAX ? OFS_MAX : v; }

// signed decimal; returns the char after it, or 0
static const char *parse_int(const char *p, int *out)
{
    int neg = 0, v = 0, digits = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '+' || *p == '-') neg = *p++ == '-';
    while (*p >= '0' && *p <= '9' && digits < 6) v = v * 10 + (*p++ - '0'), digits++;
    while (*p == ' ' || *p == '\t') p++;
    if (!digits) return 0;
    *out = clamp(neg ? -v : v);
    return p;
}

// "audio:judge" (judge may be missing = 0)
static int parse_pair(const char *p, int ms[2])
{
    ms[0] = ms[1] = 0;
    if (!(p = parse_int(p, &ms[0]))) return 0;
    if (*p == ':' && !(p = parse_int(p + 1, &ms[1]))) return 0;
    return !*p || *p == '\r' || *p == '\n';
}

static void load_file(void)
{
    static char buf[64 * 1024];
    DWORD got = 0;
    ncards = 0; def_ms[0] = def_ms[1] = 0;
    HANDLE h = CreateFileA(ofs_path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    ReadFile(h, buf, sizeof buf - 1, &got, 0);
    CloseHandle(h);
    buf[got] = 0;
    for (char *line = buf; *line;) {
        char *end = line;
        while (*end && *end != '\n') end++;
        char next = *end; *end = 0;
        char *colon = line;
        while (*colon && *colon != ':') colon++;
        if (*line != '#' && *colon == ':') {
            *colon = 0;
            int ms[2];
            if (parse_pair(colon + 1, ms)) {
                if (seq(line, "default")) def_ms[0] = ms[0], def_ms[1] = ms[1];
                else if (slen(line) == 16 && ncards < MAX_CARDS) {
                    memcpy(cards[ncards].uid, line, 17);
                    cards[ncards].ms[0] = ms[0], cards[ncards++].ms[1] = ms[1];
                }
            }
        }
        line = next ? end + 1 : end;
    }
}

static char *put_pair(char *p, const char *name, const int ms[2])
{
    p = scpy(p, name); *p++ = ':'; p = sint(p, ms[0]); *p++ = ':'; p = sint(p, ms[1]);
    return scpy(p, "\r\n");
}

static void save_file(void)
{
    static char buf[64 * 1024];
    char *p = buf;
    p = scpy(p, "# jubeat timing offsets per card, in ms: CARD:audio:judge\r\n"
                "# audio + = markers later against the music; judge + = hits judged later against the music\r\n");
    p = put_pair(p, "default", def_ms);
    for (int i = 0; i < ncards; i++) p = put_pair(p, cards[i].uid, cards[i].ms);
    HANDLE h = CreateFileA(tmp_path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) { LOG("save: cannot create temp file"); return; }
    DWORD w = 0;
    BOOL ok = WriteFile(h, buf, p - buf, &w, 0) && w == (DWORD)(p - buf);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || !MoveFileExA(tmp_path, ofs_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        LOG("save: write failed");
}

// the card in the reader right now: 16 hex chars, or "" for a guest
static void read_uid(char out[17])
{
    const char *s = (const char *)VA(CARD_UID);
    for (int i = 0; i < 16; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))) { out[0] = 0; return; }
        out[i] = c;
    }
    out[16] = 0;
}

static void log_values(const char *what)
{
    char t[64], *p = scpy(t, what);
    p = scpy(p, " audio "); p = sint(p, cur[AUDIO]); p = scpy(p, " judge "); sint(p, cur[JUDGE]);
    LOG(t);
}

// values for whoever is playing; re-reads the file when the card changes
static void refresh(void)
{
    char uid[17];
    read_uid(uid);
    if (have_cur && seq(uid, cur_uid)) return;
    load_file();
    memcpy(cur_uid, uid, 17);
    cur[0] = def_ms[0], cur[1] = def_ms[1];
    for (int i = 0; i < ncards; i++)
        if (seq(cards[i].uid, uid)) cur[0] = cards[i].ms[0], cur[1] = cards[i].ms[1];
    have_cur = 1;
    dirty = 0;
    log_values(uid[0] ? "card in:" : "guest:");
}

// write the current card's values to the file if they changed (guests are never saved)
static void flush(void)
{
    if (!dirty) return;
    dirty = 0;
    if (!cur_uid[0]) return;
    load_file();   // keep other cards' lines as they are on disk
    int i = 0;
    while (i < ncards && !seq(cards[i].uid, cur_uid)) i++;
    if (i == ncards) {
        if (ncards == MAX_CARDS) { LOG("save: card table full"); return; }
        memcpy(cards[ncards++].uid, cur_uid, 17);
    }
    cards[i].ms[0] = cur[0], cards[i].ms[1] = cur[1];
    save_file();
    log_values("saved:");
}

// ---------------------------------------------------------------------------------------------- apply
volatile int n_early, n_late;   // this song, shown on its results screen

static int abort_hold, aborted;   // song abort, see jb_end_pos
#define MAX_SCORES 4
static void *scores[MAX_SCORES];   // score contexts the judge used this song (one per playing player)
static int n_scores;

void __cdecl jb_apply(void)
{
    n_early = n_late = 0;
    abort_hold = aborted = 0;
    n_scores = 0;
    flush();
    refresh();
    *(volatile float *)VA(LAT_DISPLAY) = 1.0f + 0.06f * cur[AUDIO];
    *(volatile float *)VA(LAT_JUDGE) = 1.6f + 0.06f * cur[JUDGE];
}

// MUSIC_PLAY enter: replaces "add esp,4; xorps xmm0,xmm0" with "call thunk_play; nop"
__asm__(
    ".globl _thunk_play\n"
    "_thunk_play:\n"
    "    pushal\n"
    "    pushfl\n"
    "    call _jb_apply\n"
    "    popfl\n"
    "    popal\n"
    "    xorps %xmm0, %xmm0\n"
    "    ret $4\n");
extern void thunk_play(void);

// ---------------------------------------------------------------------------------------------- buttons
typedef unsigned (__cdecl *statemap_fn)(int dev, int kind);
typedef void (__cdecl *se_fn)(int id);
static volatile int show;   // FREE OPTIONS took input this frame: draw the overlay
static int hold;
static const struct { unsigned bit; int which, dir; } buttons[4] = {
    {0x04, AUDIO, -1}, {0x08, AUDIO, +1},   // (2,0) (3,0)
    {0x40, JUDGE, -1}, {0x80, JUDGE, +1},   // (2,1) (3,1)
};

static void se(int id) { (*(se_fn *)VA(IAT_SE_PLAY))(id); }

static void step(int which, int dir, int fresh)
{
    int nv = clamp(cur[which] + dir);
    if (nv == cur[which]) { if (fresh) se(SE_LIMIT); return; }
    cur[which] = nv;
    dirty = 1;
    se(SE_CHANGE);
}

void __cdecl jb_free_options(void)
{
    statemap_fn map = *(statemap_fn *)VA(IAT_STATEMAP);
    unsigned down = map(2, 3), held = map(2, 0);
    int i;
    refresh();
    for (i = 0; i < 4 && !(down & buttons[i].bit); i++) {}
    if (i < 4) {
        hold = 0;
        step(buttons[i].which, buttons[i].dir, 1);
    } else {
        for (i = 0; i < 4 && !(held & buttons[i].bit); i++) {}
        if (i == 4) hold = 0;
        else if (++hold >= 30 && hold % 4 == 2) step(buttons[i].which, buttons[i].dir, 0);
    }
    show = 1;
}

// replaces "mov ecx,3" (flags are dead there: the next instruction is a call)
__asm__(
    ".globl _thunk_free_options\n"
    "_thunk_free_options:\n"
    "    pushal\n"
    "    call _jb_free_options\n"
    "    popal\n"
    "    movl $3, %ecx\n"
    "    ret\n");
extern void thunk_free_options(void);

// ---------------------------------------------------------------------------------------------- song abort
typedef int (__cdecl *pos_fn)(void);
typedef void (__cdecl *stop_fn)(void);
typedef void (__cdecl *judge_fn)(void *score, int grade);
typedef int (__cdecl *events_fn)(void *score);
typedef int (__cdecl *judges_fn)(void *score, int grade);
void *real_add_judge;               // score.dll score_add_judge (the IAT slot's own value, before our thunk)
static events_fn sc_events;         // score.dll score_get_nr_play_events: notes (judge events) of the chart
static judges_fn sc_judges;         // score.dll score_get_nr_judges(score, grade): judged so far with that grade

static void note_score(void *s)
{
    for (int i = 0; i < n_scores; i++) if (scores[i] == s) return;
    if (n_scores < MAX_SCORES) scores[n_scores++] = s;
}

// at the abort: judge every note not judged yet as MISS (grade 1), as the judge does for a note that passes unhit.
// The judge does not run again in this song (MUSIC_PLAY takes the song-over path from now on).
static void miss_rest(void)
{
    if (!real_add_judge || !sc_events || !sc_judges) { LOG("song aborted (notes left not judged: early/late hook off)"); return; }
    int total = 0;
    for (int i = 0; i < n_scores; i++) {
        int left = sc_events(scores[i]);
        for (int g = 1; g <= 5; g++) left -= sc_judges(scores[i], g);
        if (left <= 0 || left > 100000) continue;
        total += left;
        while (left--) ((judge_fn)real_add_judge)(scores[i], 1);
    }
    logs("song aborted, notes judged MISS: ", 0, total, 1);
}

// replaces MUSIC_PLAY's "call [sound_bgm_get_position]" before its song-over check (only eax is used after it)
int __cdecl jb_end_pos(void)
{
    int pos = (*(pos_fn *)VA(IAT_BGM_POS))();
    unsigned off = ~(*(statemap_fn *)VA(IAT_STATEMAP))(2, 1) & CORNERS;   // corners not held this frame
    if (off && !(off & (off - 1))) {                                     // exactly one corner up
        if (!aborted && ++abort_hold >= ABORT_FRAMES) {
            aborted = 1;
            (*(stop_fn *)VA(IAT_BGM_STOP))();
            miss_rest();
        }
    } else
        abort_hold = 0;
    return aborted ? 0x7fffffff : pos;
}

// ---------------------------------------------------------------------------------------------- early / late
void __cdecl jb_count(BYTE *ret, void *score, int grade, const BYTE *frame)
{
    if (ret != VA(CALL_TAP) + 6 && ret != VA(CALL_HOLD) + 6) return;
    note_score(score);
    if (grade < 2 || grade > 4) return;   // 5 PERFECT, 4 GREAT, 3 GOOD, 2 POOR, 1 MISS
    int err = *(const int *)(frame - JUDGE_ERR);
    if (err < 0) n_early++;
    else if (err > 0) n_late++;
}

// in the IAT slot: count, then run score_add_judge as is (all registers and the stack untouched)
__asm__(
    ".globl _thunk_add_judge\n"
    "_thunk_add_judge:\n"
    "    pushal\n"              // 32 bytes: return address at 32(%esp), score 36, grade 40
    "    pushl %ebp\n"          // the judge's frame
    "    pushl 44(%esp)\n"      // grade
    "    pushl 44(%esp)\n"      // score
    "    pushl 44(%esp)\n"      // return address
    "    call _jb_count\n"
    "    addl $16, %esp\n"
    "    popal\n"
    "    jmp *_real_add_judge\n");
extern void thunk_add_judge(void);

// MUSIC_RESULT render: flag this frame, then the original call
volatile int res_show;
void *result_fn;
__asm__(
    ".globl _thunk_result\n"
    "_thunk_result:\n"
    "    movl $1, _res_show\n"
    "    jmp *_result_fn\n");
extern void thunk_result(void);

// ---------------------------------------------------------------------------------------------- overlay
typedef struct { BYTE b[0x30]; } font_attr;
static struct {
    void (__cdecl *ready_state)(void);
    void (__cdecl *screen)(int x, int y, int w, int h);
    void (__cdecl *set_cap)(unsigned cap, unsigned bit, int on);
    void (__cdecl *blend)(int s, int d);
    HFONT (__cdecl *create_font)(LONG w, LONG h, BYTE charset, BYTE pitch, const char *face);
    void (__cdecl *attr_clear)(font_attr *a);
    void (__cdecl *attr_font)(font_attr *a, HFONT f, int w, int h);
    void (__cdecl *attr_origin)(font_attr *a, int x, int y);
    void (__cdecl *put_begin)(font_attr *a);
    void (__cdecl *attr_pos)(font_attr *a, float x, float y);
    void (__cdecl *attr_anchor)(font_attr *a, int x, int y);
    void (__cdecl *attr_color)(font_attr *a, int r, int g, int b, int al);
    void (__cdecl *puts)(font_attr *a, void *scratch, unsigned size, unsigned rect[4], const char *text);
    void (__cdecl *put_end)(void);
    float (__cdecl *panel_left)(int col);
    float (__cdecl *panel_top)(int row);
} gf;
static int gf_ok;
static void (WINAPI *real_glfinish)(void), (WINAPI *real_glflush)(void);

typedef struct { HFONT f; int w, h; } font;
static font f_label = {0, 13, 26}, f_value = {0, 16, 32}, f_sign = {0, 24, 48}, f_count = {0, 9, 18};
static BYTE *scratch;
#define SCRATCH 0x100000

// ax: 0 = text starts at x, 1 = centred on x, 2 = text ends at x (always centred vertically on y)
static void text_at(font *f, float x, float y, const char *s, int ax, int r, int g, int b)
{
    font_attr a;
    unsigned rect[4];
    if (!f->f) f->f = gf.create_font(f->w, f->h, 0x80, 1, (const char *)VA(FONT_FACE));
    if (!f->f) return;
    gf.attr_clear(&a);
    gf.attr_font(&a, f->f, f->w, f->h + 8);   // line box: the cab font rounds some sizes 1 px taller (32 -> 33), and
                                              // gftools drops every glyph taller than the box
    gf.attr_origin(&a, 0, 2);
    gf.put_begin(&a);
    gf.attr_anchor(&a, ax, 1);
    gf.attr_color(&a, 0, 0, 0, 255);
    gf.attr_pos(&a, x + 2, y + 2);
    gf.puts(&a, scratch, SCRATCH, rect, s);
    gf.attr_color(&a, r, g, b, 255);
    gf.attr_pos(&a, x, y);
    gf.puts(&a, scratch, SCRATCH, rect, s);
    gf.put_end();
}
static void text(font *f, float x, float y, const char *s) { text_at(f, x, y, s, 1, 255, 255, 255); }

// one button: name, current value, sign
static void button(int col, int row, const char *name, int ms, const char *sign)
{
    char v[16], *p = v;
    if (ms > 0) *p++ = '+';
    p = sint(p, ms);
    scpy(p, " ms");
    float x = gf.panel_left(col) + 80, y = gf.panel_top(row) + 80;
    text(&f_label, x, y - 52, name);
    text(&f_value, x, y - 12, v);
    text(&f_sign, x, y + 40, sign);
}

// results screen: two more rows under the game's judgment list (panel (0,2)), at the top of panel (0,3), in the
// list's layout: label from the left, number to the right
static void counts(void)
{
    float l = gf.panel_left(0), t = gf.panel_top(3);
    char n[12];
    text_at(&f_count, l + 16, t + 25, "EARLY", 0, 90, 170, 255);
    sint(n, n_early);
    text_at(&f_count, l + 145, t + 25, n, 2, 255, 255, 255);
    text_at(&f_count, l + 16, t + 52, "LATE", 0, 255, 120, 90);
    sint(n, n_late);
    text_at(&f_count, l + 145, t + 52, n, 2, 255, 255, 255);
}

static void overlay(void)
{
    int fo = show, rs = res_show;
    show = res_show = 0;
    if (!fo) flush();   // not on FREE OPTIONS (any more): save changed values
    if (!(fo || rs) || !gf_ok) return;
    if (!scratch && !(scratch = VirtualAlloc(0, SCRATCH, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return;
    gf.ready_state();
    gf.screen(0, 0, 768, 1360);
    gf.set_cap(0xde1, 0x10, 0);   // GL_TEXTURE_2D off
    gf.set_cap(0xbe2, 0x2, 1);    // GL_BLEND on
    gf.blend(0x302, 0x303);
    if (fo) {
        button(2, 0, "AUDIO", cur[AUDIO], "-");
        button(3, 0, "AUDIO", cur[AUDIO], "+");
        button(2, 1, "JUDGE", cur[JUDGE], "-");
        button(3, 1, "JUDGE", cur[JUDGE], "+");
    }
    if (rs) counts();
}

static void WINAPI my_glfinish(void) { overlay(); real_glfinish(); }
static void WINAPI my_glflush(void) { overlay(); real_glflush(); }

static FARPROC sym(HMODULE m, const char *name)
{
    FARPROC f = m ? GetProcAddress(m, name) : 0;
    if (!f) { gf_ok = 0; logs("missing export ", name, 0, 0); }
    return f;
}

static void resolve_gf(void)
{
    HMODULE g = GetModuleHandleA("gftools.dll"), l = GetModuleHandleA("layout.dll");
    gf_ok = 1;
    *(FARPROC *)&gf.ready_state = sym(g, "GFDrawReadyState");
    *(FARPROC *)&gf.screen = sym(g, "GFDrawScreen");
    *(FARPROC *)&gf.set_cap = sym(g, "GFDrawSetCapability");
    *(FARPROC *)&gf.blend = sym(g, "GFDrawBlendFunc");
    *(FARPROC *)&gf.create_font = sym(g, "GFWin32FontHandleCreateFont");
    *(FARPROC *)&gf.attr_clear = sym(g, "GFWin32FontAttrClear");
    *(FARPROC *)&gf.attr_font = sym(g, "GFWin32FontAttrSetFont");
    *(FARPROC *)&gf.attr_origin = sym(g, "GFWin32FontAttrSetAnchorOrigin");
    *(FARPROC *)&gf.put_begin = sym(g, "GFWin32FontPutBegin");
    *(FARPROC *)&gf.attr_pos = sym(g, "GFWin32FontAttrSetPosition");
    *(FARPROC *)&gf.attr_anchor = sym(g, "GFWin32FontAttrSetAnchor");
    *(FARPROC *)&gf.attr_color = sym(g, "GFWin32FontAttrSetColor");
    *(FARPROC *)&gf.puts = sym(g, "GFWin32FontPuts");
    *(FARPROC *)&gf.put_end = sym(g, "GFWin32FontPutEnd");
    *(FARPROC *)&gf.panel_left = sym(l, "LayoutGetPanelLeft");
    *(FARPROC *)&gf.panel_top = sym(l, "LayoutGetPanelTop");
}

// ---------------------------------------------------------------------------------------------- patching
static int patch_iat(DWORD slot, void *mine, void **real)
{
    void **at = (void **)VA(slot);
    DWORD old;
    if (!*at || !VirtualProtect(at, 4, PAGE_READWRITE, &old)) return 0;
    *real = *at;
    *at = mine;
    VirtualProtect(at, 4, old, &old);
    return 1;
}

// "call target" over len (>= 5) bytes at va, the rest nops
static int write_call(DWORD va, int len, void *target)
{
    BYTE *at = VA(va);
    DWORD old;
    if (!VirtualProtect(at, len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    at[0] = 0xe8;
    *(DWORD *)(at + 1) = (DWORD)((BYTE *)target - (at + 5));
    for (int i = 5; i < len; i++) at[i] = 0x90;
    VirtualProtect(at, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, len);
    return 1;
}

static int patch_call(DWORD va, const char *expect_hex, int len, void *target)
{
    BYTE *at = VA(va);
    for (int i = 0; i < len; i++) {
        int hi = expect_hex[2 * i], lo = expect_hex[2 * i + 1];
        hi = hi <= '9' ? hi - '0' : hi - 'a' + 10;
        lo = lo <= '9' ? lo - '0' : lo - 'a' + 10;
        if (at[i] != (BYTE)(hi << 4 | lo)) { logs("hook: unexpected bytes at ", 0, (int)va, 1); return 0; }
    }
    return write_call(va, len, target);
}

// the 6 bytes at va are "call [slot]" (FF 15 + the relocated slot address)
static int call_is_iat(DWORD va, DWORD slot)
{
    const BYTE *at = VA(va);
    if (at[0] == 0xff && at[1] == 0x15 && *(BYTE *const *)(at + 2) == VA(slot)) return 1;
    logs("hook: unexpected bytes at ", 0, (int)va, 1);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID unused)
{
    (void)unused;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    char dir[MAX_PATH];
    DWORD n = GetModuleFileNameA(self, dir, MAX_PATH);
    while (n && dir[n - 1] != '\\' && dir[n - 1] != '/') n--;
    dir[n] = 0;
    scpy(scpy(log_path, dir), "jbtiming.log");
    scpy(scpy(ofs_path, dir), "timing_offsets.txt");
    scpy(scpy(tmp_path, dir), "timing_offsets.tmp");
    base = (BYTE *)GetModuleHandleA("jubeat.dll");
    if (!base) { LOG("jubeat.dll not loaded, nothing hooked"); return TRUE; }
    DWORD stamp = ((IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew))->FileHeader.TimeDateStamp;
    for (unsigned i = 0; i < sizeof builds / sizeof builds[0]; i++)
        if (builds[i].stamp == stamp) B = &builds[i];
    if (!B) { logs("unknown jubeat.dll build, nothing hooked: TimeDateStamp ", 0, (int)stamp, 1); return TRUE; }
    logs("build ", B->name, 0, 0);
    int ok = patch_call(PLAY_ENTER, "83c4040f57c0", 6, thunk_play);
    LOG(ok ? "hooked: play start" : "NOT hooked: play start");
    if (!ok) return TRUE;   // unknown jubeat.dll: leave everything alone
    resolve_gf();
    int btn = patch_call(FO_INPUT, "b903000000", 5, thunk_free_options);
    LOG(btn ? "hooked: FREE OPTIONS buttons" : "NOT hooked: FREE OPTIONS buttons");
    if (btn && gf_ok && patch_iat(IAT_GLFINISH, (void *)my_glfinish, (void **)&real_glfinish)
            && patch_iat(IAT_GLFLUSH, (void *)my_glflush, (void **)&real_glflush))
        LOG("hooked: overlay");
    else {
        LOG("NOT hooked: overlay");
        return TRUE;
    }
    int cnt = call_is_iat(CALL_TAP, IAT_ADD_JUDGE) && call_is_iat(CALL_HOLD, IAT_ADD_JUDGE)
              && *(FARPROC *)VA(IAT_ADD_JUDGE) == GetProcAddress(GetModuleHandleA("score.dll"), "score_add_judge");
    result_fn = VA(RESULT_FN);
    if (cnt && patch_call(RESULT_CALL, B->result_bytes, 5, thunk_result)
            && patch_iat(IAT_ADD_JUDGE, (void *)thunk_add_judge, &real_add_judge)) {
        LOG("hooked: early/late");
        HMODULE sc = GetModuleHandleA("score.dll");
        sc_events = (events_fn)(void *)GetProcAddress(sc, "score_get_nr_play_events");
        sc_judges = (judges_fn)(void *)GetProcAddress(sc, "score_get_nr_judges");
    }
    else
        LOG("NOT hooked: early/late");
    if (call_is_iat(END_CALL, IAT_BGM_POS) && *(void **)VA(IAT_BGM_STOP) && write_call(END_CALL, 6, (void *)jb_end_pos))
        LOG("hooked: song abort");
    else
        LOG("NOT hooked: song abort");
    return TRUE;
}
