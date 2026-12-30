#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <time.h>
#include <curl/curl.h>
#include <minizip/unzip.h>
#define APP_VERSION "0.3"
#include <errno.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#include <strings.h>

#define MAX 256
#define ROWS 30
static PadState pad;
static char names[MAX][256];
static u64 ids[MAX];
static char status[128] = "";

/* Cyrillic glyphs, CP1251 positions: 0xA8, 0xB8, 0xC0..0xFF */
static const u16 cyr[66][16] = {
{0x630,0x1FF8,0x1FFC,0x1E00,0x1C00,0x1FF8,0x1FF8,0x1E00,0x1C00,0x1C00,0x1FFC,0x1FFC,0x0,0x0,0x0,0x0},
{0x0,0x770,0x730,0x0,0x7F0,0x1FF8,0x3C1C,0x3FFC,0x3FFC,0x3C00,0x1FFC,0xFFC,0x0,0x0,0x0,0x0},
{0x0,0x3C0,0x7E0,0x7E0,0x7F0,0xE70,0xE70,0x1E78,0x1FF8,0x3C3C,0x381C,0x781E,0x0,0x0,0x0,0x0},
{0x0,0x1FF8,0x1FFC,0x1C00,0x1C00,0x1FC0,0x1FF8,0x1C7C,0x1C1C,0x1C3C,0x1FFC,0x1FF0,0x0,0x0,0x0,0x0},
{0x0,0x1FC0,0x3FF8,0x3C3C,0x3C3C,0x3FF8,0x3FF0,0x3C3C,0x3C1C,0x3C1C,0x3FFC,0x3FF0,0x0,0x0,0x0,0x0},
{0x0,0xFFC,0x1FFC,0x1E00,0x1E00,0x1E00,0x1E00,0x1E00,0x1E00,0x1E00,0x1E00,0x1E00,0x0,0x0,0x0,0x0},
{0x0,0xFF8,0x1FF8,0x1E38,0x1E38,0x1E38,0x1E38,0x1E38,0x1E38,0x1E38,0x7FFE,0x7FFE,0x780E,0x780E,0x0,0x0},
{0x0,0x1FF8,0x1FFC,0x1E00,0x1C00,0x1FF8,0x1FF8,0x1E00,0x1C00,0x1C00,0x1FFC,0x1FFC,0x0,0x0,0x0,0x0},
{0x0,0x318E,0x39DE,0x3DDC,0x1FF8,0xFF0,0xFF0,0x1FF8,0x1FF8,0x39DC,0x39DE,0x71CE,0x0,0x0,0x0,0x0},
{0x0,0xFE0,0x1FF8,0x78,0x38,0x3F0,0x7F0,0x78,0x3C,0x3C,0x3FF8,0x3FF0,0x0,0x0,0x0,0x0},
{0x0,0x183C,0x387C,0x387C,0x38FC,0x38DC,0x39DC,0x3B9C,0x3F1C,0x3F1C,0x3E1C,0x3C1C,0x0,0x0,0x0,0x0},
{0x3C0,0x183C,0x387C,0x387C,0x38FC,0x38DC,0x39DC,0x3B9C,0x3F1C,0x3F1C,0x3E1C,0x3C1C,0x0,0x0,0x0,0x0},
{0x0,0x181C,0x3C3C,0x3CF0,0x3DE0,0x3FC0,0x3FC0,0x3FE0,0x3CF0,0x3C78,0x3C3C,0x3C1E,0x0,0x0,0x0,0x0},
{0x0,0xFF8,0xFFC,0xE3C,0xE3C,0xE3C,0xE3C,0xE3C,0x1E3C,0x1E3C,0x7C3C,0x783C,0x0,0x0,0x0,0x0},
{0x0,0x3C3C,0x3E3C,0x3E7C,0x3F7C,0x3FFC,0x3BDC,0x3BDC,0x381C,0x381C,0x381C,0x381C,0x0,0x0,0x0,0x0},
{0x0,0x1C18,0x1C3C,0x1C3C,0x1C3C,0x1FFC,0x1FFC,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x0,0x0,0x0,0x0},
{0x0,0x3E0,0xFF0,0x1E78,0x3C3C,0x3C1C,0x3C1C,0x3C1C,0x3C3C,0x1C3C,0x1FF8,0x7F0,0x0,0x0,0x0,0x0},
{0x0,0x1FF8,0x1FFC,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x1C3C,0x0,0x0,0x0,0x0},
{0x0,0x1FC0,0x1FF8,0x1C7C,0x1C1C,0x1C3C,0x1FFC,0x1FF0,0x1C00,0x1C00,0x1C00,0x1C00,0x0,0x0,0x0,0x0},
{0x0,0x1F8,0x7F8,0xF08,0x1E00,0x1C00,0x1C00,0x1C00,0x1E00,0x1E00,0xFF8,0x3F8,0x0,0x0,0x0,0x0},
{0x0,0x3FFC,0x3FFC,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x0,0x0,0x0,0x0},
{0x0,0x300C,0x3C1C,0x1E3C,0xE78,0x7F0,0x7F0,0x3E0,0x1C0,0x3C0,0x1F80,0x1F00,0x0,0x0,0x0,0x0},
{0x0,0x180,0x7F0,0x1FF8,0x39DC,0x79CE,0x71CE,0x79CE,0x39DE,0x1FFC,0xFF0,0x1C0,0x0,0x0,0x0,0x0},
{0x0,0x381C,0x3C3C,0x1E78,0xFF0,0x7E0,0x3C0,0x7E0,0xFF0,0xE78,0x1C3C,0x381E,0x0,0x0,0x0,0x0},
{0x0,0x3838,0x3838,0x3838,0x3838,0x3838,0x3838,0x3838,0x3838,0x3838,0x3FFE,0x3FFE,0x1E,0x1E,0x0,0x0},
{0x0,0x381C,0x3C1C,0x3C1C,0x3C1C,0x3C3C,0x1FFC,0xF9C,0x1C,0x1C,0x1C,0x1C,0x0,0x0,0x0,0x0},
{0x0,0x318C,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x3FFC,0x3FFC,0x0,0x0,0x0,0x0},
{0x0,0x318C,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x3FFE,0x3FFE,0xE,0xE,0x0,0x0},
{0x0,0x3E00,0x7F00,0xF00,0xF00,0xF00,0xFF8,0xF3C,0xF1E,0xF1E,0xFFC,0xFF0,0x0,0x0,0x0,0x0},
{0x0,0x300C,0x780E,0x780E,0x780E,0x780E,0x7FCE,0x79EE,0x78EE,0x79EE,0x7FCE,0x7F0E,0x0,0x0,0x0,0x0},
{0x0,0x1800,0x3C00,0x3C00,0x3C00,0x3F80,0x3FF8,0x3C7C,0x3C3C,0x3C3C,0x3FF8,0x3FF0,0x0,0x0,0x0,0x0},
{0x0,0xF80,0x1FE0,0x18F0,0x78,0x38,0xFF8,0xFF8,0x38,0x78,0x1FF0,0x1FE0,0x0,0x0,0x0,0x0},
{0x0,0x7070,0x79FC,0x79DE,0x7B9E,0x7F8E,0x7F8E,0x7F8E,0x7B8E,0x7BDE,0x79FC,0x78F8,0x0,0x0,0x0,0x0},
{0x0,0x1FC,0xFFE,0x1F1E,0x1C1E,0x1E1E,0xFFE,0x7FE,0x79E,0xF1E,0x1E1E,0x3C1E,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0xFF0,0x1FF8,0x3C,0x1FFC,0x3FFC,0x3C3C,0x3FFC,0x1FFC,0x0,0x0,0x0,0x0},
{0x0,0x7F0,0x1F80,0x3800,0x3FF0,0x3FF8,0x3C3C,0x3C1C,0x3C1C,0x3C3C,0x1FF8,0xFF0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x3FF0,0x3FF8,0x3C38,0x3FF0,0x3FF8,0x3C3C,0x3FFC,0x3FF0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0xFF8,0xFF8,0xE00,0xE00,0xE00,0xE00,0xE00,0xE00,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0xFF8,0x1FF8,0x1E38,0x1E38,0x1E38,0x1E38,0x3FFC,0x3FFE,0x300E,0x300E,0x0,0x0},
{0x0,0x0,0x0,0x0,0x7F0,0x1FF8,0x3C1C,0x3FFC,0x3FFC,0x3C00,0x1FFC,0xFFC,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x39DE,0x3DFC,0x1FF8,0xFF0,0x1FF8,0x1FDC,0x39DC,0x71CE,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0xFE0,0x1FF8,0x78,0x7F0,0x7F0,0x38,0x1FF8,0x1FF0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C3C,0x1C7C,0x1CFC,0x1DFC,0x1FBC,0x1F3C,0x1E3C,0x1E3C,0x0,0x0,0x0,0x0},
{0x0,0xE70,0x7E0,0x0,0x1C3C,0x1C7C,0x1CFC,0x1DFC,0x1FBC,0x1F3C,0x1E3C,0x1E3C,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C3C,0x1CF0,0x1FE0,0x1FC0,0x1FE0,0x1C70,0x1C38,0x1C1C,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0xFFC,0xFFC,0xF1C,0xF1C,0xF1C,0xE1C,0x3E1C,0x3C1C,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x3C3C,0x3E7C,0x3E7C,0x3FFC,0x3BFC,0x3BDC,0x39DC,0x381C,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C38,0x1C38,0x1C38,0x1FF8,0x1FF8,0x1C38,0x1C38,0x1C38,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x7F0,0x1FF8,0x3C3C,0x3C1C,0x3C1C,0x3C3C,0x1FF8,0xFF0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1FF8,0x1FF8,0x1C38,0x1C38,0x1C38,0x1C38,0x1C38,0x1C38,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1DF0,0x1FF8,0x1E3C,0x1C1C,0x1C1C,0x1C3C,0x1FFC,0x1DF0,0x1C00,0x1C00,0x1C00,0x0},
{0x0,0x0,0x0,0x0,0x7F8,0xFF8,0x1E00,0x1C00,0x1C00,0x1E00,0xFF8,0x7F8,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1FF8,0x1FF8,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x3C0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x381C,0x3C3C,0x1E38,0xE70,0xFF0,0x7E0,0x3E0,0x3C0,0x380,0x1F80,0x3E00,0x0},
{0x0,0x1C0,0x1C0,0x1C0,0x7E0,0x1FF8,0x39DC,0x39DC,0x39DC,0x39DC,0x1FF8,0xFF0,0x1C0,0x1C0,0x1C0,0x0},
{0x0,0x0,0x0,0x0,0x1C3C,0xE78,0x7F0,0x3E0,0x7E0,0xFF0,0x1E78,0x3C3C,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x3870,0x3870,0x3870,0x3870,0x3870,0x3870,0x3FFC,0x3FFC,0xC,0xC,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C38,0x1C38,0x1C38,0x1FF8,0xFF8,0x38,0x38,0x38,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x39CC,0x39DC,0x39DC,0x39DC,0x39DC,0x39DC,0x3FFC,0x3FFC,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x339C,0x7B9C,0x7B9C,0x7B9C,0x7B9C,0x7B9C,0x7FFE,0x7FFE,0xE,0xE,0x0,0x0},
{0x0,0x0,0x0,0x0,0x7F00,0x7F00,0xF00,0xFF8,0xFFC,0xF1E,0xFFC,0xFF8,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x781E,0x781E,0x781E,0x7F1E,0x7FDE,0x79DE,0x7FDE,0x7F9E,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C00,0x1C00,0x1C00,0x1FF0,0x1FF8,0x1C38,0x1FF8,0x1FF0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1FE0,0x1FF0,0x78,0xFF8,0xFF8,0x78,0x1FF0,0x1FE0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x30F0,0x7BF8,0x7B9C,0x7F9E,0x7F1E,0x7B9C,0x7BFC,0x79F0,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x7FC,0x1FFC,0x1C3C,0x1FFC,0x7FC,0x7BC,0xF3C,0x3E3C,0x0,0x0,0x0,0x0}};

