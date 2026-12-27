// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, and the keyboard and mouse for the machine
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Pause           Its reset button : what is in the memory stays
//      Ctrl-F12        Turbo
//      Either Alt      The mouse's middle button, while it is down
//
//      Oberon uses all three of a mouse's buttons, and often two at once. A wheel that can be pushed is the middle one.
//

#include <stdlib.h>
#include <string.h>
#include "oberon.h"
#include "oberon_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define EVENTS          (64)                                                        // A power of 2
#define EVENT_DOWN      (0x100)

static uint16_t events[EVENTS];                                                     // From the keyboard's task, for the one that runs the machine
static uint32_t eventsIn = 0,eventsOut = 0;
static volatile bool resetWanted = false,buttonWanted = false,turboWanted = false,isAlt[2] = { false,false };
static int held = 0;

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (code == KEY_LEFTALT) isAlt[0] = isDown;
    if (code == KEY_RIGHTALT) isAlt[1] = isDown;
    #ifdef CPU_DEBUGGER
    if (isDown && DBGIsStopped()) return;
    #endif
    if (isDown && MENKey(code)) return;
    if (isDown && code == KEY_ESC && (modifiers & CTRL)) { resetWanted = true;return; }
    if (isDown && code == KEY_F12 && (modifiers & CTRL)) { turboWanted = true;return; }
    if (code == KEY_PAUSE) { if (isDown) buttonWanted = true;return; }
    if (eventsIn - __atomic_load_n(&eventsOut,__ATOMIC_ACQUIRE) >= EVENTS) return;
    events[eventsIn % EVENTS] = code | (isDown ? EVENT_DOWN : 0);
    __atomic_store_n(&eventsIn,eventsIn + 1,__ATOMIC_RELEASE);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPRestart(void) { INTType("");CRDFlush();MCHReset(true); }

bool INPStart(const char *name) {
    if (!CRDInsert(name)) return false;
    INPRestart();
    return true;
}

void INPHoldButtons(int buttons) { held = buttons; }

/**
 * @brief      The PC's pointer is where the machine's is. The board's mouse only says how far it has moved.
 */
static void _Mouse(void) {
    static int lastX = -1,lastY = -1;
    static int32_t movedX = 0,movedY = 0;
    int32_t x = 0,y = 0,down = 0;
    int px,py;
    HIDGetMouseStatus(NULL,NULL,&down);
    if (HIDGetPointer(&px,&py)) {
        if (px != lastX || py != lastY) { lastX = px;lastY = py;VIDToMachine(&px,&py);INTPlaceMouse(px,py); }
    } else if (HIDGetMouseMovement(&x,&y)) {
        if (x != movedX || y != movedY) INTMoveMouse(x - movedX,y - movedY);
        movedX = x;movedY = y;
    }
    INTSetButtons(((down & 1) ? MOUSE_LEFT : 0) | ((down & 2) ? MOUSE_MIDDLE : 0) | ((down & 4) ? MOUSE_RIGHT : 0) |
                  ((isAlt[0] || isAlt[1]) ? MOUSE_MIDDLE : 0) | held);
}

void INPUpdate(void) {
    while (eventsOut != __atomic_load_n(&eventsIn,__ATOMIC_ACQUIRE)) {
        const uint16_t e = events[eventsOut % EVENTS];
        __atomic_store_n(&eventsOut,eventsOut + 1,__ATOMIC_RELEASE);
        INTUSBKey((uint8_t)e,(e & EVENT_DOWN) != 0);
    }
    _Mouse();
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
    if (buttonWanted) { buttonWanted = false;MCHReset(false); }
}
