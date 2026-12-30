#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <malloc.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "version.h"
#include "audio_test.h"

enum {
    PATTERN_GEOMETRY, PATTERN_OVERSCAN, PATTERN_PLUGE, PATTERN_COLOR_BARS,
    PATTERN_CHECKER, PATTERN_CONVERGENCE, PATTERN_SHARPNESS, PATTERN_COLOR_BLEED,
    PATTERN_WHITE, PATTERN_GRAY, PATTERN_RED, PATTERN_GREEN, PATTERN_BLUE,
    PATTERN_SCROLL_GRID, PATTERN_DROP_SHADOW, PATTERN_FLICKER, PATTERN_FRAME_TIMER,
    PATTERN_AUDIO_TEST, PATTERN_AV_SYNC, PATTERN_COUNT
};
#define FIRST_FULL_FIELD PATTERN_WHITE
#define FULL_FIELD_COUNT (PATTERN_BLUE - PATTERN_WHITE + 1)
#define CHECKER_TILE_SIZE 64
#define DEFAULT_CHECKER_INDEX 4
#define DEFAULT_SCROLL_SPEED_INDEX 4
#define VIDEO_MODE_COUNT 4
#define LOGICAL_WIDTH 640
#define LOGICAL_HEIGHT 480
#define MODE_CONFIRM_SECONDS 10
#define CONVERGENCE_DEFAULT_SPACING 40
#define CONVERGENCE_MIN_SPACING 20
#define CONVERGENCE_MAX_SPACING 80
#define CONVERGENCE_SPACING_STEP 10

typedef struct {
    const char *name;
    short mode;
    short interlace;
    short field;
    int width;
    int height;
    int refresh_hz;
} VideoMode;

static const VideoMode video_modes[VIDEO_MODE_COUNT] = {
    {"PAL 576I",  GS_MODE_PAL,  GS_INTERLACED,    GS_FIELD, 640, 512, 50},
    {"PAL 288P",  GS_MODE_PAL,  GS_NONINTERLACED, GS_FRAME, 640, 256, 50},
    {"NTSC 480I", GS_MODE_NTSC, GS_INTERLACED,    GS_FIELD, 640, 448, 60},
    {"NTSC 240P", GS_MODE_NTSC, GS_NONINTERLACED, GS_FRAME, 640, 224, 60}
};

static GSGLOBAL *gs;
static unsigned char pad_buffer[256] __attribute__((aligned(64)));
static unsigned int old_buttons;
static int pattern;
static int show_help = 1;
static int menu_open;
static int menu_selection;
static int video_mode_index;
static int previous_video_mode;
static int mode_confirm_frames;
static unsigned int pattern_frame;
static int animation_paused;
static volatile unsigned int vsync_count;
static int vsync_handler_id = -1;
static unsigned int last_vsync;
static unsigned int timer_missed;
static int timer_camera;
static int audio_status; /* 0 uninitialized, 1 ready, -1 unavailable */
static int audio_channel = AUDIO_MONO;
static int audio_frequency_index = 1;
static const int audio_frequencies[] = {100, 440, 1000, 4000};
static const char *const audio_channels[] = {"LEFT ONLY", "RIGHT ONLY", "MONO IN PHASE", "STEREO ANTI PHASE"};
static int audio_enabled;
static int av_pulse_pending;
static unsigned int av_last_cycle = ~0u;

static int on_vblank(int cause)
{
    (void)cause;
    ++vsync_count;
    ExitHandler();
    return 0;
}

static int audio_pattern(void)
{
    return pattern == PATTERN_AUDIO_TEST || pattern == PATTERN_AV_SYNC;
}

static void stop_test_audio(void)
{
    audio_enabled = 0;
    av_pulse_pending = 0;
    audio_test_stop();
}