static const u16 lat[8][16] = {
{0x30,0xF0,0x1C0,0x0,0xFF0,0x1FF8,0x3C,0x1FFC,0x3FFC,0x3C3C,0x3FFC,0x1FFC,0x0,0x0,0x0,0x0},
{0x10,0x70,0xE0,0x0,0x7F0,0x1FF8,0x3C1C,0x3FFC,0x3FFC,0x3C00,0x1FFC,0xFFC,0x0,0x0,0x0,0x0},
{0x30,0xF0,0x1C0,0x0,0xFC0,0xFC0,0x1C0,0x1C0,0x1C0,0x1C0,0x1FFC,0x1FFE,0x0,0x0,0x0,0x0},
{0x30,0xF0,0x1C0,0x0,0x7F0,0x1FF8,0x3C3C,0x3C1C,0x3C1C,0x3C3C,0x1FF8,0xFF0,0x0,0x0,0x0,0x0},
{0x30,0xF0,0x1C0,0x0,0x1C38,0x1C38,0x1C38,0x1C38,0x1C38,0x1C38,0x1FF8,0xFB8,0x0,0x0,0x0,0x0},
{0x0,0xFB0,0xCE0,0x0,0x1DF0,0x1FF8,0x1E38,0x1C38,0x1C38,0x1C38,0x1C38,0x1C38,0x0,0x0,0x0,0x0},
{0x0,0x0,0x0,0x0,0x1C0,0x1C0,0x0,0x1C0,0x1C0,0x3C0,0xF00,0x1E00,0x1C00,0x1FF8,0x7E0,0x0},
{0x0,0x0,0x0,0x0,0x1C0,0x3C0,0x0,0x180,0x180,0x1C0,0x3C0,0x3C0,0x3C0,0x3C0,0x1C0,0x0}};

static void cyrillic_font(PrintConsole *con) {
    static u16 font[256 * 16] __attribute__((aligned(16)));
    memcpy(font, con->font.gfx, sizeof(font));
    memcpy(&font[0xA8 * 16], cyr[0], 32);
    memcpy(&font[0xB8 * 16], cyr[1], 32);
    memcpy(&font[0xC0 * 16], cyr[2], 64 * 32);
    memcpy(&font[0x80 * 16], lat, sizeof(lat));
    con->font.gfx = font;
}

static int latin(unsigned u) {
    static const unsigned t[8] = { 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0xF1, 0xBF, 0xA1 };
    for (int i = 0; i < 8; i++) if (t[i] == u) return 0x80 + i;
    return '?';
}

/* UTF-8 to the console's one byte per letter; only for printing */
static const char *ru(const char *s) {
    static char bufs[8][800];
    static int slot = 0;
    char *out = bufs[slot = (slot + 1) % 8];
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && n < 799) {
        unsigned c = *p++;
        if (c >= 0x80) {
            unsigned u = c & (c >= 0xF0 ? 0x07 : c >= 0xE0 ? 0x0F : 0x1F);
            while ((*p & 0xC0) == 0x80) u = (u << 6) | (*p++ & 0x3F);
            c = u >= 0x410 && u <= 0x44F ? u - 0x410 + 0xC0 : u == 0x401 ? 0xA8 : u == 0x451 ? 0xB8 : latin(u);
        }
        out[n++] = c;
    }
    out[n] = 0;
    return out;
}

static int lang_ui = 0; /* 0 English, 1 Russian, 2 Spanish */
static const char *T(const char *en, const char *rus, const char *es) { return lang_ui == 1 ? rus : lang_ui == 2 ? es : en; }

static PadRepeater repeater;
static bool allow_r = false;
static int tap_x = 0, tap_y = 0; /* console cell of a new touch, 0 = none */
static u64 keys(void) {
    static bool touching = false;
    static u64 prev = 0;
    const u64 pads = HidNpadButton_Up | HidNpadButton_Down | HidNpadButton_Left | HidNpadButton_Right;
    const u64 all = HidNpadButton_AnyUp | HidNpadButton_AnyDown | HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
    padUpdate(&pad);
    /* D-pad and both sticks become the same four directions */
    u64 dirs = padGetButtons(&pad) & pads;
    for (int n = 0; n < 2; n++) {
        HidAnalogStickState st = padGetStickPos(&pad, n);
        int x = st.x, y = st.y, ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
        if (ax < 14000 && ay < 14000) continue;
        if (ay >= ax) dirs |= y > 0 ? HidNpadButton_Up : HidNpadButton_Down;
        else dirs |= x > 0 ? HidNpadButton_Right : HidNpadButton_Left;
    }
    u64 pressed = dirs & ~prev; /* a short tap moves one step */
    prev = dirs;
    padRepeaterUpdate(&repeater, dirs); /* holding repeats */
    HidTouchScreenState t = {0};
    tap_x = tap_y = 0;
    if (hidGetTouchScreenStates(&t, 1) && t.count) {
        if (!touching) { tap_x = t.touches[0].x / 16 + 1; tap_y = t.touches[0].y / 16 + 1; }
        touching = true;
    } else touching = false;
    return (padGetButtonsDown(&pad) & ~all) | pressed | padRepeaterGetButtons(&repeater);
}
static void report(const char *what, Result rc) {
    if (R_SUCCEEDED(rc)) snprintf(status, sizeof(status), "%s: OK", what);
    else snprintf(status, sizeof(status), "%s: error 0x%X", what, rc);
}

/* background, text: light backgrounds get black text, dark ones white */
static const struct { const char *name; int bg, fg; } themes[] = {
    {"Black",40,37}, {"Blue",44,37}, {"Red",41,37}, {"Magenta",45,37},
    {"White",47,30}, {"Yellow",43,30}, {"Cyan",46,30}, {"Green",42,30} };
static int theme = 0;
#define CFG "sdmc:/config/MultiTool-NX/theme.cfg"

