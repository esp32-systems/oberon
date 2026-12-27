// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_input.c
//      Purpose :   The keyboard and the mouse
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The keyboard is a PS/2 one. It sends a code when a key goes down, again and again while it is held, and $F0 and the
//      code when it goes up. Oberon has a table that makes them characters, for an American keyboard.
//
//      The mouse is counted by the hardware, and is one word : across in bits 0-11, up in 12-23, and the right, middle and
//      left buttons in 24-26. A real one's counts have 10 bits, and go round. Here they stop at the edges of the picture.
//

#include <string.h>
#include "common_module.h"
#include "oberon_module.h"
#include "usb_keycodes.h"

#define CODES               (128)                                                   // That can wait. A power of 2. (The real one had 16.)
#define REPEAT_AFTER        (500)                                                   // Milliseconds
#define REPEAT_EACH         (50)
#define MOST_TYPED          (8 * 1024)
#define LONGEST             (8)                                                     // The most codes a character needs

static uint8_t codes[CODES];
static uint32_t codesIn = 0,codesOut = 0;
static uint16_t held = 0;                                                           // What repeats. $E0xx is with $E0 first
static uint32_t repeatAt = 0;
static char typing[MOST_TYPED + 1];
static int typingAt = 0,typingSize = 0;
static int mouseX = 0,mouseY = 0,buttons = 0;                                       // From the top left

//
//      The PS/2 codes of USB's, from KEY_A ($04). $E0xx is $E0 and then xx.
//
static const uint16_t ps2[] = {
    0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A, // A-Z
    0x16,0x1E,0x26,0x25,0x2E,0x36,0x3D,0x3E,0x46,0x45,                              // 1-9, 0
    0x5A,0x76,0x66,0x0D,0x29,0x4E,0x55,0x54,0x5B,0x5D,0x5D,0x4C,0x52,0x0E,0x41,0x49,0x4A,0x58, // Enter Escape Backspace Tab Space - = [ ] \ # ; ' ` , . / Caps
    0x05,0x06,0x04,0x0C,0x03,0x0B,0x83,0x0A,0x01,0x09,0x78,0x07,                    // F1-F12
    0,0,0,                                                                          // Print Screen, Scroll Lock and Pause are the emulator's
    0xE070,0xE06C,0xE07D,0xE071,0xE069,0xE07A,0xE074,0xE06B,0xE072,0xE075,          // Insert Home PageUp Delete End PageDown, right left down up
    0x77,0xE04A,0x7C,0x7B,0x79,0xE05A,0x69,0x72,0x7A,0x6B,0x73,0x74,0x6C,0x75,0x7D,0x70,0x71, // The keypad
    0x5D                                                                            // The extra key by the left SHIFT : \, as on a British one
};
#define PS2_CTRL            (0x14)
#define PS2_SHIFT           (0x12)
#define PS2_UP              (0xF0)

static uint16_t _PS2(uint8_t code) {
    switch (code) {                                                                 // (Alt is the middle button : input.c)
        case KEY_LEFTCTRL:      return PS2_CTRL;
        case KEY_RIGHTCTRL:     return 0xE000 | PS2_CTRL;
        case KEY_LEFTSHIFT:     return PS2_SHIFT;
        case KEY_RIGHTSHIFT:    return 0x59;
    }
    const unsigned n = (unsigned)code - KEY_A;
    return (n < sizeof(ps2) / sizeof(ps2[0])) ? ps2[n] : 0;
}

static int _Room(void) { return CODES - (int)(codesIn - codesOut); }
static void _Put(uint8_t code) { if (_Room() > 0) codes[codesIn++ % CODES] = code; }
static void _Send(uint16_t code,bool isDown) {
    if (code >> 8) _Put(code >> 8);
    if (!isDown) _Put(PS2_UP);
    _Put((uint8_t)code);
}

void INTReset(void) {
    codesIn = codesOut = 0;held = 0;buttons = 0;
    int width,height;
    VIDGetSize(&width,&height);
    mouseX = width / 2;mouseY = height / 2;
}

void INTUSBKey(uint8_t code,bool isDown) {
    const uint16_t c = _PS2(code);
    if (c == 0) return;
    _Send(c,isDown);
    if (isDown) { held = c;repeatAt = PRTGetMilliseconds() + REPEAT_AFTER; }
    else if (held == c) held = 0;
}

uint8_t INTKey(void) {
    static uint8_t last = 0;
    if (codesIn != codesOut) last = codes[codesOut++ % CODES];
    return last;
}

uint32_t INTMouse(void) {
    int width,height;
    VIDGetSize(&width,&height);
    return (uint32_t)mouseX | ((uint32_t)(height - 1 - mouseY) << 12) | ((uint32_t)buttons << 24) | ((codesIn != codesOut) ? 0x10000000 : 0);
}

void INTPlaceMouse(int x,int y) {
    int width,height;
    VIDGetSize(&width,&height);
    mouseX = (x < 0) ? 0 : (x >= width) ? width - 1 : x;
    mouseY = (y < 0) ? 0 : (y >= height) ? height - 1 : y;
}
void INTMoveMouse(int dx,int dy) { INTPlaceMouse(mouseX + dx,mouseY + dy); }
void INTGetMouse(int *x,int *y) { *x = mouseX;*y = mouseY; }
void INTSetButtons(int b) { buttons = b & 7; }

// *******************************************************************************************
//
//                                      Typing by itself
//
// *******************************************************************************************

//
//      The characters of the keys from KEY_A on, as keyboard.c has them.
//
static const char plain[]   = "abcdefghijklmnopqrstuvwxyz1234567890\n\x1b\x08\t -=[]\\\1;'`,./";
static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\1\1\1\1\1_+{}|\1:\"~<>?";

void INTType(const char *text) {
    typingAt = typingSize = 0;
    strncpy(typing,text,MOST_TYPED);
    typingSize = (int)strlen(typing);
}
int INTTypingLeft(void) { return typingSize - typingAt; }

static void _TypeCharacter(char c) {
    if (c == '\r') c = '\n';
    if (c == 0x7F) { _Send(0xE071,true);_Send(0xE071,false);return; }
    const char *p = strchr(plain,c),*s = strchr(shifted,c);
    uint8_t with = 0;
    if (c == 1 || (p == NULL && s == NULL)) {                                       // Ctrl and a letter
        if (c < 1 || c > 26) return;
        p = strchr(plain,c - 1 + 'a');with = PS2_CTRL;
    } else if (p == NULL) { p = plain + (s - shifted);with = PS2_SHIFT; }
    const uint16_t key = ps2[p - plain];
    if (with != 0) _Send(with,true);
    _Send(key,true);_Send(key,false);
    if (with != 0) _Send(with,false);
}

void INTUpdate(void) {
    if (held != 0 && (int32_t)(PRTGetMilliseconds() - repeatAt) >= 0) {
        repeatAt = PRTGetMilliseconds() + REPEAT_EACH;
        if (codesIn == codesOut) _Send(held,true);
    }
    while (typingAt < typingSize && _Room() >= LONGEST) _TypeCharacter(typing[typingAt++]);
}
