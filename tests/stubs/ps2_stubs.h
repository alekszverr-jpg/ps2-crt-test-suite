#ifndef CRT_TEST_PS2_STUBS_H
#define CRT_TEST_PS2_STUBS_H
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

typedef uint64_t u64;
typedef uint32_t u32;
typedef struct {
    int Mode, Width, Height, Interlace, Field, PSM, PSMZ;
    int ZBuffering, DoubleBuffering, PrimAlphaEnable;
} GSGLOBAL;
typedef struct { int Width, Height, PSM; void *Mem; int Filter, Vram; } GSTEXTURE;

#define GS_MODE_PAL 1
#define GS_MODE_NTSC 2
#define GS_INTERLACED 1
#define GS_NONINTERLACED 0
#define GS_FIELD 1
#define GS_FRAME 0
#define GS_PSM_CT24 1
#define GS_PSM_CT32 0
#define GS_PSMZ_16S 0
#define GS_SETTING_OFF 0
#define GS_SETTING_ON 1
#define GS_FILTER_NEAREST 0
#define GSKIT_ALLOC_USERBUFFER 0
#define GSKIT_ALLOC_ERROR -1
#define GS_ONESHOT 0
#define GS_ZTEST_OFF 0
#define D_CTRL_RELE_OFF 0
#define D_CTRL_MFD_OFF 0
#define D_CTRL_STS_UNSPEC 0
#define D_CTRL_STD_OFF 0
#define D_CTRL_RCYC_8 0
#define DMA_CHANNEL_GIF 2
#define INTC_VBLANK_S 2
#define GS_SETREG_RGBAQ(r,g,b,a,q) ((u64)(r) | ((u64)(g)<<8) | ((u64)(b)<<16))

/* Same input bit assignments as PS2SDK's libpad. */
#define PAD_LEFT 0x0080
#define PAD_DOWN 0x0040
#define PAD_RIGHT 0x0020
#define PAD_UP 0x0010
#define PAD_START 0x0008
#define PAD_SELECT 0x0001
#define PAD_SQUARE 0x8000
#define PAD_CROSS 0x4000
#define PAD_CIRCLE 0x2000
#define PAD_TRIANGLE 0x1000
#define PAD_R1 0x0800
#define PAD_L1 0x0400
#define PAD_STATE_STABLE 0x06
#define PAD_STATE_FINDCTP1 0x02
struct padButtonStatus { unsigned short btns; };

static unsigned char framebuffer[640 * 512 * 3];
static void put_pixel(GSGLOBAL *gs, int x, int y, u64 color)
{
    if (x < 0 || y < 0 || x >= gs->Width || y >= gs->Height) return;
    unsigned char *p = framebuffer + (y * gs->Width + x) * 3;
    p[0] = color; p[1] = color >> 8; p[2] = color >> 16;
}

static void gsKit_prim_sprite(GSGLOBAL *gs, float x1, float y1, float x2, float y2, int z, u64 color)
{
    (void)z;
    int ax = (int)lroundf(x1), ay = (int)lroundf(y1);
    int bx = (int)lroundf(x2), by = (int)lroundf(y2);
    if (ax < 0) ax = 0;
    if (ay < 0) ay = 0;
    if (bx > gs->Width) bx = gs->Width;
    if (by > gs->Height) by = gs->Height;
    for (int y = ay; y < by; ++y)
        for (int x = ax; x < bx; ++x)
            put_pixel(gs, x, y, color);
}
static void gsKit_prim_line(GSGLOBAL *gs, float x1, float y1, float x2, float y2, int z, u64 color)
{
    (void)z;
    int x = lroundf(x1), y = lroundf(y1), ex = lroundf(x2), ey = lroundf(y2);
    int dx = abs(ex-x), sx = x < ex ? 1 : -1;
    int dy = -abs(ey-y), sy = y < ey ? 1 : -1, err = dx+dy;
    for (;;) {
        put_pixel(gs, x, y, color);
        if (x == ex && y == ey) break;
        int e2 = 2*err;
        if (e2 >= dy) {err+=dy; x+=sx;}
        if (e2 <= dx) {err+=dx; y+=sy;}
    }
}
static void gsKit_prim_sprite_texture(GSGLOBAL *gs, GSTEXTURE *t, float x1, float y1,
     float u1, float v1, float x2, float y2, float u2, float v2, int z, u64 color)
{
    (void)z; (void)color;
    const u32 *tex = t->Mem;
    for (int y = lroundf(y1); y < lroundf(y2); ++y)
        for (int x = lroundf(x1); x < lroundf(x2); ++x) {
            int tx = (int)(u1 + (x-x1)*(u2-u1)/(x2-x1));
            int ty = (int)(v1 + (y-y1)*(v2-v1)/(y2-y1));
            if (tx>=0 && ty>=0 && tx<t->Width && ty<t->Height)
                put_pixel(gs,x,y,tex[ty*t->Width+tx]);
        }
}
static void gsKit_clear(GSGLOBAL *gs, u64 color) {
    gsKit_prim_sprite(gs,0,0,gs->Width,gs->Height,0,color);
}
static void gsKit_queue_exec(GSGLOBAL *gs) {(void)gs;}
static void gsKit_sync_flip(GSGLOBAL *gs) {(void)gs;}
static GSGLOBAL *gsKit_init_global(void) {return calloc(1,sizeof(GSGLOBAL));}
static void gsKit_deinit_global(GSGLOBAL *gs) {free(gs);}
static int gsKit_detect_signal(void) {return GS_MODE_NTSC;}
static void gsKit_init_screen(GSGLOBAL *gs) {(void)gs;}
static int gsKit_texture_size(int w,int h,int p) {(void)p;return w*h*4;}
static int gsKit_vram_alloc(GSGLOBAL *gs,int size,int kind) {(void)gs;(void)size;(void)kind;return 0;}
static void gsKit_setup_tbw(GSTEXTURE *t) {(void)t;}
static void gsKit_texture_upload(GSGLOBAL *gs,GSTEXTURE *t) {(void)gs;(void)t;}
static void gsKit_mode_switch(GSGLOBAL *gs,int mode) {(void)gs;(void)mode;}
static void gsKit_set_test(GSGLOBAL *gs,int mode) {(void)gs;(void)mode;}
static void dmaKit_init(int a,int b,int c,int d,int e,int f) {(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;}
static void dmaKit_chan_init(int channel) {(void)channel;}
static void ExitHandler(void) {}
static int AddIntcHandler(int a,int (*cb)(int),int c) {(void)a;(void)cb;(void)c;return 1;}
static void EnableIntc(int n) {(void)n;}
static void DisableIntc(int n) {(void)n;}
static void RemoveIntcHandler(int a,int b) {(void)a;(void)b;}
static void Exit(int status) {exit(status);}
static void SifInitRpc(int n) {(void)n;}
static int SifLoadModule(const char *n,int a,const char *b) {(void)n;(void)a;(void)b;return 0;}
static int padGetState(int a,int b) {(void)a;(void)b;return PAD_STATE_STABLE;}
static int padRead(int a,int b,struct padButtonStatus *s) {(void)a;(void)b;s->btns=0xffff;return 1;}
static void padInit(int n) {(void)n;}
static void padPortOpen(int a,int b,void *buffer) {(void)a;(void)b;(void)buffer;}
static void padPortClose(int a,int b) {(void)a;(void)b;}
static void padEnd(void) {}
#endif
