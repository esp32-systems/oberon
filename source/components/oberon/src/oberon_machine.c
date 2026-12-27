// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_machine.c
//      Purpose :   The machine : turning it on, and a frame of its time
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A frame is a 60th of a second. The only thing in it that a program can see go by is the millisecond counter, so the
//      CPU runs for a millisecond at a time.
//
//      The real one's CPU has 25 million clocks a second, but it waits for one of them each time that the picture fetches a
//      word, which is 32 of every 448 while a line is drawn. That is 1 in 15, all told, so it has the rest.
//
//      With turbo it has as many clocks as there is time for in each millisecond.
//

#include "common_module.h"
#include "oberon_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CLOCKS_REAL         (23290)                                                 // In a millisecond
#define CLOCKS_MOST         (CLOCKS_REAL * 100)

RISC5 cpu;
static bool turbo = false;
static int32_t clocksEach = CLOCKS_REAL;                                            // Now
static int32_t over = 0;                                                            // How far past the last millisecond it went
static uint32_t frameCount = 0;                                                     // Since it was turned on
static uint32_t milliseconds = 0;                                                   // The same

bool MCHInitialise(void) { return MEMInitialise() && VIDInitialise(); }

void MCHReset(bool isCold) {
    #ifdef RUNTIME
    CRDFlush();
    #endif
    if (isCold) {
        MEMPowerUp();
        cpu = (RISC5){ 0 };                                                         // (The link register at 0 is how the ROM knows.)
        frameCount = milliseconds = 0;over = 0;
    }
    RISC5Reset(&cpu);
    PRTReset();CRDReset();INTReset();SERReset();
    VIDRedraw();
}

int MCHGetTurbo(void) { return turbo; }
void MCHSetTurbo(int on) { turbo = on != 0;clocksEach = CLOCKS_REAL; }

void MCHAdjustTurbo(int taken,int available) {
    if (!turbo || taken <= 0) return;
    int64_t n = (int64_t)clocksEach * available / taken;
    if (n > clocksEach + clocksEach / 8) n = clocksEach + clocksEach / 8;           // Not all at once
    clocksEach = (n < CLOCKS_REAL) ? CLOCKS_REAL : (n > CLOCKS_MOST) ? CLOCKS_MOST : (int32_t)n;
}

void MCHRunTo(int32_t clocks) {                                                     // (The debugger's, too)
    cpu.clocks = clocks;
    RISC5TakeInterrupt(&cpu);
    MEMExecute();
}

void MCHStep(void) {
    if (!RISC5TakeInterrupt(&cpu)) MEMStep();
}

void MCHRunFrame(bool draw) {
    frameCount++;
    const uint32_t until = (uint32_t)((uint64_t)frameCount * 1000 / MCH_FRAMES);
    INTUpdate();
    while (milliseconds < until) {
        const int32_t clocks = clocksEach + over;
        #ifdef CPU_DEBUGGER
        DBGExecute(clocks);
        #else
        MCHRunTo(clocks);
        #endif
        over = cpu.clocks;                                                          // (0 or less, but if the debugger stopped it)
        MCHGetStatistics()->clocks += clocks - over;
        if (over > 0) over = 0;
        milliseconds++;
        SERUpdate();
        PRTMillisecond();
    }
    CRDUpdate();
    MEMCheckScreen();
    if (draw) VIDFrame();
}