static void colors(void) { printf("\x1b[0m\x1b[%d;%dm", themes[theme].bg, themes[theme].fg); }
static void clear(void) { colors(); printf("\x1b[2J\x1b[1;1H"); }

static int temperature(void) {
    float t = -1;
    if (hosversionBefore(17, 0, 0)) {
        s32 v = -1;
        if (R_SUCCEEDED(tsGetTemperature(TsLocation_Internal, &v))) t = v;
    } else {
        TsSession ts;
        if (R_SUCCEEDED(tsOpenSession(&ts, TsDeviceCode_LocationInternal))) {
            tsSessionGetTemperature(&ts, &t);
            tsSessionClose(&ts);
        }
    }
    return (int)t;
}

static void header(void) {
    static time_t last = 0;
    static SetSysFirmwareVersion fw;
    static u64 lang;
    static u32 bat;
    static s64 nand, sd;
    static int temp;
    time_t now = time(NULL);
    if (now != last) {
        last = now;
        setsysGetFirmwareVersion(&fw);
        setGetSystemLanguage(&lang);
        psmGetBatteryChargePercentage(&bat);
        nsGetFreeSpaceSize(NcmStorageId_BuiltInUser, &nand);
        nsGetFreeSpaceSize(NcmStorageId_SdCard, &sd);
        temp = temperature();
    }
    char clock[9] = "--:--", n[16], c[16], b[8], t[8];
    struct tm *tm = localtime(&now);
    if (tm) strftime(clock, sizeof(clock), "%H:%M", tm);
    snprintf(n, sizeof(n), "%.1f GB", nand / 1073741824.0);
    snprintf(c, sizeof(c), "%.1f GB", sd / 1073741824.0);
    snprintf(b, sizeof(b), "%u%%", bat);
    snprintf(t, sizeof(t), "%d C", temp);
    printf("\x1b[1;1H%-10s|%-6s|%-13s|%-13s|%-8s|%-6s|%s", ru(T("Firmware", "Прошивка", "Firmware")), ru(T("Lang", "Язык", "Idioma")), ru(T("NAND free", "NAND своб.", "NAND libre")), ru(T("SD free", "SD своб.", "SD libre")), ru(T("Time", "Время", "Hora")), ru(T("Batt", "Заряд", "Bat.")), ru(T("Temp", "Темп", "Temp")));
    printf("\x1b[2;1H%-10s|%-6.6s|%-13s|%-13s|%-8s|%-6s|%s", fw.display_version, (char *)&lang, n, c, clock, b, t);
    printf("\x1b[3;1H-------------------------------------------------------------------------------");
    for (int y = 4; y <= 40; y++) printf("\x1b[%d;5H|", y);
    AppletType type = appletGetAppletType();
    if (type != AppletType_Application && type != AppletType_SystemApplication) {
        printf("\x1b[5;68H\x1b[47;31m APPLET ");
        colors();
    }
    printf("\x1b[44;48HMade by pineapplezz_ and Claude");
}

/* Returns index or -1 (B). *btn receives A or X. */
static int menu(const char *title, int n, int *cur, u64 *btn) {
    while (appletMainLoop()) {
        u64 k = keys();
        if (k & HidNpadButton_B) return -1;
        if (k & HidNpadButton_AnyDown) *cur = n ? (*cur + 1) % n : 0;
        if (k & HidNpadButton_AnyUp) *cur = n ? (*cur + n - 1) % n : 0;
        if (tap_y >= 7 && tap_y < 7 + ROWS && *cur / ROWS * ROWS + tap_y - 7 < n) { *cur = *cur / ROWS * ROWS + tap_y - 7; k |= HidNpadButton_A; }
        if (tap_y == 39) return -1;
        if ((k & HidNpadButton_Y) || (allow_r && (k & HidNpadButton_R)) || (n && (k & (HidNpadButton_A | HidNpadButton_X)))) { if (btn) *btn = k; return *cur; }
        clear();
        header();
        printf("\x1b[5;8H%.70s", ru(title));
        int top = *cur / ROWS * ROWS;
        for (int i = top; i < n && i < top + ROWS; i++)
            printf("\x1b[%d;1H%3d\x1b[%d;7H%c %.55s", 7 + i - top, i + 1, 7 + i - top, i == *cur ? '>' : ' ', ru(names[i]));
        printf("\x1b[39;8H%s", ru(T("A: select  X: delete (lists)  B: back", "A: выбрать  X: удалить  B: назад", "A: elegir  X: borrar  B: volver")));
        printf("\x1b[40;8H%.70s", ru(status));
        consoleUpdate(NULL);
    }
    return -1;
}

/* Destructive actions need ZL+ZR held together with A */
static bool confirm(const char *what) {
    clear();
    printf("%s %s ?\n\n", ru(T("DELETE", "УДАЛИТЬ", "BORRAR")), ru(what));
    printf("%s\n", ru(T("Hold ZL+ZR and press A. B: cancel", "Держите ZL+ZR и нажмите A. B: отмена", "Mantén ZL+ZR y pulsa A. B: cancelar")));
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        u64 k = keys(), h = padGetButtons(&pad);
        if (k & HidNpadButton_B) break;
        if ((k & HidNpadButton_A) && (h & HidNpadButton_ZL) && (h & HidNpadButton_ZR)) return true;
    }
    return false;
}

static int load_games(void) {
    static NsApplicationRecord rec[MAX];
    static NsApplicationControlData data;
    s32 n = 0;
    Result rc = nsListApplicationRecord(rec, MAX, 0, &n);
    if (R_FAILED(rc)) { report(T("Game list", "Список игр", "Lista de juegos"), rc); return 0; }
    for (int i = 0; i < n; i++) {
        u64 size = 0; NacpLanguageEntry *e = NULL;
        ids[i] = rec[i].application_id;
        snprintf(names[i], 256, "%016lX", ids[i]);
        if (R_SUCCEEDED(nsGetApplicationControlData(NsApplicationControlSource_Storage, ids[i], &data, sizeof(data), &size))
            && R_SUCCEEDED(nacpGetLanguageEntry(&data.nacp, &e)) && e)
            snprintf(names[i], 256, "%s", e->name);
    }
    return n;
}

static void games(void) {
    int cur = 0, i; u64 b;
    int n = load_games();
    while ((i = menu(T("Games (A: launch)", "Игры (A: запуск)", "Juegos (A: abrir)"), n, &cur, &b)) >= 0) {
        if (b & HidNpadButton_X) {
            if (confirm(names[i])) {
                report(T("Delete (saves are kept)", "Удаление (сейвы сохранены)", "Borrado (partidas intactas)"), nsDeleteApplicationEntity(ids[i]));
                n = load_games(); cur = 0;
            }
        } else {
            appletRequestLaunchApplication(ids[i], NULL);
            snprintf(status, sizeof(status), T("Launch requested", "Запуск запрошен", "Abriendo..."));
        }
    }
}

static char paths[MAX][256];
/* title from the NRO's NACP, else the file name */
static void nro_name(const char *path, char *out) {
    const char *base = strrchr(path, '/');
    snprintf(out, 256, "%s", base ? base + 1 : path);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    NroHeader h; NroAssetHeader a; char title[0x200];
    if (!fseek(f, sizeof(NroStart), SEEK_SET) && fread(&h, sizeof(h), 1, f) == 1 && !fseek(f, h.size, SEEK_SET)
        && fread(&a, sizeof(a), 1, f) == 1 && a.magic == NROASSETHEADER_MAGIC && a.nacp.size)
        for (int i = 0; i < 16; i++)
            if (!fseek(f, h.size + a.nacp.offset + i * 0x300, SEEK_SET) && fread(title, sizeof(title), 1, f) == 1 && title[0]) {
                title[255] = 0; strcpy(out, title); break;
            }
    fclose(f);
}

static int load_nro(const char *dir, int n, int depth) {
    DIR *d = opendir(dir);
    if (!d) return n;
    struct dirent *e;
    while (n < MAX && (e = readdir(d))) {
        char p[256];
        if (e->d_name[0] == '.') continue;
        if (snprintf(p, sizeof(p), "%s/%s", dir, e->d_name) >= (int)sizeof(p)) continue;
        size_t len = strlen(p);
        if (e->d_type == DT_DIR) { if (depth) n = load_nro(p, n, depth - 1); }
        else if (len > 4 && !strcasecmp(p + len - 4, ".nro")) { strcpy(paths[n], p); nro_name(p, names[n]); n++; }
    }
    closedir(d);
    return n;
}

