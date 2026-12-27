// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_video.c
//      Purpose :   The picture, on the display
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each dot is a bit, and the lowest is the one on the left. 1 is white, or black if switch 7 is on, as it is here to
//      start with : Oberon writes with 1s. The bottom line is first.
//
//      The display is 1280 x 720. The picture is that size too, or the real one's 1024 x 768, which can be seen in three ways :
//      a dot for each dot, less 48 lines (it moves to where the pointer is) ; all of it, at 960 x 720, with greys ; or all of
//      it, a dot for each dot, if the display is 1152 x 864 instead. The board can't change that without starting again.
//
//      What was last drawn is kept, and only what isn't the same is drawn. On the board the other core does it, and the CPU
//      goes on.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "oberon_module.h"

#define MOST_WORDS          (DSP_MOST_WIDTH / 32)                                       // In a line
#define MOST_LINES          (VID_REAL_HEIGHT)
#define PART                (128)                                                   // Dots that are drawn together, as DSPRowOutput() likes it
#define PART_WORDS          (PART / 32)
#define WHOLE_WIDTH         (960)
#define TALL_WIDTH          (1152)
#define TALL_HEIGHT         (864)
#define USUAL_WIDTH         (1280)
#define USUAL_HEIGHT        (720)
#define EDGE                (8)                                                     // It moves when the pointer is this near
#define LEVELS              (257)                                                   // From black to white, with greys

static uint32_t address = VID_REAL_ADDRESS;                                         // Where it is
static int width = VID_REAL_WIDTH,height = VID_REAL_HEIGHT;
static int screen = SCREEN_FULL,shown = SHOWN_EXACT,colours = COLOURS_REAL;
static uint32_t *drawn = NULL;                                                      // What was, from the top line down
static uint32_t nibbles[16][3];                                                     // Four dots, as 12 bytes
static uint8_t levels[LEVELS][3];
static int top = 0;                                                                 // The line at the top of the display
static volatile bool isWanted = false,redraw = true,hasWorker = false;
static bool isInverse = false;

static const struct { uint32_t black,white; } inks[COLOURS] = { { 0x000000,0xFFFFFF },{ 0x20242C,0xF4F0E4 },{ 0x586E75,0xFDF6E3 },{ 0x002800,0x40FF60 } };

static void _MakeColours(void) {
    isInverse = (MCHGetSwitches() & 0x80) != 0;
    const uint32_t black = isInverse ? inks[colours].white : inks[colours].black,white = isInverse ? inks[colours].black : inks[colours].white;
    for (int n = 0;n < 16;n++) for (int i = 0;i < 12;i++) ((uint8_t *)nibbles[n])[i] = ((n >> (i / 3)) & 1 ? white : black) >> (i % 3 * 8);
    for (int l = 0;l < LEVELS;l++) for (int i = 0;i < 3;i++) {
        const int b = (black >> (i * 8)) & 0xFF,w = (white >> (i * 8)) & 0xFF;
        levels[l][i] = b + (w - b) * l / (LEVELS - 1);
    }
}

static inline const uint32_t *_Line(int y) { return (const uint32_t *)(memRAM + address + (uint32_t)(height - 1 - y) * (width / 8)); }

/**
 * @brief      What is different in a line, and keep it as it is now.
 *
 * @return     A bit for each PART.
 */
static uint32_t _Compare(int y) {
    const uint32_t *now = _Line(y);
    uint32_t *was = drawn + y * MOST_WORDS,parts = 0;
    for (int i = 0;i < width / 32;i++) {
        const uint32_t d = now[i];
        if (d != was[i]) { was[i] = d;parts |= 1u << (i / PART_WORDS); }
    }
    return parts;
}

//
//      A line, dot for dot. DSPRowOutput() likes whole PARTs of the display. If the picture's edge isn't at one, a bit more is
//      drawn each side, which is the picture or black.
//
static void _DrawExact(int y,int to,uint32_t parts,int left) {
    const uint32_t *from = drawn + y * MOST_WORDS;
    const int first = __builtin_ctz(parts),last = 31 - __builtin_clz(parts);
    const int more = left % PART / 32,start = first * PART_WORDS - more,end = (last + 1) * PART_WORDS + more;
    const int x = (left + start * 32) * DSP_BYTES_PER_PIXEL;
    uint8_t *row = DSPRowBuffer();
    uint32_t *p = (uint32_t *)(row + x);
    for (int i = start;i < end;i++) {
        if (i < 0 || i >= width / 32) { memset(p,0,32 * DSP_BYTES_PER_PIXEL);p += 8 * 3;continue; }
        uint32_t d = from[i];
        for (int n = 0;n < 8;n++,d >>= 4) { const uint32_t *four = nibbles[d & 15];*p++ = four[0];*p++ = four[1];*p++ = four[2]; }
    }
    DSPRowOutput(row,x,(end - start) * 32 * DSP_BYTES_PER_PIXEL,to,1);
}

static inline int _Dot(const uint32_t *line,int x) { return (line[x >> 5] >> (x & 31)) & 1; }

//
//      16 dots become 15, so each covers a part of two, and 15 lines are of 16 in the same way.
//
static void _DrawWhole(int to) {
    const int y = to * 16 / 15,below = 1 + to % 15,above = 16 - below;
    const uint32_t *a = drawn + y * MOST_WORDS,*b = drawn + (y + 1) * MOST_WORDS;
    uint8_t *row = DSPRowBuffer(),*p = row;
    const int left = (DSP_WIDTH - WHOLE_WIDTH) / 2;
    for (int i = 0;i < left;i++) { *p++ = 0;*p++ = 0;*p++ = 0; }
    for (int x = 0,i = 0;x < VID_REAL_WIDTH;x += 16) {
        int before = _Dot(a,x) * above + _Dot(b,x) * below;
        for (i = 0;i < 15;i++) {
            const int next = _Dot(a,x + i + 1) * above + _Dot(b,x + i + 1) * below;
            const uint8_t *c = levels[before * (15 - i) + next * (i + 1)];
            *p++ = c[0];*p++ = c[1];*p++ = c[2];
            before = next;
        }
    }
    for (int i = 0;i < left;i++) { *p++ = 0;*p++ = 0;*p++ = 0; }
    DSPRowOutput(row,0,DSP_STRIDE,to,1);
}

