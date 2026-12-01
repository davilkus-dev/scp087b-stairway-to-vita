/* Minimal standalone framebuffer text helper, not the upstream ANSI terminal. */
#include <debugScreen.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "font_bitmap.h"

#define WIDTH 960
#define HEIGHT 544
#define PITCH 960
#define SCALE 2
static uint32_t *pixels;
static SceUID block = -1;
static unsigned x, y;

int psvDebugScreenInit(void) {
    if (pixels) return 0;
    block = sceKernelAllocMemBlock("debug_fb", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 2 * 1024 * 1024, NULL);
    if (block < 0) return block;
    void *base = NULL;
    int rc = sceKernelGetMemBlockBase(block, &base);
    if (rc < 0 || !base) { sceKernelFreeMemBlock(block); block = -1; return rc < 0 ? rc : -1; }
    pixels = (uint32_t *)base;
    for (unsigned i = 0; i < PITCH * HEIGHT; ++i) pixels[i] = 0xff000000u;
    SceDisplayFrameBuf fb = {0};
    fb.size = sizeof(fb); fb.base = pixels; fb.pitch = PITCH;
    fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8; fb.width = WIDTH; fb.height = HEIGHT;
    rc = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    if (rc < 0) { pixels = NULL; sceKernelFreeMemBlock(block); block = -1; return rc; }
    return 0;
}
static void glyph(unsigned char c) {
    if (c == '\r') { x = 0; return; }
    if (c == '\n' || x + 8*SCALE > WIDTH) { x = 0; y += 12*SCALE; if(c == '\n') return; }
    if (y + 12*SCALE > HEIGHT) {
        for (unsigned i = 0; i < PITCH * HEIGHT; ++i) pixels[i] = 0xff000000u;
        y = 0;
    }
    if (c < 32 || c > 126) c = '?';
    for (unsigned row = 0; row < 12; ++row)
        for (unsigned col = 0; col < 8; ++col)
            if (font_bitmap[c-32][row] & (1u << col))
                for (unsigned dy = 0; dy < SCALE; ++dy)
                    for (unsigned dx = 0; dx < SCALE; ++dx)
                        pixels[(y+row*SCALE+dy)*PITCH+x+col*SCALE+dx] = 0xffffffffu;
    x += 8*SCALE;
}
int psvDebugScreenPrintf(const char *format, ...) {
    if (!pixels) return -1;
    char text[2048];
    va_list ap; va_start(ap,format); int n = vsnprintf(text,sizeof(text),format,ap); va_end(ap);
    if (n < 0) return n;
    for (const unsigned char *p=(const unsigned char*)text; *p; ++p) glyph(*p);
    return n;
}