/* true = exit and start the chosen app */
static bool homebrew(void) {
    int cur = 0, i; u64 b;
    int n = load_nro("sdmc:/switch", 0, 2);
    while ((i = menu(T("Homebrew (A: launch)", "Homebrew (A: запуск)", "Homebrew (A: abrir)"), n, &cur, &b)) >= 0) {
        if (b & HidNpadButton_X) {
            if (confirm(paths[i])) {
                snprintf(status, sizeof(status), remove(paths[i]) ? T("Delete failed", "Не удалось удалить", "No se pudo borrar") : T("Deleted", "Удалено", "Borrado"));
                n = load_nro("sdmc:/switch", 0, 2); cur = 0;
            }
        } else if (envHasNextLoad()) {
            char argv[300];
            snprintf(argv, sizeof(argv), "\"%s\"", paths[i]);
            envSetNextLoad(paths[i], argv);
            return true;
        }
    }
    return false;
}

static void background(void) {
    int cur = theme;
    for (int i = 0; i < 8; i++) {
        const char *t[] = { T("Black", "Чёрный", "Negro"), T("Blue", "Синий", "Azul"), T("Red", "Красный", "Rojo"), T("Magenta", "Пурпурный", "Magenta"), T("White", "Белый", "Blanco"), T("Yellow", "Жёлтый", "Amarillo"), T("Cyan", "Голубой", "Cian"), T("Green", "Зелёный", "Verde") };
        strcpy(names[i], t[i]);
    }
    int i = menu(T("Background", "Фон", "Fondo"), 8, &cur, NULL);
    if (i < 0) return;
    theme = i;
    FILE *f = fopen(CFG, "w");
    if (f) { fprintf(f, "%d", theme); fclose(f); }
}

#define LANG_CFG "sdmc:/config/MultiTool-NX/lang.cfg"
static void language(void) {
    int cur = lang_ui;
    strcpy(names[0], "English"); strcpy(names[1], "Русский"); strcpy(names[2], "Español");
    int i = menu(T("Language", "Язык", "Idioma"), 3, &cur, NULL);
    if (i < 0) return;
    lang_ui = i;
    FILE *f = fopen(LANG_CFG, "w");
    if (f) { fprintf(f, "%d", i); fclose(f); }
}

static void web(void) {
    SwkbdConfig kb; char url[256] = "";
    if (R_FAILED(swkbdCreate(&kb, 0))) return;
    swkbdConfigMakePresetDefault(&kb);
    swkbdConfigSetInitialText(&kb, "https://");
    Result rc = swkbdShow(&kb, url, sizeof(url));
    swkbdClose(&kb);
    if (R_FAILED(rc)) return;
    WebCommonConfig c; WebCommonReply r;
    rc = webPageCreate(&c, url);
    if (R_SUCCEEDED(rc)) { webConfigSetWhitelist(&c, "^http*"); rc = webConfigShow(&c, &r); }
    report(T("Web (needs title mode)", "Браузер (через R на игре)", "Navegador (abre con R)"), rc);
}

static void info(void) {
    SetSysFirmwareVersion fw = {0};
    u32 bat = 0, ip = 0; s64 sdf = 0, sdt = 0, nf = 0, nt = 0;
    setsysGetFirmwareVersion(&fw);
    psmGetBatteryChargePercentage(&bat);
    nifmGetCurrentIpAddress(&ip);
    nsGetFreeSpaceSize(NcmStorageId_SdCard, &sdf);
    nsGetTotalSpaceSize(NcmStorageId_SdCard, &sdt);
    nsGetFreeSpaceSize(NcmStorageId_BuiltInUser, &nf);
    nsGetTotalSpaceSize(NcmStorageId_BuiltInUser, &nt);
    snprintf(status, sizeof(status), "FW %s | Battery %u%% | IP %u.%u.%u.%u", fw.display_version, bat,
             ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24);
    clear();
    { char t[600]; snprintf(t, sizeof(t), T("%s\n\nSD:   %ld / %ld MB free\nNAND: %ld / %ld MB free\n\nB: back\n", "%s\n\nSD:   %ld / %ld МБ свободно\nNAND: %ld / %ld МБ свободно\n\nB: назад\n", "%s\n\nSD:   %ld / %ld MB libres\nNAND: %ld / %ld MB libres\n\nB: volver\n"),
           status, sdf >> 20, sdt >> 20, nf >> 20, nt >> 20); printf("%s", ru(t)); }
    consoleUpdate(NULL);
    while (appletMainLoop() && !(keys() & HidNpadButton_B));
}

static void brightness(void) {
    float v = 0.5f;
    lblGetCurrentBrightnessSetting(&v);
    while (appletMainLoop()) {
        u64 k = keys();
        if (k & HidNpadButton_B) break;
        if (k & HidNpadButton_AnyRight) v += 0.1f;
        if (k & HidNpadButton_AnyLeft) v -= 0.1f;
        v = v > 1 ? 1 : v < 0.1f ? 0.1f : v;
        lblSetCurrentBrightnessSetting(v);
        clear();
        { char t[600]; snprintf(t, sizeof(t), T("Brightness: %d%%\n\nLeft/Right: change  B: back\n", "Яркость: %d%%\n\nВлево/вправо: изменить  B: назад\n", "Brillo: %d%%\n\nIzq./der.: cambiar  B: volver\n"), (int)(v * 100 + 0.5f)); printf("%s", ru(t)); }
        consoleUpdate(NULL);
    }
}

/* ---------- controller test ---------- */
static void padtest(void) {
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 h = padGetButtons(&pad);
        if ((h & HidNpadButton_Plus) && (h & HidNpadButton_Minus)) break;
        HidAnalogStickState l = padGetStickPos(&pad, 0), r = padGetStickPos(&pad, 1);
        static const char *bn[] = {"A","B","X","Y","LStick","RStick","L","R","ZL","ZR","+","-","Left","Up","Right","Down"};
        clear();
        { char t[600]; snprintf(t, sizeof(t), T("Controller test (hold + and - to exit)\n\nLeft stick:  %6d %6d\nRight stick: %6d %6d\n\nPressed: ", "Тест контроллеров (выход: держать + и -)\n\nЛевый стик:  %6d %6d\nПравый стик: %6d %6d\n\nНажато: ", "Prueba de mandos (salir: mantén + y -)\n\nStick izq.: %6d %6d\nStick der.: %6d %6d\n\nPulsado: "), l.x, l.y, r.x, r.y); printf("%s", ru(t)); }
        for (int i = 0; i < 16; i++) if (h & (1ULL << i)) printf("%s ", bn[i]);
                if (h & HidNpadButton_AnySL) printf("SL ");
        if (h & HidNpadButton_AnySR) printf("SR ");
        consoleUpdate(NULL);
    }
}

/* ---------- save backup (copy only, saves are never written) ---------- */
static bool copy_tree(const char *src, const char *dst) {
    DIR *d = opendir(src);
    if (!d) return false;
    mkdir(dst, 0777);
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d))) {
        char a[768], b[768];
        snprintf(a, sizeof(a), "%s/%s", src, e->d_name);
        snprintf(b, sizeof(b), "%s/%s", dst, e->d_name);
        if (e->d_type == DT_DIR) { ok &= copy_tree(a, b); continue; }
        FILE *in = fopen(a, "rb"), *out = fopen(b, "wb");
        static char buf[0x10000];
        size_t got;
        if (in && out) {
            while ((got = fread(buf, 1, sizeof(buf), in))) ok &= fwrite(buf, 1, got, out) == got;
            ok &= !ferror(in);
        } else ok = false;
        if (in) fclose(in);
        if (out && fclose(out)) ok = false;
    }
    closedir(d);
    return ok;
}

/* red warning; 3 s before Yes. Y turns warnings off */
#define NOWARN "sdmc:/config/MultiTool-NX/nowarn"
static bool warn(void) {
    if (!access(NOWARN, F_OK)) return true;
    time_t start = time(NULL);
    while (appletMainLoop()) {
        int left = 3 - (int)(time(NULL) - start);
        u64 k = keys();
        printf("\x1b[0;40;31;1m\x1b[2J\x1b[12;30H%s", ru(T("!!! WARNING !!!", "!!! ПРЕДУПРЕЖДЕНИЕ !!!", "!!! ATENCIÓN !!!")));
        printf("\x1b[15;15H%s", ru(T("Changing or deleting the wrong thing can break the system.", "Если изменить или удалить не то, можно поломать систему.", "Cambiar o borrar algo mal puede romper el sistema.")));
        printf("\x1b[18;30H%s", ru(T("Continue?", "Продолжить?", "¿Continuar?")));
        printf("\x1b[22;15HA: %s", ru(T("Yes", "Да", "Sí")));
        if (left > 0) printf(" (%d)", left);
        printf("\x1b[22;55HB: %s", ru(T("No", "Нет", "No")));
        printf("\x1b[25;25HY: %s", ru(T("Disable this warning", "Откл. предупреждение", "No avisar más")));
        consoleUpdate(NULL);
        if (k & HidNpadButton_B) break;
        if (left <= 0 && (k & HidNpadButton_A)) return true;
        if (left <= 0 && (k & HidNpadButton_Y)) { FILE *f = fopen(NOWARN, "w"); if (f) fclose(f); return true; }
    }
    return false;
}