static inline int _Down(void) { return (height < DSP_HEIGHT) ? (DSP_HEIGHT - height) / 2 : 0; }// Black lines above it

static void _Clear(void) {
    for (int y = 0;y < DSP_HEIGHT;y++) { uint8_t *row = DSPRowBuffer();memset(row,0,DSP_STRIDE);DSPRowOutput(row,0,DSP_STRIDE,y,1); }
}

static void _DrawAll(void) {
    static uint8_t changed[MOST_LINES + 1];
    static uint32_t lastAddress = 0;
    static int lastWidth = 0,lastShown = -1;
    if (width > DSP_WIDTH) return;                                                  // (The display's size is about to change.)
    bool all = redraw;
    redraw = false;
    if (all) _MakeColours();
    const bool isWhole = height > DSP_HEIGHT && shown == SHOWN_WHOLE;
    if (address != lastAddress || width != lastWidth || isWhole != lastShown) {
        if (width != lastWidth || isWhole != lastShown) _Clear();
        lastAddress = address;lastWidth = width;lastShown = isWhole;all = true;
    }
    int x,y,wanted = 0;
    INTGetMouse(&x,&y);
    if (height > DSP_HEIGHT && !isWhole) {                                          // Where should it be ?
        wanted = top;
        if (y < wanted + EDGE) wanted = y - EDGE;
        if (y >= wanted + DSP_HEIGHT - EDGE * 2) wanted = y - DSP_HEIGHT + EDGE * 2;
        if (wanted < 0) wanted = 0;
        if (wanted > height - DSP_HEIGHT) wanted = height - DSP_HEIGHT;
    }
    if (wanted != top) { top = wanted;all = true; }
    const int left = (DSP_WIDTH - width) / 2,down = _Down(),lines = (height < DSP_HEIGHT) ? height : DSP_HEIGHT;
    const uint32_t every = (1u << (width / PART)) - 1;
    if (isWhole) {
        for (int i = 0;i < height;i++) changed[i] = _Compare(i) != 0;
        for (int i = 0;i < DSP_HEIGHT;i++) if (all || changed[i * 16 / 15] || changed[i * 16 / 15 + 1]) _DrawWhole(i);
        return;
    }
    for (int i = 0;i < lines;i++) {
        uint32_t parts = _Compare(top + i);
        if (all) parts = every;
        if (parts != 0) _DrawExact(top + i,down + i,parts,left);
    }
}

static void _Work(void) {                                                           // The other core's, for this and the disk
    if (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) { _DrawAll();__atomic_store_n(&isWanted,false,__ATOMIC_RELEASE); }
    CRDWork();
}

bool VIDInitialise(void) {
    drawn = calloc(MOST_LINES * MOST_WORDS,4);
    if (drawn == NULL) return false;
    hasWorker = COMStartWorker(_Work);
    #ifndef RUNTIME
    DSPSetWait(VIDFlush);
    #endif
    return true;
}
bool VIDHasWorker(void) { return hasWorker; }
void VIDWake(void) { COMWakeWorker(); }
bool VIDReady(void) { return !isWanted; }
void VIDFlush(void) { while (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) COMWait(1); }

void VIDFrame(void) {
    __atomic_store_n(&isWanted,true,__ATOMIC_RELEASE);
    if (hasWorker) COMWakeWorker(); else _Work();
}

void VIDRedraw(void) { redraw = true; }

void VIDSetPlace(uint32_t a,int w,int h) {
    if (a == address && w == width && h == height) return;
    VIDFlush();
    address = a;width = w;height = h;redraw = true;
    int x,y;
    INTGetMouse(&x,&y);INTPlaceMouse(x,y);                                          // It may be outside now.
}
void VIDGetSize(int *w,int *h) { *w = width;*h = height; }

int VIDGetScreen(void) { return screen; }
void VIDSetScreen(int which) { screen = which; }
int VIDGetShown(void) { return shown; }
void VIDSetShown(int which) { shown = which;redraw = true; }

static bool _IsTall(void) { return screen == SCREEN_REAL && shown == SHOWN_TALL; }
bool VIDDisplayIsRight(void) { return DSP_HEIGHT == (_IsTall() ? TALL_HEIGHT : USUAL_HEIGHT); }
bool VIDChooseDisplay(void) {
    if (VIDDisplayIsRight()) return true;
    VIDFlush();
    redraw = true;
    return _IsTall() ? DSPSetMode(TALL_WIDTH,TALL_HEIGHT) : DSPSetMode(USUAL_WIDTH,USUAL_HEIGHT);
}

int VIDGetColours(void) { return colours; }
void VIDSetColours(int which) { colours = which;redraw = true; }

void VIDToMachine(int *x,int *y) {
    if (height > DSP_HEIGHT && shown == SHOWN_WHOLE) { *x = (*x - (DSP_WIDTH - WHOLE_WIDTH) / 2) * 16 / 15;*y = *y * 16 / 15;return; }
    *x -= (DSP_WIDTH - width) / 2;*y += top - _Down();
}

bool VIDPixel(int x,int y) {
    if (x < 0 || y < 0 || x >= width || y >= height) return false;
    return _Dot(_Line(y),x) != 0;
}