static void toggle_test_audio(void)
{
    if (audio_enabled) {
        stop_test_audio();
        return;
    }
    if (!audio_status)
        audio_status = audio_test_init() == 0 ? 1 : -1;
    if (audio_status == 1) {
        audio_enabled = 1;
        pattern_frame = 0;
        av_last_cycle = ~0u;
        last_vsync = vsync_count;
    }
}
static int scroll_speed_index = DEFAULT_SCROLL_SPEED_INDEX;
static int scroll_vertical;
static int flicker_period_index;
static int flicker_acknowledged;
static int flicker_warning;
static int pluge_wide;
static int ire_index; /* Zero selects PLUGE, other values select a nominal IRE field. */
static const int ire_levels[] = {0, 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
static int checker_index = DEFAULT_CHECKER_INDEX;
static int checker_uploaded_size;
static GSTEXTURE checker_texture;
static u32 checker_pixels[CHECKER_TILE_SIZE * CHECKER_TILE_SIZE] __attribute__((aligned(128)));
static int shadow_speed_index = 1;
static int shadow_flat_background;
static int color_bars_full_amplitude;
static int color_bars_smpte;
static int convergence_spacing = CONVERGENCE_DEFAULT_SPACING;
static const int field_default_levels[FULL_FIELD_COUNT] = {255,128,255,255,255};
static int field_levels[FULL_FIELD_COUNT] = {255,128,255,255,255};

static const int scroll_speeds[6] = {-4, -2, -1, 1, 2, 4};
static const char *scroll_speed_names[6] = {
    "SPEED -4", "SPEED -2", "SPEED -1", "SPEED +1", "SPEED +2", "SPEED +4"
};
static const int flicker_periods[4] = {1, 2, 4, 8};
static const char *flicker_period_names[4] = {
    "PERIOD 1 FRAME", "PERIOD 2 FRAMES", "PERIOD 4 FRAMES", "PERIOD 8 FRAMES"
};
static const int shadow_speeds[] = {1, 2, 4};
static const char *shadow_speed_names[] = {"SPEED 1", "SPEED 2", "SPEED 4"};

static const VideoMode *current_video_mode(void)
{
    return &video_modes[video_mode_index];
}

static float screen_y(float logical_y)
{
    return logical_y * (float)gs->Height / (float)LOGICAL_HEIGHT;
}

static u64 rgb(unsigned int r, unsigned int g, unsigned int b)
{
    return GS_SETREG_RGBAQ(r, g, b, 0x80, 0x00);
}

static void rect(float x1, float y1, float x2, float y2, u64 color)
{
    gsKit_prim_sprite(gs, x1, screen_y(y1), x2, screen_y(y2), 1, color);
}

/* Raw GS coordinates for patterns that must address exact output pixels. */
static void pixel_rect(float x1, float y1, float x2, float y2, u64 color)
{
    gsKit_prim_sprite(gs, x1, y1, x2, y2, 1, color);
}

static void line(float x1, float y1, float x2, float y2, u64 color)
{
    gsKit_prim_line(gs, x1, screen_y(y1), x2, screen_y(y2), 2, color);
}

static void outline(float x1, float y1, float x2, float y2, u64 color)
{
    line(x1, y1, x2, y1, color);
    line(x2, y1, x2, y2, color);
    line(x2, y2, x1, y2, color);
    line(x1, y2, x1, y1, color);
}

static void circle(float cx, float cy, float rx, float ry, u64 color)
{
    int i;
    float px = cx + rx;
    float py = cy;
    for (i = 1; i <= 96; ++i) {
        const float a = (float)i * 6.28318530718f / 96.0f;
        const float x = cx + cosf(a) * rx;
        const float y = cy + sinf(a) * ry;
        line(px, py, x, y, color);
        px = x;
        py = y;
    }
}

/* Compact 5x7 font. Each byte is one row, most significant five bits used. */
static const unsigned char *glyph(char c)
{
    static const unsigned char blank[7] = {0,0,0,0,0,0,0};
    static const unsigned char digits[10][7] = {
        {0x70,0x88,0x98,0xA8,0xC8,0x88,0x70}, {0x20,0x60,0x20,0x20,0x20,0x20,0x70},
        {0x70,0x88,0x08,0x10,0x20,0x40,0xF8}, {0xF0,0x08,0x08,0x70,0x08,0x08,0xF0},
        {0x10,0x30,0x50,0x90,0xF8,0x10,0x10}, {0xF8,0x80,0x80,0xF0,0x08,0x08,0xF0},
        {0x30,0x40,0x80,0xF0,0x88,0x88,0x70}, {0xF8,0x08,0x10,0x20,0x40,0x40,0x40},
        {0x70,0x88,0x88,0x70,0x88,0x88,0x70}, {0x70,0x88,0x88,0x78,0x08,0x10,0x60}
    };
    static const unsigned char letters[26][7] = {
        {0x70,0x88,0x88,0xF8,0x88,0x88,0x88}, {0xF0,0x88,0x88,0xF0,0x88,0x88,0xF0},
        {0x70,0x88,0x80,0x80,0x80,0x88,0x70}, {0xE0,0x90,0x88,0x88,0x88,0x90,0xE0},
        {0xF8,0x80,0x80,0xF0,0x80,0x80,0xF8}, {0xF8,0x80,0x80,0xF0,0x80,0x80,0x80},
        {0x70,0x88,0x80,0xB8,0x88,0x88,0x78}, {0x88,0x88,0x88,0xF8,0x88,0x88,0x88},
        {0x70,0x20,0x20,0x20,0x20,0x20,0x70}, {0x38,0x10,0x10,0x10,0x90,0x90,0x60},
        {0x88,0x90,0xA0,0xC0,0xA0,0x90,0x88}, {0x80,0x80,0x80,0x80,0x80,0x80,0xF8},
        {0x88,0xD8,0xA8,0xA8,0x88,0x88,0x88}, {0x88,0xC8,0xA8,0x98,0x88,0x88,0x88},
        {0x70,0x88,0x88,0x88,0x88,0x88,0x70}, {0xF0,0x88,0x88,0xF0,0x80,0x80,0x80},
        {0x70,0x88,0x88,0x88,0xA8,0x90,0x68}, {0xF0,0x88,0x88,0xF0,0xA0,0x90,0x88},
        {0x78,0x80,0x80,0x70,0x08,0x08,0xF0}, {0xF8,0x20,0x20,0x20,0x20,0x20,0x20},
        {0x88,0x88,0x88,0x88,0x88,0x88,0x70}, {0x88,0x88,0x88,0x88,0x88,0x50,0x20},
        {0x88,0x88,0x88,0xA8,0xA8,0xD8,0x88}, {0x88,0x88,0x50,0x20,0x50,0x88,0x88},
        {0x88,0x88,0x50,0x20,0x20,0x20,0x20}, {0xF8,0x08,0x10,0x20,0x40,0x80,0xF8}
    };
    static const unsigned char dash[7] = {0,0,0,0x70,0,0,0};
    static const unsigned char slash[7] = {0x08,0x08,0x10,0x20,0x40,0x80,0x80};
    static const unsigned char plus[7] = {0,0x20,0x20,0xF8,0x20,0x20,0};
    static const unsigned char dot[7] = {0,0,0,0,0,0x20,0x20};
    static const unsigned char percent[7] = {0xC8,0xD0,0x10,0x20,0x40,0x58,0x98};
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return digits[c - '0'];
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
    if (c == '-') return dash;
    if (c == '/') return slash;
    if (c == '+') return plus;
    if (c == '.') return dot;
    if (c == '%') return percent;
    return blank;
}

static void text(float x, float y, const char *s, int scale, u64 color)
{
    for (; *s; ++s, x += 6 * scale) {
        const unsigned char *g = glyph(*s);
        int yy, xx;
        for (yy = 0; yy < 7; ++yy)
            for (xx = 0; xx < 5; ++xx)
                if (g[yy] & (0x80 >> xx))
                    rect(x + xx * scale, y + yy * scale,
                         x + (xx + 1) * scale, y + (yy + 1) * scale, color);
    }
}

static void draw_grid(int w, int h)
{
    const u64 minor = rgb(55, 55, 55);
    const u64 major = rgb(180, 180, 180);
    const u64 center = rgb(255, 55, 55);
    int x, y;
    for (x = 0; x <= w; x += 32) line(x, 0, x, h - 1, (x % 128) ? minor : major);
    for (y = 0; y <= h; y += 32) line(0, y, w - 1, y, (y % 128) ? minor : major);
    outline(1, 1, w - 2, h - 2, rgb(255,255,255));
    line(w / 2, 0, w / 2, h - 1, center);
    line(0, h / 2, w - 1, h / 2, center);
    circle(w / 2, h / 2, h * 0.36f, h * 0.36f, rgb(255,255,255));
    circle(w / 2, h / 2, h * 0.18f, h * 0.18f, major);
}

static void draw_overscan(int w, int h)
{
    const int pct[] = {100, 95, 90, 85, 80};
    const u64 colors[] = {0,0,0,0,0};
    int i;
    (void)colors;
    for (i = 0; i < 5; ++i) {
        const float dx = w * (100 - pct[i]) / 200.0f;
        const float dy = h * (100 - pct[i]) / 200.0f;
        u64 c = (i == 0) ? rgb(255,255,255) : (i == 1) ? rgb(255,70,70) :
                (i == 2) ? rgb(70,255,70) : (i == 3) ? rgb(70,120,255) : rgb(255,220,50);
        outline(dx + 1, dy + 1, w - dx - 2, h - dy - 2, c);
        if (i) {
            char label[4] = {(char)('0' + pct[i] / 10), (char)('0' + pct[i] % 10), 0, 0};
            text(dx + 6, dy + 6, label, 1, c);
        }
    }
    line(w / 2, 0, w / 2, h, rgb(100,100,100));
    line(0, h / 2, w, h / 2, rgb(100,100,100));
}

static void draw_pluge(int w, int h)
{
    if (ire_index) {
        const int level = (ire_levels[ire_index] * 255 + 50) / 100;
        rect(0, 0, w, h, rgb(level,level,level));
        return;
    }
    const int levels[12] = {0, 8, 16, 24, 32, 48, 64, 96, 128, 160, 192, 255};
    int i;
    float bw = (float)w / 12.0f;
    for (i = 0; i < 12; ++i)
        rect(i * bw, 0, (i + 1) * bw + 1, h * 0.70f, rgb(levels[i],levels[i],levels[i]));
    rect(0, h * 0.70f, w, h, rgb(16,16,16));
    rect(w * 0.18f, h * 0.76f, w * 0.34f, h * 0.94f, rgb(0,0,0));
    if (pluge_wide) {
        rect(w * 0.42f, h * 0.76f, w * 0.58f, h * 0.94f, rgb(4,4,4));
        rect(w * 0.66f, h * 0.76f, w * 0.82f, h * 0.94f, rgb(32,32,32));
    } else {
        rect(w * 0.42f, h * 0.76f, w * 0.58f, h * 0.94f, rgb(8,8,8));
        rect(w * 0.66f, h * 0.76f, w * 0.82f, h * 0.94f, rgb(24,24,24));
    }
}

/* SMPTE EG 1-style layout contributed by jrupinski.
 * The -I/+Q patches are RGB approximations; below-black PLUGE is clipped. */
static void draw_smpte_bars(int w, int h, int level)
{
    const int c[7][3] = {
        {level,level,level},{level,level,0},{0,level,level},{0,level,0},
        {level,0,level},{level,0,0},{0,0,level}
    };
    const float top_end = h * 2.0f / 3.0f;
    const float bottom_start = h * 0.75f;
    int i;
    for (i = 0; i < 7; ++i) {
        const float left = (float)i*w/7;
        const float right = (float)(i+1)*w/7;
        rect(left, 0, right, top_end, rgb(c[i][0],c[i][1],c[i][2]));
        if (!(i & 1))
            rect(left, top_end, right, bottom_start,
                 rgb(c[6-i][0],c[6-i][1],c[6-i][2]));
    }
    rect(0, bottom_start, w*5/28.0f, h, rgb(0,14,56));
    rect(w*5/28.0f, bottom_start, w*10/28.0f, h, rgb(255,255,255));
    rect(w*10/28.0f, bottom_start, w*15/28.0f, h, rgb(32,0,87));
    /* The -4% and reference-black patches both render as cleared black. */
    rect(w*17/21.0f, bottom_start, w*6/7.0f, h, rgb(10,10,10));
}

static void draw_color_bars(int w, int h)
{
    const int level = color_bars_full_amplitude ? 255 : 191;
    if (color_bars_smpte) {
        draw_smpte_bars(w, h, level);
        return;
    }
    const int c[8][3] = {
        {level,level,level},{level,level,0},{0,level,level},{0,level,0},
        {level,0,level},{level,0,0},{0,0,level},{0,0,0}
    };
    int i;
    for (i = 0; i < 8; ++i)
        rect((float)i*w/8, 0, (float)(i+1)*w/8 + 1, h*0.72f, rgb(c[i][0],c[i][1],c[i][2]));
    rect(0, h*0.72f, w/4, h, rgb(0,0,level));
    rect(w/4, h*0.72f, w/2, h, rgb(16,16,16));
    rect(w/2, h*0.72f, 3*w/4, h, rgb(235,235,235));
    rect(3*w/4, h*0.72f, w, h, rgb(level,0,0));
}

static void draw_checker(int w, int h)
{
    int x, y;
    const int size = 1 << checker_index;
    const int tile = CHECKER_TILE_SIZE;
    if (checker_texture.Vram == GSKIT_ALLOC_ERROR) {
        text(32, 54, "CHECKER TEXTURE UNAVAILABLE", 2, rgb(255,220,50));
        return;
    }
    if (checker_uploaded_size != size) {
        for (y = 0; y < tile; ++y)
            for (x = 0; x < tile; ++x)
                checker_pixels[y * tile + x] =
                    ((x / size + y / size) & 1) ? 0x80ffffffu : 0x80000000u;
        gsKit_texture_upload(gs, &checker_texture);
        checker_uploaded_size = size;
    }
    for (y = 0; y < h; y += tile) {
        const int height = h - y < tile ? h - y : tile;
        for (x = 0; x < w; x += tile) {
            const int width = w - x < tile ? w - x : tile;
            gsKit_prim_sprite_texture(gs, &checker_texture, x, y, 0, 0,
                                      x + width, y + height, width, height,
                                      1, rgb(128,128,128));
        }
    }
}

static void draw_convergence(int w, int h)
{
    int x, y;
    const int spacing = convergence_spacing;
    const int major_spacing = 4 * spacing;
    const u64 white = rgb(255,255,255);
    const u64 gray = rgb(72,72,72);
    for (x = spacing; x < w; x += spacing)
        line(x, 0, x, h, (x % major_spacing) ? gray : white);
    for (y = spacing; y < h; y += spacing)
        line(0, y, w, y, (y % major_spacing) ? gray : white);
    for (y = spacing; y < h; y += spacing) {
        for (x = spacing; x < w; x += spacing) {
            rect(x - 4, y - 1, x + 5, y + 2, white);
            rect(x - 1, y - 4, x + 2, y + 5, white);
        }
    }
    outline(1, 1, w - 2, h - 2, white);
}

static void draw_sharpness(int w, int h)
{
    int x, y;
    const int half_w = w / 2;
    const int half_h = h / 2;
    pixel_rect(0, 0, w, h, rgb(0,0,0));

    /* One- and two-pixel vertical stripes. */
    for (x = 0; x < half_w; ++x)
        if (x & 1) pixel_rect(x, 0, x + 1, half_h, rgb(255,255,255));
    for (x = half_w; x < w; x += 4)
        pixel_rect(x, 0, x + 2, half_h, rgb(255,255,255));

    /* One- and two-pixel horizontal stripes. */
    for (y = half_h; y < h; ++y)
        if (y & 1) pixel_rect(0, y, half_w, y + 1, rgb(255,255,255));
    for (y = half_h; y < h; y += 4)
        pixel_rect(half_w, y, w, y + 2, rgb(255,255,255));

    pixel_rect(half_w - 1, 0, half_w + 1, h, rgb(128,128,128));
    pixel_rect(0, half_h - 1, w, half_h + 1, rgb(128,128,128));
}

static void draw_color_bleed(int w, int h)
{
    u64 test_colors[6];
    int i;
    const float top = h * 0.10f;
    const float bottom = h * 0.90f;
    const float band = (float)w / 6.0f;
    test_colors[0] = rgb(255,0,0);
    test_colors[1] = rgb(0,255,0);
    test_colors[2] = rgb(0,0,255);
    test_colors[3] = rgb(0,255,255);
    test_colors[4] = rgb(255,0,255);
    test_colors[5] = rgb(255,255,0);
    rect(0, 0, w, h, rgb(32,32,32));
    for (i = 0; i < 6; ++i) {
        const float x1 = i * band;
        const float x2 = (i + 1) * band;
        rect(x1, top, x2 + 1, bottom, test_colors[i]);
        rect(x1 + band * 0.46f, top, x1 + band * 0.54f, bottom, rgb(255,255,255));
        rect(x1 + band * 0.485f, top, x1 + band * 0.515f, bottom, rgb(0,0,0));
    }
    line(0, h / 2, w, h / 2, rgb(255,255,255));
}

static int is_full_field(int index)
{
    return index >= FIRST_FULL_FIELD && index < FIRST_FULL_FIELD + FULL_FIELD_COUNT;
}

static void draw_full_field(int w, int h, int index)
{
    const int level = field_levels[index];
    rect(0, 0, w, h, rgb(index <= 2 ? level : 0,
                         index <= 1 || index == 3 ? level : 0,
                         index <= 1 || index == 4 ? level : 0));
}

static void format_number(char *out, unsigned int value, int digits)
{
    int i;
    out[digits] = 0;
    for (i = digits - 1; i >= 0; --i) {
        out[i] = (char)('0' + value % 10u);
        value /= 10u;
    }
}

static void draw_scroll_grid(int w, int h)
{
    const int speed = scroll_speeds[scroll_speed_index];
    const int travel = (scroll_vertical ? h : w) + 96;
    int offset = ((int)(pattern_frame % 128u) * speed) % 128;
    int marker = ((int)(pattern_frame % (unsigned int)travel) * speed) % travel;
    int x, y, marker_x, marker_y, x_offset, y_offset;
    if (offset < 0) offset += 128;
    if (marker < 0) marker += travel;
    marker -= 48;
    x_offset = scroll_vertical ? 0 : offset;
    y_offset = scroll_vertical ? offset : 0;
    marker_x = scroll_vertical ? w / 2 : marker;
    marker_y = scroll_vertical ? marker : h / 2;
    rect(0, 0, w, h, rgb(12,12,12));
    for (x = x_offset % 32; x <= w; x += 32)
        line(x, 0, x, h, (x - x_offset) % 128 ? rgb(75,75,75) : rgb(190,190,190));
    for (y = y_offset % 32; y <= h; y += 32)
        line(0, y, w, y, (y - y_offset) % 128 ? rgb(75,75,75) : rgb(190,190,190));
    rect(marker_x - 20, marker_y - 20, marker_x + 20, marker_y + 20, rgb(255,220,50));
    outline(marker_x - 24, marker_y - 24, marker_x + 24, marker_y + 24, rgb(255,255,255));
    rect(12, 12, 142, 36, rgb(0,0,0));
    text(20, 18, scroll_speed_names[scroll_speed_index], 2, rgb(255,220,50));
}

static void draw_drop_shadow(int w, int h)
{
    const int size = 32;
    const int travel = w - 160;
    int cycle = ((int)(pattern_frame % (unsigned int)(travel * 2)) *
                 shadow_speeds[shadow_speed_index]) % (travel * 2);
    int object_x;
    int x, y;
    if (cycle > travel) cycle = travel * 2 - cycle;
    object_x = 48 + cycle;
    if (shadow_flat_background) {
        rect(0, 0, w, h, rgb(90,125,155));
    } else {
        for (y = 0; y < h; y += size)
            for (x = 0; x < w; x += size)
                rect(x, y, x + size, y + size,
                     ((x / size + y / size) & 1) ? rgb(45,75,105) : rgb(90,125,155));
    }
    if ((pattern_frame & 1u) == 0)
        rect(object_x + 10, h / 2 - 22, object_x + 74, h / 2 + 42, rgb(0,0,0));
    rect(object_x, h / 2 - 32, object_x + 64, h / 2 + 32, rgb(235,235,235));
    outline(object_x, h / 2 - 32, object_x + 64, h / 2 + 32, rgb(255,255,255));
    line(object_x, h / 2, object_x + 64, h / 2, rgb(70,70,70));
    line(object_x + 32, h / 2 - 32, object_x + 32, h / 2 + 32, rgb(70,70,70));
    rect(12, 12, 142, 36, rgb(0,0,0));
    text(20, 18, shadow_speed_names[shadow_speed_index], 2, rgb(255,220,50));
}

static void draw_flicker(int w, int h)
{
    const int period = flicker_periods[flicker_period_index];
    const int bright = ((pattern_frame / (unsigned int)period) & 1u) ? 176 : 80;
    rect(0, 0, w / 2, h, rgb(128,128,128));
    rect(w / 2, 0, w, h, rgb(bright,bright,bright));
    outline(8, 8, w / 2 - 8, h - 8, rgb(255,255,255));
    outline(w / 2 + 8, 8, w - 8, h - 8, rgb(255,255,255));
    rect(12, 12, 218, 36, rgb(0,0,0));
    text(20, 18, flicker_period_names[flicker_period_index], 2, rgb(255,220,50));
}

static void draw_frame_timer(int w, int h)
{
    const unsigned int refresh = (unsigned int)current_video_mode()->refresh_hz;
    const unsigned int frame_in_second = pattern_frame % refresh;
    char frame_text[12] = "FRAME 00000";
    char second_text[12] = "SECOND 0000";
    char tick_text[8] = "TICK 00";
    char rate_text[] = "NOMINAL 00 HZ";
    char missed_text[] = "MISSED 00000";
    int i;
    format_number(frame_text + 6, pattern_frame % 100000u, 5);
    format_number(second_text + 7, (pattern_frame / refresh) % 10000u, 4);
    format_number(tick_text + 5, frame_in_second, 2);
    format_number(rate_text + 8, refresh, 2);
    memcpy(rate_text + 10, " HZ", 4);
    format_number(missed_text + 7, timer_missed % 100000u, 5);
    rect(0, 0, w, h, rgb(8,8,8));
    text(32, 20, rate_text, 2, rgb(255,220,50));
    text(32, 280, vsync_handler_id >= 0 ? missed_text : "VSYNC COUNTER UNAVAILABLE", 2, rgb(255,220,50));
    if (timer_camera) {
        for (i = 0; i < 16; ++i) {
            const int x = 48 + (i % 8) * 68;
            const int y = 62 + (i / 8) * 90;
            rect(x, y, x + 58, y + 74,
                 (pattern_frame & (1u << (15 - i))) ? rgb(255,255,255) : rgb(0,0,0));
            outline(x, y, x + 58, y + 74, rgb(100,100,100));
        }
        text(32, 316, frame_text, 3, rgb(255,255,255));
        text(32, 350, "16 BIT COUNTER  MSB TOP LEFT", 2, rgb(180,180,180));
        return;
    }
    for (i = 0; i < 10; ++i) {
        const int x = 45 + i * 55;
        char digit[2] = {(char)('0' + i), 0};
        u64 color = (i == (int)(pattern_frame % 10u)) ? rgb(255,220,50) : rgb(55,55,55);
        rect(x, 62, x + 44, 116, color);
        outline(x, 62, x + 44, 116, rgb(180,180,180));
        text(x + 13, 79, digit, 2, rgb(255,255,255));
    }
    text(170, 158, frame_text, 3, rgb(255,255,255));
    text(170, 202, second_text, 3, rgb(190,190,190));
    text(242, 246, tick_text, 2, rgb(255,220,50));
    rect((pattern_frame * 4u) % (unsigned int)w, h - 138,
         (pattern_frame * 4u) % (unsigned int)w + 6, h - 82, rgb(255,80,80));
    rect(w - 80, 18, w - 18, 80,
         (frame_in_second == 0) ? rgb(255,255,255) : rgb(25,25,25));
}

static void draw_audio_test(int w, int h)
{
    char frequency[] = "0000 HZ";
    char digits[5];
    format_number(digits, (unsigned int)audio_frequencies[audio_frequency_index], 4);
    memcpy(frequency, digits, 4);
    rect(0, 0, w, h, rgb(12,12,12));
    text(40, 54, audio_channels[audio_channel], 3, rgb(255,255,255));
    text(40, 102, frequency, 3, rgb(255,220,50));
    rect(64, 170, 290, 264, audio_enabled && audio_channel != AUDIO_RIGHT ? rgb(35,120,70) : rgb(35,35,35));
    rect(350, 170, 576, 264, audio_enabled && audio_channel != AUDIO_LEFT ? rgb(35,120,70) : rgb(35,35,35));
    text(136, 204, "LEFT", 3, rgb(255,255,255));
    text(422, 204, "RIGHT", 3, rgb(255,255,255));
    text(40, 316, audio_status < 0 ? audio_test_error() :
         audio_enabled ? "TONE ON  START STOP" : "TONE OFF  START PLAY", 2, rgb(255,220,50));
}

static void draw_av_sync(int w, int h)
{
    const unsigned int refresh = current_video_mode()->refresh_hz;
    const unsigned int cycle = pattern_frame / refresh;
    const int flash = audio_enabled && (pattern_frame % refresh < 3 || cycle != av_last_cycle);
    rect(0, 0, w, h, rgb(12,12,12));
    rect(100, 74, w - 100, 300, flash ? rgb(255,255,255) : rgb(30,30,30));
    if (audio_enabled && cycle != av_last_cycle && !menu_open && !mode_confirm_frames) {
        av_pulse_pending = 1;
        av_last_cycle = cycle;
    }
    text(40, 330, audio_status < 0 ? audio_test_error() :
         audio_enabled ? "PULSE EACH SECOND" : "START TO RUN A/V SYNC", 2, rgb(255,220,50));
}

static void draw_pause_badge(int w)
{
    rect(w / 2 - 72, 42, w / 2 + 72, 78, rgb(0,0,0));
    outline(w / 2 - 72, 42, w / 2 + 72, 78, rgb(255,220,50));
    text(w / 2 - 48, 52, "PAUSED", 2, rgb(255,220,50));
}

enum { GEOMETRY, COLOR, SHARPNESS, MOTION, UTILITY, CATEGORY_COUNT };
static const char *const categories[] = {"GEOMETRY", "COLOR", "SHARPNESS", "MOTION", "UTILITY"};

typedef struct {
    const char *name;
    const char *description;
    int category;
    void (*draw)(int, int);
    int pixel_coordinates;
    int animated;
} Pattern;

static void draw_current_field(int w, int h)
{
    draw_full_field(w, h, pattern - FIRST_FULL_FIELD);
}

static const Pattern patterns[PATTERN_COUNT] = {
    [PATTERN_GEOMETRY] = {"GEOMETRY", "CHECK SIZE AND SHAPE WITH THE GRID", GEOMETRY, draw_grid, 0, 0},
    [PATTERN_OVERSCAN] = {"OVERSCAN", "CHECK WHICH EDGE MARKERS ARE VISIBLE", GEOMETRY, draw_overscan, 0, 0},
    [PATTERN_PLUGE] = {"PLUGE / IRE", "COMPARE SHADOWS OR GRAY FIELD LEVELS", COLOR, draw_pluge, 0, 0},
    [PATTERN_COLOR_BARS] = {"COLOR BARS", "COMPARE COLOR AND CHANNEL SEPARATION", COLOR, draw_color_bars, 0, 0},
    [PATTERN_CHECKER] = {"CHECKERBOARD", "LOOK FOR SOFTENING AND LOST DETAIL", SHARPNESS, draw_checker, 1, 0},
    [PATTERN_CONVERGENCE] = {"CONVERGENCE", "LOOK FOR COLOR FRINGES ON THE GRID", GEOMETRY, draw_convergence, 0, 0},
    [PATTERN_SHARPNESS] = {"SHARPNESS", "LOOK FOR HALOS AROUND THIN LINES", SHARPNESS, draw_sharpness, 1, 0},
    [PATTERN_COLOR_BLEED] = {"COLOR BLEED", "LOOK FOR COLOR SMEARING INTO EDGES", COLOR, draw_color_bleed, 0, 0},
    [PATTERN_WHITE] = {"FULL WHITE", "CHECK WHITE UNIFORMITY BRIEFLY", COLOR, draw_current_field, 0, 0},
    [PATTERN_GRAY] = {"FULL GRAY", "CHECK GRAY UNIFORMITY AND TINT", COLOR, draw_current_field, 0, 0},
    [PATTERN_RED] = {"FULL RED", "CHECK RED PURITY AND UNIFORMITY", COLOR, draw_current_field, 0, 0},
    [PATTERN_GREEN] = {"FULL GREEN", "CHECK GREEN PURITY AND UNIFORMITY", COLOR, draw_current_field, 0, 0},
    [PATTERN_BLUE] = {"FULL BLUE", "CHECK BLUE PURITY AND UNIFORMITY", COLOR, draw_current_field, 0, 0},
    [PATTERN_SCROLL_GRID] = {"SCROLL GRID", "CHECK SCROLLING FOR JUDDER OR SMEAR", MOTION, draw_scroll_grid, 0, 1},
    [PATTERN_DROP_SHADOW] = {"DROP SHADOW", "CHECK THE ALTERNATING SHADOW", MOTION, draw_drop_shadow, 0, 1},
    [PATTERN_FLICKER] = {"FLICKER", "COMPARE STATIC AND FLASHING FIELDS", MOTION, draw_flicker, 0, 1},
    [PATTERN_FRAME_TIMER] = {"FRAME TIMER", "RECORD THE COUNTERS WITH A CAMERA", UTILITY, draw_frame_timer, 0, 1},
    [PATTERN_AUDIO_TEST] = {"AUDIO TEST", "CHECK CHANNELS PHASE AND TONE", UTILITY, draw_audio_test, 0, 0},
    [PATTERN_AV_SYNC] = {"A/V SYNC", "RECORD FLASH AND SOUND TOGETHER", UTILITY, draw_av_sync, 0, 0}
};

static void draw_pattern_menu(int ui_scale)
{
    int i;
    const int x1 = 32;
    const int x2 = 608;
    int y = 116;
    const int category = patterns[menu_selection].category;
    rect(x1, 28, x2, 452, rgb(0,0,0));
    outline(x1, 28, x2, 452, rgb(255,220,50));
    text(174, 42, "PS2 CRT SUITE V" APP_VERSION, ui_scale, rgb(255,220,50));
    text(54, 80, categories[category], ui_scale, rgb(255,220,50));
    for (i = 0; i < PATTERN_COUNT; ++i) {
        if (patterns[i].category != category)
            continue;
        if (i == menu_selection) {
            rect(44, y - 4, 596, y + 16, rgb(55,45,0));
            outline(44, y - 4, 596, y + 16, rgb(150,125,20));
        }
        text(54, y, patterns[i].name, ui_scale,
             (i == menu_selection) ? rgb(255,255,255) : rgb(150,150,150));
        y += 30;
    }
    text(54, 374, patterns[menu_selection].description, ui_scale, rgb(190,190,190));
    text(96, 402, "UP/DOWN SELECT  LEFT/RIGHT CATEGORY", ui_scale, rgb(190,190,190));
    text(152, 430, "CROSS OPEN  CIRCLE BACK", ui_scale, rgb(150,150,150));
}

static void draw_flicker_warning(void)
{
    const u64 white = rgb(255,255,255);
    rect(44, 142, 596, 338, rgb(0,0,0));
    outline(44, 142, 596, 338, rgb(255,220,50));
    text(70, 166, "FLICKER WARNING", 2, rgb(255,220,50));
    text(70, 204, "THIS TEST FLASHES REPEATEDLY.", 2, white);
    text(70, 232, "STOP IF YOU FEEL UNWELL.", 2, white);
    text(70, 292, "CROSS CONTINUE  CIRCLE BACK", 2, white);
}

static void draw_frame(void)
{
    const int w = LOGICAL_WIDTH;
    const int h = LOGICAL_HEIGHT;
    const int ui_scale = (current_video_mode()->interlace == GS_NONINTERLACED) ? 2 : 1;
    gsKit_clear(gs, rgb(0,0,0));
    const Pattern *test = &patterns[pattern];
    test->draw(test->pixel_coordinates ? gs->Width : w,
               test->pixel_coordinates ? gs->Height : h);
    if (animation_paused && test->animated)
        draw_pause_badge(w);
    if (show_help) {
        rect(8, h - 78, w - 8, h - 8, rgb(0,0,0));
        outline(8, h - 78, w - 8, h - 8, rgb(90,90,90));
        text(16, h - 71, test->name, ui_scale, rgb(255,255,255));
        text(w - 126, h - 71, current_video_mode()->name, ui_scale, rgb(255,220,50));
        text(16, h - 53, "LEFT/RIGHT PATTERN  SQUARE MENU", ui_scale, rgb(180,180,180));
        if (pattern == PATTERN_PLUGE && ire_index) {
            char hint[] = "IRE 000 NOMINAL  L1/R1  CIRCLE RESET";
            char digits[4];
            format_number(digits, (unsigned int)ire_levels[ire_index], 3);
            memcpy(hint + 4, digits, 3);
            text(16, h - 35, hint, ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_PLUGE) {
            text(16, h - 35, pluge_wide ?
                 "RGB 0/4/32  UP/DOWN  L1/R1 IRE  CIRCLE RESET" :
                 "RGB 0/8/24  UP/DOWN  L1/R1 IRE  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_CHECKER) {
            char hint[] = "CELL 00 PX  UP/DOWN  CIRCLE RESET";
            char digits[3];
            format_number(digits, 1u << checker_index, 2);
            memcpy(hint + 5, digits, 2);
            text(16, h - 35, hint, ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_COLOR_BARS) {
            char hint[] = "EBU   L1/R1  75%  UP/DOWN  CIRCLE RESET";
            if (color_bars_smpte)
                memcpy(hint, "SMPTE", 5);
            if (color_bars_full_amplitude)
                memcpy(hint + 13, "100%", 4);
            text(16, h - 35, hint, ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_CONVERGENCE) {
            char hint[] = "STEP 00  UP/DOWN ADJUST  CIRCLE RESET";
            char digits[3];
            format_number(digits, (unsigned int)convergence_spacing, 2);
            hint[5] = digits[0];
            hint[6] = digits[1];
            text(16, h - 35, hint, ui_scale, rgb(180,180,180));
        } else if (is_full_field(pattern)) {
            char hint[] = "LEVEL 000  UP/DOWN ADJUST  CIRCLE RESET";
            char digits[4];
            format_number(digits, (unsigned int)field_levels[pattern - FIRST_FULL_FIELD], 3);
            hint[6] = digits[0];
            hint[7] = digits[1];
            hint[8] = digits[2];
            text(16, h - 35, hint, ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_SCROLL_GRID) {
            text(16, h - 35, scroll_vertical ?
                 "VERT L1/R1  UP/DOWN  START PAUSE  CIRCLE RESET" :
                 "HORIZ L1/R1 UP/DOWN  START PAUSE  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_DROP_SHADOW) {
            text(16, h - 35, shadow_flat_background ?
                 "FLAT L1/R1  UP/DOWN  START PAUSE  CIRCLE RESET" :
                 "GRID L1/R1  UP/DOWN  START PAUSE  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_FLICKER) {
            text(16, h - 35, "UP/DOWN PERIOD  START PAUSE  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_FRAME_TIMER) {
            text(16, h - 35, "L1/R1 VIEW  START PAUSE  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_AUDIO_TEST) {
            text(16, h - 35, "UP/DOWN HZ  L1/R1 CHANNEL  START ON/OFF", ui_scale, rgb(180,180,180));
        } else if (pattern == PATTERN_AV_SYNC) {
            text(16, h - 35, "START ON/OFF  CIRCLE RESET", ui_scale, rgb(180,180,180));
        } else {
            text(16, h - 35, test->description, ui_scale, rgb(180,180,180));
        }
        text(16, h - 19, "TRIANGLE MODE  SELECT HELP  START+SELECT EXIT", ui_scale, rgb(180,180,180));
    }
    if (menu_open)
        draw_pattern_menu(ui_scale);
    if (flicker_warning)
        draw_flicker_warning();
    if (mode_confirm_frames > 0) {
        int seconds = (mode_confirm_frames + current_video_mode()->refresh_hz - 1) /
                      current_video_mode()->refresh_hz;
        char count[3];
        if (seconds >= 10) {
            count[0] = '1'; count[1] = '0'; count[2] = 0;
        } else {
            count[0] = (char)('0' + seconds); count[1] = 0; count[2] = 0;
        }
        rect(128, 176, 512, 304, rgb(0,0,0));
        outline(128, 176, 512, 304, rgb(255,220,50));
        text(190, 194, current_video_mode()->name, 2, rgb(255,220,50));
        text(170, 224, "CROSS KEEP  CIRCLE BACK", 2, rgb(255,255,255));
        text(244, 258, "AUTO BACK", 2, rgb(180,180,180));
        text(364, 258, count, 2, rgb(255,80,80));
    }
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
    if (av_pulse_pending) {
        av_pulse_pending = 0;
        if (audio_test_pulse() < 0) {
            stop_test_audio();
            audio_status = -1;
        }
    }
}

static void init_video(void)
{
    const VideoMode *mode = current_video_mode();
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gs = gsKit_init_global();
    gs->Mode = mode->mode;
    gs->Width = mode->width;
    gs->Height = mode->height;
    gs->Interlace = mode->interlace;
    gs->Field = mode->field;
    gs->PSM = GS_PSM_CT24;
    gs->PSMZ = GS_PSMZ_16S;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    gs->PrimAlphaEnable = GS_SETTING_OFF;
    gsKit_init_screen(gs);
    checker_texture = (GSTEXTURE){
        .Width = CHECKER_TILE_SIZE, .Height = CHECKER_TILE_SIZE,
        .PSM = GS_PSM_CT32, .Mem = checker_pixels, .Filter = GS_FILTER_NEAREST
    };
    checker_texture.Vram = gsKit_vram_alloc(gs,
        gsKit_texture_size(CHECKER_TILE_SIZE, CHECKER_TILE_SIZE, GS_PSM_CT32),
        GSKIT_ALLOC_USERBUFFER);
    gsKit_setup_tbw(&checker_texture);
    checker_uploaded_size = 0;
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_test(gs, GS_ZTEST_OFF);
}

static void apply_video_mode(int index)
{
    stop_test_audio();
    gsKit_deinit_global(gs);
    video_mode_index = index;
    init_video();
    last_vsync = vsync_count;
    if (pattern == PATTERN_FRAME_TIMER) {
        pattern_frame = 0;
        timer_missed = 0;
    }
}

static void preview_next_video_mode(void)
{
    if (mode_confirm_frames <= 0)
        previous_video_mode = video_mode_index;
    apply_video_mode((video_mode_index + 1) % VIDEO_MODE_COUNT);
    mode_confirm_frames = current_video_mode()->refresh_hz * MODE_CONFIRM_SECONDS;
}

static void cancel_video_preview(void)
{
    mode_confirm_frames = 0;
    apply_video_mode(previous_video_mode);
}

static void select_pattern(int index)
{
    const int next = (index + PATTERN_COUNT) % PATTERN_COUNT;
    if (next == PATTERN_FLICKER && !flicker_acknowledged) {
        flicker_warning = 1;
        return;
    }
    pattern = next;
    stop_test_audio();
    pattern_frame = 0;
    timer_missed = 0;
    last_vsync = vsync_count;
    animation_paused = 0;
}

static void move_menu_selection(int direction)
{
    const int category = patterns[menu_selection].category;
    do {
        menu_selection = (menu_selection + direction + PATTERN_COUNT) % PATTERN_COUNT;
    } while (patterns[menu_selection].category != category);
}

static void switch_menu_category(int direction)
{
    const int category = (patterns[menu_selection].category + direction + CATEGORY_COUNT) % CATEGORY_COUNT;
    int i;
    for (i = 0; i < PATTERN_COUNT; ++i)
        if (patterns[i].category == category) {
            menu_selection = i;
            return;
        }
}

static void adjust_pattern(int direction)
{
    if (pattern == PATTERN_PLUGE) {
        if (!ire_index)
            pluge_wide = direction > 0;
    } else if (pattern == PATTERN_CHECKER) {
        checker_index = (checker_index + direction + 6) % 6;
    } else if (pattern == PATTERN_COLOR_BARS) {
        color_bars_full_amplitude = direction > 0;
    } else if (pattern == PATTERN_CONVERGENCE) {
        int spacing = convergence_spacing + direction * CONVERGENCE_SPACING_STEP;
        if (spacing >= CONVERGENCE_MIN_SPACING && spacing <= CONVERGENCE_MAX_SPACING)
            convergence_spacing = spacing;
    } else if (is_full_field(pattern)) {
        const int index = pattern - FIRST_FULL_FIELD;
        int level = field_levels[index] + direction * 16;
        if (level < 0) level = 0;
        if (level > 255) level = 255;
        field_levels[index] = level;
    } else if (pattern == PATTERN_SCROLL_GRID) {
        scroll_speed_index = (scroll_speed_index + direction + 6) % 6;
        pattern_frame = 0;
    } else if (pattern == PATTERN_DROP_SHADOW) {
        shadow_speed_index = (shadow_speed_index + direction + 3) % 3;
        pattern_frame = 0;
    } else if (pattern == PATTERN_FLICKER) {
        flicker_period_index = (flicker_period_index + direction + 4) % 4;
        pattern_frame = 0;
    } else if (pattern == PATTERN_AUDIO_TEST) {
        audio_frequency_index = (audio_frequency_index + direction + 4) % 4;
    }
}

static void reset_pattern_setting(void)
{
    if (pattern == PATTERN_PLUGE) {
        pluge_wide = 0;
        ire_index = 0;
    } else if (pattern == PATTERN_CHECKER)
        checker_index = DEFAULT_CHECKER_INDEX;
    else if (pattern == PATTERN_COLOR_BARS) {
        color_bars_full_amplitude = 0;
        color_bars_smpte = 0;
    } else if (pattern == PATTERN_CONVERGENCE)
        convergence_spacing = CONVERGENCE_DEFAULT_SPACING;
    else if (is_full_field(pattern))
        field_levels[pattern - FIRST_FULL_FIELD] = field_default_levels[pattern - FIRST_FULL_FIELD];
    else if (pattern == PATTERN_SCROLL_GRID) {
        scroll_speed_index = DEFAULT_SCROLL_SPEED_INDEX;
        scroll_vertical = 0;
        pattern_frame = 0;
    } else if (pattern == PATTERN_DROP_SHADOW) {
        shadow_speed_index = 1;
        shadow_flat_background = 0;
        pattern_frame = 0;
    } else if (pattern == PATTERN_FLICKER) {
        flicker_period_index = 0;
        pattern_frame = 0;
    } else if (pattern == PATTERN_FRAME_TIMER) {
        pattern_frame = 0;
        timer_missed = 0;
        timer_camera = 0;
        last_vsync = vsync_count;
    } else if (audio_pattern()) {
        stop_test_audio();
        audio_channel = AUDIO_MONO;
        audio_frequency_index = 1;
        pattern_frame = 0;
    }
}

static unsigned int read_buttons(void)
{
    struct padButtonStatus status;
    int state = padGetState(0, 0);
    if ((state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) && padRead(0, 0, &status))
        return 0xffffu ^ status.btns;
    return 0;
}

static void init_pad(void)
{
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, pad_buffer);
}

static void draw_exit_status(const char *stage)
{
    gsKit_clear(gs, rgb(0,0,0));
    text(64, 180, "RETURNING TO PS2 BROWSER", 2, rgb(255,255,255));
    text(64, 224, stage, 2, rgb(255,220,50));
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
}

static void exit_app(void)
{
    draw_exit_status("STOPPING AUDIO");
    audio_enabled = 0;
    av_pulse_pending = 0;
    audio_test_quit();
    draw_exit_status("REMOVING VSYNC HANDLER");
    if (vsync_handler_id >= 0) {
        DisableIntc(INTC_VBLANK_S);
        RemoveIntcHandler(INTC_VBLANK_S, vsync_handler_id);
        vsync_handler_id = -1;
    }
    draw_exit_status("CLOSING CONTROLLER");
    padPortClose(0, 0);
    padEnd();
    draw_exit_status("RETURNING TO SYSTEM");
    gsKit_deinit_global(gs);
    /* Exit terminates the PS2SDK libraries before invoking the kernel exit. */
    Exit(0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    video_mode_index = (gsKit_detect_signal() == GS_MODE_PAL) ? 0 : 2;
    previous_video_mode = video_mode_index;
    init_pad();
    init_video();
    vsync_handler_id = AddIntcHandler(INTC_VBLANK_S, on_vblank, 0);
    if (vsync_handler_id >= 0)
        EnableIntc(INTC_VBLANK_S);
    last_vsync = vsync_count;
    for (;;) {
        unsigned int now = read_buttons();
        unsigned int pressed = now & ~old_buttons;
        if ((now & (PAD_START | PAD_SELECT)) == (PAD_START | PAD_SELECT))
            exit_app();
        if (mode_confirm_frames > 0) {
            if (pressed & PAD_CROSS)
                mode_confirm_frames = 0;
            else if (pressed & PAD_CIRCLE)
                cancel_video_preview();
            else if (pressed & PAD_TRIANGLE)
                preview_next_video_mode();
        } else if (flicker_warning) {
            if (pressed & (PAD_CIRCLE | PAD_SQUARE)) {
                flicker_warning = 0;
            } else if (pressed & PAD_CROSS) {
                flicker_warning = 0;
                flicker_acknowledged = 1;
                select_pattern(PATTERN_FLICKER);
                menu_open = 0;
            }
        } else if (menu_open) {
            if (pressed & PAD_UP)
                move_menu_selection(-1);
            if (pressed & PAD_DOWN)
                move_menu_selection(1);
            if (pressed & PAD_LEFT)
                switch_menu_category(-1);
            else if (pressed & PAD_RIGHT)
                switch_menu_category(1);
            if (pressed & PAD_CROSS) {
                select_pattern(menu_selection);
                if (!flicker_warning)
                    menu_open = 0;
            } else if (pressed & (PAD_CIRCLE | PAD_SQUARE)) {
                menu_open = 0;
            }
        } else {
            if (pressed & PAD_LEFT) select_pattern(pattern - 1);
            else if (pressed & (PAD_RIGHT | PAD_CROSS)) select_pattern(pattern + 1);
            if (flicker_warning) {
                old_buttons = now;
                draw_frame();
                continue;
            }
            if (pressed & PAD_UP) adjust_pattern(1);
            if (pressed & PAD_DOWN) adjust_pattern(-1);
            if (pattern == PATTERN_PLUGE && (pressed & (PAD_L1 | PAD_R1))) {
                const int count = sizeof(ire_levels) / sizeof(ire_levels[0]);
                const int direction = (pressed & PAD_R1) ? 1 : -1;
                ire_index = (ire_index + direction + count) % count;
            }
            if (pattern == PATTERN_SCROLL_GRID && (pressed & (PAD_L1 | PAD_R1))) {
                scroll_vertical = (pressed & PAD_R1) != 0;
                pattern_frame = 0;
            }
            if (pattern == PATTERN_DROP_SHADOW && (pressed & (PAD_L1 | PAD_R1)))
                shadow_flat_background = (pressed & PAD_R1) != 0;
            if (pattern == PATTERN_COLOR_BARS && (pressed & (PAD_L1 | PAD_R1)))
                color_bars_smpte = (pressed & PAD_R1) != 0;
            if (pattern == PATTERN_FRAME_TIMER && (pressed & (PAD_L1 | PAD_R1)))
                timer_camera = (pressed & PAD_R1) != 0;
            if (pattern == PATTERN_AUDIO_TEST && (pressed & (PAD_L1 | PAD_R1)))
                audio_channel = (audio_channel + ((pressed & PAD_R1) ? 1 : -1) + AUDIO_CHANNEL_COUNT) % AUDIO_CHANNEL_COUNT;
            if (pressed & PAD_CIRCLE) reset_pattern_setting();
            if ((pressed & PAD_START) && patterns[pattern].animated)
                animation_paused = !animation_paused;
            if ((pressed & PAD_START) && audio_pattern())
                toggle_test_audio();
            if (pressed & PAD_TRIANGLE) preview_next_video_mode();
            if (pressed & PAD_SQUARE) {
                stop_test_audio();
                menu_selection = pattern;
                menu_open = 1;
            }
            if (pressed & PAD_SELECT) show_help = !show_help;
        }
        old_buttons = now;
        if (pattern == PATTERN_AUDIO_TEST && audio_enabled &&
            audio_test_tone(audio_channel, audio_frequencies[audio_frequency_index]) < 0) {
            stop_test_audio();
            audio_status = -1;
        }
        draw_frame();
        if (pattern == PATTERN_AV_SYNC && audio_enabled &&
            audio_test_pulse_update() < 0) {
            stop_test_audio();
            audio_status = -1;
        }
        const unsigned int current_vsync = vsync_count;
        const unsigned int elapsed = current_vsync - last_vsync;
        last_vsync = current_vsync;
        if (mode_confirm_frames > 0 && --mode_confirm_frames == 0)
            apply_video_mode(previous_video_mode);
        if (!animation_paused && !menu_open && !flicker_warning && mode_confirm_frames <= 0) {
            if (pattern == PATTERN_FRAME_TIMER || pattern == PATTERN_AV_SYNC) {
                const unsigned int ticks = vsync_handler_id >= 0 ? elapsed : 1;
                pattern_frame += ticks;
                if (pattern == PATTERN_FRAME_TIMER && ticks > 1)
                    timer_missed += ticks - 1;
            } else {
                ++pattern_frame;
            }
        }
    }
    return 0;
}
