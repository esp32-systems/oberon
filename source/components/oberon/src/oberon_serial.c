// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_serial.c
//      Purpose :   The RS-232 port, which is the board's UEXT connector
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      19200 bits a second, or 115200. The real one kept only the last byte that came, so a slow program lost some. Here
//      they wait. On the PC the port is a TCP one, with -uart.
//

#include "common_module.h"
#include "oberon_module.h"

#define ROOM                (1024)                                                  // Bytes that can wait, each way. A power of 2

static uint8_t in[ROOM],out[ROOM];
static uint32_t inFrom = 0,inTo = 0,outFrom = 0,outTo = 0;
static bool isFast = false,isSet = false;
static uint8_t last = 0;

static void _SetUp(void) { COMUartSetup(isFast ? 115200 : 19200,8,0);isSet = true; }

void SERReset(void) {
    inFrom = inTo = outFrom = outTo = 0;last = 0;
    if (isFast || !isSet) { isFast = false;_SetUp(); }
}
void SERSetFast(bool on) { if (on != isFast) { isFast = on;_SetUp(); } }

void SERUpdate(void) {                                                              // Each millisecond
    int d;
    while (outFrom != outTo && COMUartWrite(out[outFrom % ROOM])) outFrom++;
    while (inTo - inFrom < ROOM && (d = COMUartRead()) >= 0) in[inTo++ % ROOM] = (uint8_t)d;
}

uint32_t SERStatus(void) { return ((inFrom != inTo) ? 1 : 0) | ((outTo - outFrom < ROOM) ? 2 : 0); }
uint8_t SERRead(void) { if (inFrom != inTo) last = in[inFrom++ % ROOM];return last; }
void SERWrite(uint8_t d) { if (outTo - outFrom < ROOM) out[outTo++ % ROOM] = d; }