static int pick_user(AccountUid *out) {
    AccountUid users[ACC_USER_LIST_SIZE];
    s32 count = 0; int cur = 0;
    accountListAllUsers(users, ACC_USER_LIST_SIZE, &count);
    for (int k = 0; k < count; k++) {
        AccountProfile p; AccountProfileBase base = {0};
        if (R_SUCCEEDED(accountGetProfile(&p, users[k]))) { accountProfileGet(&p, NULL, &base); accountProfileClose(&p); }
        snprintf(names[k], 256, "%.32s", base.nickname);
    }
    int k = menu(T("Choose user", "Выберите пользователя", "Elige usuario"), count, &cur, NULL);
    if (k >= 0) *out = users[k];
    return k;
}

static void backup(bool restore) {
    int cur = 0, i;
    int n = load_games();
    while ((i = menu(restore ? T("Restore: choose game", "Восстановление: выберите игру", "Restaurar: elige juego") : T("Backup: choose game", "Бэкап: выберите игру", "Copia: elige juego"), n, &cur, NULL)) >= 0) {
        u64 game = ids[i];
        AccountUid user;
        char dir[128], from[512] = "", to[256];
        snprintf(dir, sizeof(dir), "sdmc:/backup/saves/%016lX", game);
        if (pick_user(&user) >= 0) {
            if (restore) {
                int c = 0, count = 0;
                DIR *d = opendir(dir);
                struct dirent *e;
                while (d && count < MAX && (e = readdir(d))) snprintf(names[count++], 256, "%.250s", e->d_name);
                if (d) closedir(d);
                int b = menu(T("Choose backup (time_user)", "Выберите копию (время_польз.)", "Elige copia"), count, &c, NULL);
                if (b >= 0) snprintf(from, sizeof(from), "%s/%s", dir, names[b]);
            }
            if ((!restore || (from[0] && warn())) ) {
                Result rc = fsdevMountSaveData("save", game, user);
                if (R_SUCCEEDED(rc)) {
                    mkdir("sdmc:/backup", 0777);
                    mkdir("sdmc:/backup/saves", 0777);
                    mkdir(dir, 0777);
                    snprintf(to, sizeof(to), "%s/%ld%s", dir, (long)time(NULL), restore ? "_before_restore" : "");
                    bool ok = copy_tree("save:/", to); /* current save is always copied first */
                    while (ok && restore) {
                        char p[800] = "";
                        DIR *d = opendir("save:/");
                        struct dirent *e = d ? readdir(d) : NULL;
                        if (e) snprintf(p, sizeof(p), "save:/%s", e->d_name);
                        bool isdir = e && e->d_type == DT_DIR;
                        if (d) closedir(d);
                        if (!p[0]) break;
                        ok = isdir ? R_SUCCEEDED(fsdevDeleteDirectoryRecursively(p)) : !remove(p);
                    }
                    if (ok && restore) ok = copy_tree(from, "save:/") && R_SUCCEEDED(fsdevCommitDevice("save"));
                    fsdevUnmountDevice("save");
                    snprintf(status, sizeof(status), "%s", ok ? T("Done", "Готово", "Listo") : T("FAILED, save unchanged", "ОШИБКА, сейв не изменён", "Error, partida sin cambios"));
                } else report(T("Open save (close the game)", "Открытие сейва (закройте игру)", "Abrir partida (cierra el juego)"), rc);
            }
        }
        n = load_games();
    }
}

static bool ask_text(const char *initial, char *out, size_t size) {
    SwkbdConfig kb;
    if (R_FAILED(swkbdCreate(&kb, 0))) return false;
    swkbdConfigMakePresetDefault(&kb);
    swkbdConfigSetInitialText(&kb, initial);
    Result rc = swkbdShow(&kb, out, size);
    swkbdClose(&kb);
    return R_SUCCEEDED(rc) && out[0] && !strchr(out, '/');
}

static bool copy_file(const char *a, const char *b) {
    static char buf[0x10000];
    FILE *in = fopen(a, "rb"), *out = in ? fopen(b, "wb") : NULL;
    bool ok = in && out;
    size_t got;
    while (ok && (got = fread(buf, 1, sizeof(buf), in))) ok = fwrite(buf, 1, got, out) == got;
    if (in) { ok &= !ferror(in); fclose(in); }
    if (out && fclose(out)) ok = false;
    return ok;
}

/* Y menu: copy, move, paste, rename, new folder */
static void actions(const char *dir, const char *name) {
    static char clip[800] = "";
    static bool move = false;
    char item[800] = "", dst[800], text[200];
    if (name) snprintf(item, sizeof(item), "%s%s", dir, name);
    size_t len = strlen(item);
    if (len && item[len - 1] == '/') item[len - 1] = 0;
    strcpy(names[0], T("Copy", "Копировать", "Copiar"));
    strcpy(names[1], T("Move", "Переместить", "Mover"));
    strcpy(names[2], T("Paste here", "Вставить сюда", "Pegar aquí"));
    strcpy(names[3], T("Rename", "Переименовать", "Renombrar"));
    strcpy(names[4], T("New folder", "Новая папка", "Nueva carpeta"));
    int cur = 0, i = menu(item[0] ? item : dir, 5, &cur, NULL);
    bool ok = true;
    if (i < 0) return;
    if (i < 2 && item[0]) { strcpy(clip, item); move = i == 1; return; }
    if (i == 2 && clip[0]) {
        size_t l = strlen(clip);
        snprintf(dst, sizeof(dst), "%s%s", dir, strrchr(clip, '/') + 1);
        DIR *d = opendir(clip);
        if (d) closedir(d);
        if (!access(dst, F_OK) || (!strncmp(dst, clip, l) && dst[l] == '/')) ok = false;
        else if (move) ok = !rename(clip, dst);
        else ok = d ? copy_tree(clip, dst) : copy_file(clip, dst);
        if (ok && move) clip[0] = 0;
    } else if (i == 3 && item[0] && ask_text(name, text, sizeof(text))) {
        snprintf(dst, sizeof(dst), "%s%s", dir, text);
        ok = access(dst, F_OK) && !rename(item, dst);
    } else if (i == 4 && ask_text("", text, sizeof(text))) {
        snprintf(dst, sizeof(dst), "%s%s", dir, text);
        ok = !mkdir(dst, 0777);
    } else return;
    snprintf(status, sizeof(status), "%s", ok ? T("Done", "Готово", "Listo") : T("Failed (name taken?)", "Не удалось (имя занято?)", "Error (¿ya existe?)"));
}

