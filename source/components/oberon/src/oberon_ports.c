// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_ports.c
//      Purpose :   The machine's ports : the last 64 bytes of the memory
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each is a word.             Read                                    Written
//
//      0   FFFFC0  -64             Milliseconds, since it was turned on
//      1   FFFFC4  -60             The switches, 0-7, and buttons, 8-11    The eight LEDs
//      2   FFFFC8  -56             The serial port's byte                  Send one
//      3   FFFFCC  -52             Bit 0 one has come, 1 it can send       Bit 0 : fast
//      4   FFFFD0  -48             What the SPI last got                   Send this on it
//      5   FFFFD4  -44             Bit 0 : it has finished                 Bit 0 the SD card, 1 the network, 2 fast
//      6   FFFFD8  -40             The mouse, and bit 28 there is a key
//      7   FFFFDC  -36             The next code from the keyboard
//      8   FFFFE0  -32             Eight pins, for anything                The same
//      9   FFFFE4  -28             Which of them are outputs               The same
//      10  FFFFE8  -24             How long the clipboard's text is        The length of a new one
//      11  FFFFEC  -20             Its next byte                           The same
//
//      The last two were never on a real one. They are Peter De Wachter's emulator's, and the system that comes with this has
//      his Clipboard.Mod, which uses them.
//
//      The SPI takes no time, so it has always finished. Nothing is on the network's.
//

#include "common_module.h"
#include "oberon_module.h"

static uint32_t milliseconds = 0,leds = 0,spiControl = 0,spiData = 0,pins = 0,pinsOut = 0;
static int switches = SWITCH_INVERSE;                                               // Black writing, on white

uint32_t PRTGetMilliseconds(void) { return milliseconds; }
int MCHGetLEDs(void) { return leds; }
int MCHGetSwitches(void) { return switches; }
void MCHSetSwitches(int bits) { switches = bits & 0xFF;VIDRedraw(); }

void PRTReset(void) {                                                               // (The milliseconds go on, as they did.)
    leds = spiControl = pins = pinsOut = 0;spiData = 0xFFFFFFFF;
    CRDSelect(0);
}

void PRTMillisecond(void) { milliseconds++;cpu.isPending = 1; }

uint32_t PRTRead(int port) {
    switch (port) {
        case 0:     return milliseconds;
        case 1:     return switches;
        case 2:     return SERRead();
        case 3:     return SERStatus();
        case 4:     return spiData;
        case 5:     return 1;
        case 6:     return INTMouse();
        case 7:     return INTKey();
        case 8:     return pins;
        case 9:     return pinsOut;
        case 10:    return CLPReadControl();
        case 11:    return CLPReadData();
    }
    return 0;
}

void PRTWrite(int port,uint32_t d) {
    switch (port) {
        case 1:     leds = d & 0xFF;break;
        case 2:     SERWrite((uint8_t)d);break;
        case 3:     SERSetFast((d & 1) != 0);break;
        case 4:     spiData = CRDExchange(d);break;
        case 5:     if (spiControl != (d & 15)) CRDSelect(d & 15);
                    spiControl = d & 15;
                    break;
        case 8:     pins = d & 0xFF;break;
        case 9:     pinsOut = d & 0xFF;break;
        case 10:    CLPWriteControl(d);break;
        case 11:    CLPWriteData((uint8_t)d);break;
    }
}