/* ---------- text viewer (first 64 KB) ---------- */
static void viewer(const char *path) {
    static char text[0x10001];
    static int start[4000];
    FILE *f = fopen(path, "rb");
    if (!f) return;
    int len = fread(text, 1, 0x10000, f), n = 0, col = 0, top = 0;
    fclose(f);
    text[len] = 0;
    start[n++] = 0;
    for (int i = 0; i < len && n < 3999; i++) {
        if (text[i] == '\n') { start[n++] = i + 1; col = 0; }
        else if ((text[i] & 0xC0) != 0x80 && ++col > 78) { start[n++] = i; col = 1; }
    }
    start[n] = len;
    while (appletMainLoop()) {
        clear();
        printf("%.78s\n\n", ru(path));
        for (int i = top; i < n && i < top + 40; i++) {
            char line[400];
            int l = start[i + 1] - start[i];
            if (l > 399) l = 399;
            memcpy(line, text + start[i], l);
            line[l] = 0;
            for (char *c = line; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
            printf("\x1b[%d;1H%s", 3 + i - top, ru(line));
        }
        printf("\x1b[44;1HB: %s", ru(T("back", "назад", "volver")));
        consoleUpdate(NULL);
        u64 k = keys();
        if (k & HidNpadButton_B) break;
        if (k & HidNpadButton_AnyDown) top++;
        if (k & HidNpadButton_AnyUp) top--;
        if (k & HidNpadButton_AnyRight) top += 40;
        if (k & HidNpadButton_AnyLeft) top -= 40;
        if (top > n - 1) top = n - 1;
        if (top < 0) top = 0;
    }
}

/* ---------- ZIP ---------- */
static bool zip_write(unzFile z, const char *dst) {
    static char buf[0x10000];
    if (unzOpenCurrentFile(z) != UNZ_OK) return false;
    FILE *f = fopen(dst, "wb");
    int got = 0;
    bool ok = f != NULL;
    while (ok && (got = unzReadCurrentFile(z, buf, sizeof(buf))) > 0) ok = fwrite(buf, 1, got, f) == (size_t)got;
    if (f && fclose(f)) ok = false;
    return unzCloseCurrentFile(z) == UNZ_OK && ok && got >= 0;
}

/* extracts into a new folder next to the archive, so nothing is overwritten */
static void unzip_here(const char *path) {
    char out[800], name[512], dst[1400];
    snprintf(out, sizeof(out), "%.*s", (int)strlen(path) - 4, path);
    unzFile z = unzOpen(path);
    bool ok = z && !mkdir(out, 0777);
    for (int r = ok ? unzGoToFirstFile(z) : UNZ_END_OF_LIST_OF_FILE; ok && r == UNZ_OK; r = unzGoToNextFile(z)) {
        unz_file_info info;
        ok = unzGetCurrentFileInfo(z, &info, name, sizeof(name), NULL, 0, NULL, 0) == UNZ_OK
             && info.size_filename < sizeof(name) && name[0] != '/' && !strstr(name, "..") && !strchr(name, ':');
        if (!ok) break;
        snprintf(dst, sizeof(dst), "%s/%s", out, name);
        for (char *p = dst + strlen(out) + 1; (p = strchr(p, '/')); p++) { *p = 0; mkdir(dst, 0777); *p = '/'; }
        if (dst[strlen(dst) - 1] != '/') ok = zip_write(z, dst);
        clear(); printf("%.78s", ru(name)); consoleUpdate(NULL);
    }
    if (z) unzClose(z);
    snprintf(status, sizeof(status), "%s", ok ? T("Done", "Готово", "Listo") : T("Unzip failed (folder exists?)", "Не распаковано (папка уже есть?)", "Error al descomprimir"));
}

/* ---------- marked files (R) ---------- */
static char marked[64][800];
static int nmarked = 0;
static int find_mark(const char *p) {
    for (int i = 0; i < nmarked; i++) if (!strcmp(marked[i], p)) return i;
    return -1;
}

static void marked_menu(const char *dir) {
    strcpy(names[0], T("Copy marked here", "Копировать отмеченные сюда", "Copiar marcados aquí"));
    strcpy(names[1], T("Move marked here", "Переместить отмеченные сюда", "Mover marcados aquí"));
    strcpy(names[2], T("Delete marked", "Удалить отмеченные", "Borrar marcados"));
    strcpy(names[3], T("Clear marks", "Снять отметки", "Quitar marcas"));
    int cur = 0, op = menu(dir, 4, &cur, NULL), failed = 0;
    if (op < 0) return;
    char what[32];
    snprintf(what, sizeof(what), "%d", nmarked);
    if (op == 2 && !confirm(what)) return;
    for (int i = 0; op < 3 && i < nmarked; i++) {
        char *src = marked[i], dst[900];
        snprintf(dst, sizeof(dst), "%s%s", dir, strrchr(src, '/') + 1);
        clear(); printf("%d / %d  %.60s", i + 1, nmarked, ru(src)); consoleUpdate(NULL);
        DIR *d = opendir(src);
        if (d) closedir(d);
        size_t l = strlen(src);
        bool ok;
        if (op == 2) ok = !remove(src);
        else if (!access(dst, F_OK) || (!strncmp(dst, src, l) && dst[l] == '/')) ok = false;
        else if (op == 1) ok = !rename(src, dst);
        else ok = d ? copy_tree(src, dst) : copy_file(src, dst);
        failed += !ok;
    }
    nmarked = 0;
    snprintf(status, sizeof(status), "%s: %d", T("Errors", "Ошибок", "Errores"), failed);
}

static void files(void) {
    char dir[512] = "sdmc:/";
    int cur = 0; u64 b;
    while (appletMainLoop()) {
        int n = 0;
        DIR *d = opendir(dir);
        struct dirent *e;
        while (d && n < MAX && (e = readdir(d)))
            snprintf(names[n++], 256, "%.250s%s", e->d_name, e->d_type == DT_DIR ? "/" : "");
        if (d) closedir(d);
        if (cur >= n) cur = 0;
        char title[600];
        snprintf(title, sizeof(title), "%s  (R: *, Y: %s)", dir, T("actions", "действия", "acciones"));
        static bool m[MAX];
        for (int k = 0; k < n; k++) {
            char p[800], shown[256];
            snprintf(p, sizeof(p), "%s%s", dir, names[k]);
            size_t l = strlen(p);
            if (p[l - 1] == '/') p[l - 1] = 0;
            if ((m[k] = find_mark(p) >= 0)) { snprintf(shown, 256, "* %.250s", names[k]); strcpy(names[k], shown); }
        }
        allow_r = true;
        int i = menu(title, n, &cur, &b);
        allow_r = false;
        if (i < 0) {
            if (!strcmp(dir, "sdmc:/")) return;
            dir[strlen(dir) - 1] = 0;
            strrchr(dir, '/')[1] = 0;
            cur = 0;
            continue;
        }
        char p[800] = "", name[256] = "";
        if (n) { strcpy(name, names[i] + (m[i] ? 2 : 0)); snprintf(p, sizeof(p), "%s%s", dir, name); }
        if (n && (b & HidNpadButton_R)) {
            char q[800];
            strcpy(q, p);
            if (q[strlen(q) - 1] == '/') q[strlen(q) - 1] = 0;
            int at = find_mark(q);
            if (at >= 0) memmove(marked[at], marked[at + 1], (--nmarked - at) * sizeof(marked[0]));
            else if (nmarked < 64) strcpy(marked[nmarked++], q);
            cur = (cur + 1) % n;
            continue;
        }
        if ((b & HidNpadButton_Y) && nmarked) { marked_menu(dir); continue; }
        if (b & HidNpadButton_Y) actions(dir, n ? name : NULL);
        else if (b & HidNpadButton_X) {
            if (confirm(p)) snprintf(status, sizeof(status), "%s", remove(p) ? T("Delete failed (folder not empty?)", "Не удалено (папка не пуста?)", "No borrado (¿carpeta no vacía?)") : T("Deleted", "Удалено", "Borrado"));
        } else if (p[strlen(p) - 1] == '/') { if (strlen(p) < sizeof(dir)) { strcpy(dir, p); cur = 0; } }
        else {
            const char *ext = strrchr(p, '.');
            if (ext && !strcasecmp(ext, ".zip")) {
                int c = 0;
                strcpy(names[0], T("Extract", "Распаковать", "Extraer"));
                if (menu(name, 1, &c, NULL) == 0) unzip_here(p);
            } else if (ext && (!strcasecmp(ext, ".txt") || !strcasecmp(ext, ".log") || !strcasecmp(ext, ".ini") || !strcasecmp(ext, ".cfg")
                       || !strcasecmp(ext, ".json") || !strcasecmp(ext, ".md") || !strcasecmp(ext, ".xml"))) viewer(p);
        }
    }
}

static void users(void) {
    int cur = 0, i;
    for (;;) {
        strcpy(names[0], T("Create user", "Создать пользователя", "Crear usuario"));
        strcpy(names[1], T("Change nickname", "Изменить имя", "Cambiar apodo"));
        strcpy(names[2], T("Change icon", "Изменить значок", "Cambiar icono"));
        strcpy(names[3], T("Profile", "Профиль", "Perfil"));
        if ((i = menu(T("Users", "Пользователи", "Usuarios"), 4, &cur, NULL)) < 0) return;
        AccountUid u;
        if (i == 0) report("OK", pselShowUserCreator());
        else if (pick_user(&u) >= 0)
            report("OK", i == 1 ? pselShowUserNicknameEditor(u) : i == 2 ? pselShowUserIconEditor(u) : friendsLaShowMyProfile(u));
    }
}

/* ---------- FTP server: passive mode, local network only ---------- */
static void say(int fd, const char *t) { send(fd, t, strlen(t), 0); }

static int listener(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    if (fd < 0 || bind(fd, (struct sockaddr *)&a, sizeof(a)) || listen(fd, 1)) { if (fd >= 0) close(fd); return -1; }
    return fd;
}

static int wait_accept(int fd, int ms) {
    struct pollfd p = { fd, POLLIN, 0 };
    if (poll(&p, 1, ms) <= 0) return -1;
    int c = accept(fd, NULL, NULL);
    struct timeval tv = { 10, 0 };
    if (c >= 0) setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    return c;
}

static void command(int c, int *pasv, char *cwd, char *line, u32 ip) {
    static char buf[0x8000];
    char *arg = strchr(line, ' ');
    if (arg) *arg++ = 0; else arg = "";
    char v[600], p[640];
    if (arg[0] == '/') snprintf(v, sizeof(v), "%s", arg);
    else snprintf(v, sizeof(v), "%s%s%s", cwd, cwd[1] ? "/" : "", arg);
    if (strstr(v, "..")) { say(c, "550 No\r\n"); return; }
    snprintf(p, sizeof(p), "sdmc:%s", v);
    if (!strcasecmp(line, "USER") || !strcasecmp(line, "PASS")) say(c, "230 OK\r\n");
    else if (!strcasecmp(line, "SYST")) say(c, "215 UNIX Type: L8\r\n");
    else if (!strcasecmp(line, "TYPE")) say(c, "200 OK\r\n");
    else if (!strcasecmp(line, "PWD")) { snprintf(buf, 700, "257 \"%s\"\r\n", cwd); say(c, buf); }
    else if (!strcasecmp(line, "CWD") || !strcasecmp(line, "CDUP")) {
        if (!strcasecmp(line, "CDUP")) { char *q = strrchr(cwd, '/'); q[q == cwd] = 0; say(c, "250 OK\r\n"); return; }
        DIR *d = opendir(p);
        if (d && strlen(v) < 256) { strcpy(cwd, v); say(c, "250 OK\r\n"); } else say(c, "550 No folder\r\n");
        if (d) closedir(d);
    } else if (!strcasecmp(line, "PASV")) {
        if (*pasv < 0) *pasv = listener(5001);
        snprintf(buf, 100, "227 Passive (%u,%u,%u,%u,19,137)\r\n", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24);
        say(c, *pasv < 0 ? "425 No port\r\n" : buf);
    } else if (!strcasecmp(line, "LIST") || !strcasecmp(line, "RETR") || !strcasecmp(line, "STOR")) {
        bool list = !strcasecmp(line, "LIST"), store = !strcasecmp(line, "STOR");
        DIR *d = NULL; FILE *f = NULL;
        if (list) { snprintf(p, sizeof(p), "sdmc:%s", cwd); d = opendir(p); }
        else if (store && !access(p, F_OK)) { say(c, "550 File exists, not overwritten\r\n"); return; }
        else f = fopen(p, store ? "wb" : "rb");
        if (!d && !f) { say(c, "550 Failed\r\n"); return; }
        say(c, "150 Opening\r\n");
        int dc = *pasv >= 0 ? wait_accept(*pasv, 10000) : -1;
        bool ok = dc >= 0;
        if (ok && list) {
            struct dirent *e;
            while ((e = readdir(d))) {
                char full[900]; struct stat st = {0};
                snprintf(full, sizeof(full), "%s/%s", p, e->d_name);
                stat(full, &st);
                snprintf(buf, 700, "%crw-rw-rw- 1 nx nx %ld Jan 1 2026 %s\r\n", e->d_type == DT_DIR ? 'd' : '-', (long)st.st_size, e->d_name);
                say(dc, buf);
            }
        } else if (ok && store) {
            int got;
            while ((got = recv(dc, buf, sizeof(buf), 0)) > 0) ok &= fwrite(buf, 1, got, f) == (size_t)got;
            ok &= got == 0;
        } else if (ok) {
            size_t got;
            while (ok && (got = fread(buf, 1, sizeof(buf), f))) ok = send(dc, buf, got, 0) == (ssize_t)got;
        }
        if (d) closedir(d);
        if (f && fclose(f)) ok = false;
        if (dc >= 0) close(dc);
        say(c, ok ? "226 Done\r\n" : "426 Failed\r\n");
    } else if (!strcasecmp(line, "QUIT")) say(c, "221 Bye\r\n");
    else say(c, "502 Not supported\r\n");
}

static void ftp(void) {
    u32 ip = 0;
    nifmGetCurrentIpAddress(&ip);
    if (!ip || R_FAILED(socketInitializeDefault())) { snprintf(status, sizeof(status), T("No network", "Нет сети", "Sin red")); return; }
    int srv = listener(5000), c = -1, pasv = -1;
    char cwd[256] = "/";
    while (srv >= 0 && appletMainLoop() && !(keys() & HidNpadButton_B)) {
        clear();
        { char t[600]; snprintf(t, sizeof(t), T("FTP server: ftp://%u.%u.%u.%u:5000\nAnyone on this Wi-Fi can connect. Use at home only.\n%s\n\nB: stop", "FTP-сервер: ftp://%u.%u.%u.%u:5000\nПодключиться может любой в этой Wi-Fi сети.\n%s\n\nB: стоп", "Servidor FTP: ftp://%u.%u.%u.%u:5000\nCualquiera en esta Wi-Fi puede conectarse.\n%s\n\nB: parar"), ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24, c < 0 ? T("Waiting...", "Ожидание...", "Esperando...") : T("Connected", "Подключено", "Conectado")); printf("%s", ru(t)); }
        consoleUpdate(NULL);
        if (c < 0) {
            c = wait_accept(srv, 0);
            if (c >= 0) { strcpy(cwd, "/"); say(c, "220 MultiTool-NX\r\n"); }
            continue;
        }
        struct pollfd pf = { c, POLLIN, 0 };
        if (poll(&pf, 1, 0) <= 0) continue;
        char line[512];
        int got = recv(c, line, sizeof(line) - 1, 0);
        if (got <= 0) { close(c); c = -1; continue; }
        line[got] = 0;
        line[strcspn(line, "\r\n")] = 0;
        command(c, &pasv, cwd, line, ip);
    }
    if (c >= 0) close(c);
    if (pasv >= 0) close(pasv);
    if (srv >= 0) close(srv); else snprintf(status, sizeof(status), T("FTP: cannot open port", "FTP: порт занят", "FTP: no se puede abrir el puerto"));
    socketExit();
}

/* ---------- secret ---------- */
static void egg(void) {
    static const char *art[] = {
        "    \\ | | /", "   \\ \\| |/ /", "    \\_\\|/_/", "    /XXXXX\\",
        "   /XXXXXXX\\", "   |XXXXXXX|", "   |XXXXXXX|", "   \\XXXXXXX/", "    \\XXXXX/" };
    int frame = 0;
    while (appletMainLoop() && !(keys() & HidNpadButton_B)) {
        printf("\x1b[0;40;37m\x1b[2J");
        for (int i = 0; i < 9; i++)
            printf("\x1b[%d;34H\x1b[%dm%s", 12 + i, i < 3 ? 32 : 33, art[i]);
        printf("\x1b[%d;24H\x1b[%dm%s", 25, 31 + frame / 10 % 6,
               ru(T("You found the secret pineapple!", "Вы нашли секретный ананас!", "¡Has encontrado la piña secreta!")));
        printf("\x1b[28;24H\x1b[37mpineapplezz_ and Claude      B: OK");
        consoleUpdate(NULL);
        frame++;
    }
}

/* Up Up Down Down Left Right Left Right B A; true on the last A */
static bool konami(u64 k) {
    static const u64 code[10] = { HidNpadButton_AnyUp, HidNpadButton_AnyUp, HidNpadButton_AnyDown, HidNpadButton_AnyDown,
        HidNpadButton_AnyLeft, HidNpadButton_AnyRight, HidNpadButton_AnyLeft, HidNpadButton_AnyRight, HidNpadButton_B, HidNpadButton_A };
    static int step = 0;
    if (!k) return false;
    if (k & code[step]) step++;
    else if (!(step == 2 && (k & HidNpadButton_AnyUp))) step = (k & HidNpadButton_AnyUp) ? 1 : 0;
    if (step < 10) return false;
    step = 0;
    return true;
}

/* ---------- updates from GitHub ---------- */
#define NOUPDATE "sdmc:/config/MultiTool-NX/noupdate"
static char reply[0x40000];
static size_t reply_len;
static size_t to_mem(char *d, size_t s, size_t n, void *u) {
    size_t all = s * n;
    if (reply_len + all >= sizeof(reply)) return 0;
    memcpy(reply + reply_len, d, all);
    reply_len += all;
    reply[reply_len] = 0;
    return all;
}

static bool fetch(const char *url, FILE *file, long seconds) {
    CURL *c = curl_easy_init();
    if (!c) return false;
    reply_len = 0;
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "MultiTool-NX");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 4L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, seconds);
    if (file) curl_easy_setopt(c, CURLOPT_WRITEDATA, file);
    else curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, to_mem);
    CURLcode rc = curl_easy_perform(c);
    curl_easy_cleanup(c);
    return rc == CURLE_OK;
}

static bool newer(const char *s) {
    int a, b, x = 0, y = 0;
    sscanf(APP_VERSION, "%d.%d", &x, &y);
    for (; *s; s++)
        if (*s >= '0' && *s <= '9' && sscanf(s, "%d.%d", &a, &b) == 2) return a > x || (a == x && b > y);
    return false;
}

/* downloads the .nro (or the .nro inside the .zip) and swaps it in only if it is a real NRO */
static bool install(const char *url, bool zip, const char *self) {
    const char *tmp = "sdmc:/config/MultiTool-NX/update.tmp", *fresh = "sdmc:/config/MultiTool-NX/update.nro";
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fetch(url, f, 120);
    if (fclose(f)) ok = false;
    if (ok && zip) {
        unzFile z = unzOpen(tmp);
        ok = false;
        char name[512];
        for (int r = z ? unzGoToFirstFile(z) : -1; r == UNZ_OK; r = unzGoToNextFile(z)) {
            unzGetCurrentFileInfo(z, NULL, name, sizeof(name) - 1, NULL, 0, NULL, 0);
            size_t l = strlen(name);
            if (l > 4 && !strcasecmp(name + l - 4, ".nro")) { ok = zip_write(z, fresh); break; }
        }
        if (z) unzClose(z);
    } else if (ok) { remove(fresh); ok = !rename(tmp, fresh); }
    char magic[4] = "";
    if (ok && (f = fopen(fresh, "rb"))) {
        ok = !fseek(f, 0x10, SEEK_SET) && fread(magic, 1, 4, f) == 4 && !memcmp(magic, "NRO0", 4);
        fclose(f);
    } else ok = false;
    if (ok) ok = copy_file(fresh, self);
    remove(tmp);
    return ok;
}

/* true = updated, the app should close */
static bool check_update(const char *self) {
    if (!access(NOUPDATE, F_OK) || R_FAILED(socketInitializeDefault())) return false;
    curl_global_init(CURL_GLOBAL_DEFAULT);
    bool updated = false, zip = false;
    char url[600] = "";
    if (fetch("https://api.github.com/repos/pineapplzz-codezz/multitool-nx/releases/latest", NULL, 6)) {
        const char *p = reply;
        while ((p = strstr(p, "\"browser_download_url\""))) {
            p = strstr(p + 22, "https://");
            if (!p) break;
            char u[600];
            snprintf(u, sizeof(u), "%.*s", (int)strcspn(p, "\""), p);
            size_t l = strlen(u);
            bool nro = l > 4 && !strcasecmp(u + l - 4, ".nro"), z = l > 4 && !strcasecmp(u + l - 4, ".zip");
            if ((nro || (z && !url[0])) && newer(strrchr(u, '/'))) { strcpy(url, u); zip = z; }
        }
    }
    while (url[0] && appletMainLoop()) {
        clear();
        printf("\x1b[18;25H%s", ru(T("An update is available. Update?", "Есть обновление, обновиться?", "Hay una actualización. ¿Instalar?")));
        printf("\x1b[22;25HA: %s    B: %s", ru(T("Yes", "Да", "Sí")), ru(T("No", "Нет", "No")));
        printf("\x1b[24;25HY: %s", ru(T("Turn off update checks", "Отключить проверку обновлений", "No buscar actualizaciones")));
        consoleUpdate(NULL);
        u64 k = keys();
        if (k & HidNpadButton_B) break;
        if (k & HidNpadButton_Y) { FILE *f = fopen(NOUPDATE, "w"); if (f) fclose(f); break; }
        if (k & HidNpadButton_A) {
            clear(); printf("%s", ru(T("Downloading...", "Загрузка...", "Descargando..."))); consoleUpdate(NULL);
            updated = install(url, zip, self);
            snprintf(status, sizeof(status), "%s", updated ? "OK" : T("Update failed", "Не удалось обновить", "Error al actualizar"));
            break;
        }
    }
    curl_global_cleanup();
    socketExit();
    return updated;
}

int main(int argc, char **argv) {
    cyrillic_font(consoleInit(NULL));
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    padRepeaterInitialize(&repeater, 20, 4);
    hidInitializeTouchScreen();
    mkdir("sdmc:/config", 0777);
    mkdir("sdmc:/config/MultiTool-NX", 0777);
    setInitialize(); setsysInitialize(); nsInitialize(); lblInitialize(); psmInitialize(); spsmInitialize();
    nifmInitialize(NifmServiceType_System);
    tsInitialize(); timeInitialize();
    accountInitialize(AccountServiceType_System);
    u64 code = 0;
    setGetSystemLanguage(&code);
    lang_ui = !strncmp((char *)&code, "ru", 2) ? 1 : !strncmp((char *)&code, "es", 2) ? 2 : 0;
    FILE *lf = fopen(LANG_CFG, "r");
    if (lf) { if (fscanf(lf, "%d", &lang_ui) != 1 || lang_ui < 0 || lang_ui > 2) lang_ui = 0; fclose(lf); }
    FILE *f = fopen(CFG, "r");
    if (f) { if (fscanf(f, "%d", &theme) != 1 || theme < 0 || theme > 7) theme = 0; fclose(f); }

    if (check_update(argc > 0 ? argv[0] : "sdmc:/switch/multitool-nx.nro")) {
        clear(); printf("%s", ru(T("Updated. Press A to exit, then start the app again.", "Обновлено. Нажмите A для выхода и запустите снова.", "Actualizado. Pulsa A y vuelve a abrir la app.")));
        consoleUpdate(NULL);
        while (appletMainLoop() && !(keys() & HidNpadButton_A));
        goto done;
    }
    int tab = 0, cur = 0;
    while (appletMainLoop()) {
        const char *t[2][13] = {
          { T("Games","Игры","Juegos"), "Homebrew", T("System info","Система и память","Sistema y memoria"), T("Brightness","Яркость","Brillo"),
            "Wi-Fi", "Bluetooth", T("Backup saves","Бэкап сейвов","Copiar partidas"), T("Restore saves","Восстановить сейвы","Restaurar partidas"),
            T("File manager","Файловый менеджер","Gestor de archivos"), T("FTP server","FTP-сервер","Servidor FTP"), T("Controller test","Тест контроллеров","Prueba de mandos"),
            T("Reboot","Перезагрузка","Reiniciar"), T("Power off","Выключить","Apagar") },
          { T("Album","Альбом","Album"), T("Mii editor","Редактор Mii","Editor de Mii"), T("Web browser","Браузер","Navegador"),
            T("Controllers","Контроллеры","Mandos"), T("Users","Пользователи","Usuarios") } };
        const char *bottom[3] = { T("Exit","Выход","Salir"), T("Language","Язык","Idioma"), T("Background","Фон","Fondo") };
        int count = tab ? 5 : 13, total = count + 3;
        if (cur >= total) cur = 0;
        clear();
        header();
        printf("\x1b[5;8H%c %s", tab == 0 ? '[' : ' ', ru(T("System / Storage","Система / Память","Sistema / Memoria")));
        printf("\x1b[5;45H%c %s", tab == 1 ? '[' : ' ', ru(T("Applets","Аплеты","Applets")));
        printf("\x1b[6;%dH^ %s", tab ? 47 : 10, ru(T("Selected","Выбрано","Elegido")));
        for (int i = 0; i < total; i++) {
            int row = i < count ? 8 + i : 34 + i - count;
            printf("\x1b[%d;1H%3d\x1b[%d;7H%c %s", row, i + 1, row, i == cur ? '>' : ' ', ru(i < count ? t[tab][i] : bottom[i - count]));
        }
        printf("\x1b[39;8H%s", ru(T("A: select  Left/Right: category", "A: выбрать  Влево/вправо: раздел", "A: elegir  Izq./der.: sección")));
        printf("\x1b[40;8H%.70s", ru(status));
        consoleUpdate(NULL);
        u64 k = keys();
        if (konami(k)) { egg(); continue; }
        if (k & HidNpadButton_AnyDown) cur = (cur + 1) % total;
        if (k & HidNpadButton_AnyUp) cur = (cur + total - 1) % total;
        if (k & (HidNpadButton_AnyLeft | HidNpadButton_AnyRight | HidNpadButton_L | HidNpadButton_R)) { tab ^= 1; cur = 0; }
        if (tap_y == 5 || tap_y == 6) { tab = tap_x >= 43; cur = 0; }
        if (tap_y >= 8 && tap_y < 8 + count) { cur = tap_y - 8; k |= HidNpadButton_A; }
        if (tap_y >= 34 && tap_y < 37) { cur = count + tap_y - 34; k |= HidNpadButton_A; }
        if (!(k & HidNpadButton_A)) continue;
        status[0] = 0;
        bool on = false;
        if (cur == count) break;
        if (cur == count + 1) language();
        else if (cur == count + 2) background();
        else if (tab == 1) {
            if (cur == 0) report("Album", albumLaShowAllAlbumFiles());
            if (cur == 1) report("Mii", miiLaShowMiiEdit(MiiSpecialKeyCode_Normal));
            if (cur == 2) web();
            if (cur == 3) { HidLaControllerSupportArg a; hidLaCreateControllerSupportArg(&a); report("Controllers", hidLaShowControllerSupport(NULL, &a)); }
            if (cur == 4) users();
        } else {
            if (cur == 0) games();
            if (cur == 1 && homebrew()) break;
            if (cur == 2) info();
            if (cur == 3) brightness();
            if (cur == 4) { Result rc = nifmIsWirelessCommunicationEnabled(&on); if (R_SUCCEEDED(rc)) rc = nifmSetWirelessCommunicationEnabled(!on); report(on ? "Wi-Fi off" : "Wi-Fi on", rc); }
            if (cur == 5) { Result rc = setsysGetBluetoothEnableFlag(&on); if (R_SUCCEEDED(rc)) rc = setsysSetBluetoothEnableFlag(!on); report(on ? "Bluetooth off" : "Bluetooth on", rc); }
            if (cur == 6) backup(false);
            if (cur == 7) backup(true);
            if (cur == 8 && warn()) files();
            if (cur == 9 && warn()) ftp();
            if (cur == 10) padtest();
            if (cur == 11) report("Reboot", spsmShutdown(true));
            if (cur == 12) report("Power off", spsmShutdown(false));
        }
    }

done:
    accountExit(); tsExit(); nifmExit(); spsmExit(); psmExit(); lblExit(); nsExit(); setsysExit(); setExit();
    consoleExit(NULL);
    return 0;
}
