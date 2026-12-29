// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   RISC5 debugger : keys, running, stopping, stepping and breakpoints.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Running, the CPU runs at full speed, unless there is a breakpoint or a step over : then it is an
//      instruction at a time, and stops before either. Scroll Lock is checked between calls of DBGExecute() (a few
//      milliseconds, at most). Stopped, it waits here (keeping the display, USB and keys going) until it is told to step or
//      run.
//
//          Scroll Lock Stop (running), and show the debugger ; stopped, run
//          F5, ESC     Run
//          F7          Step one instruction
//          F8          Step over a bl
//          F9          Breakpoint at the top of the disassembly (again : none)
//          F2          The disassembly back to the PC
//          F1          Reset the machine
//          0-9 A-F     The disassembly's address ; with SHIFT or CTRL, the memory's
//          TAB         Held, shows the machine's display
//

#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "risc5_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define REDRAW          (100)                                                       // Milliseconds, while stopped
#define KEY_CALLS       (4)                                                         // Running, the keys are checked every so many calls
static int callsLeft = 0;

DEBUGGERSTATE dbg = {
    .running = true,
    .breakpoint = -1,
    .stepBreakpoint = -1
};

DBGMACHINE dbgMachine;
#define CPU             (*dbgMachine.cpu)
static void (*idle)(void) = NULL;

static bool startStopped = false,started = false;
static bool stepRequest = false,resetRequest = false,runRequest = false;
static bool runOnRelease = false;                                                   // Run when the key that asked is up.
static uint32_t lastKeyCheck,lastDraw;
static volatile bool pressed[256];                                                  // Since they were last looked at : DBGKeyPressed()
static bool hit[256];                                                               // Those that were, at this look

void DBGSetMachine(const DBGMACHINE *m) { dbgMachine = *m; }
void DBGSetIdle(void (*function)(void)) { idle = function; }

void DBGStartStopped(void) {
    startStopped = true;
}

bool DBGIsShowing(void) {
    return dbg.showing;
}

bool DBGIsStopped(void) {
    return !dbg.running;
}

// *******************************************************************************************
//
//                                  Running and stopping
//
// *******************************************************************************************

static void _Redraw(void) {
    DBGDrawScreen();
    DBGPlatformShow();
    lastDraw = COMClock();
}

/**
 * @brief      Stop, with the screen showing the PC.
 */
static void _Stop(void) {
    dbg.running = false;
    dbg.stepBreakpoint = -1;
    dbg.codeAddress = CPU.pc;
    dbg.showing = true;
    for (int i = 0;i < 256;i++) pressed[i] = false;                                 // (Those were for the machine.)
    _Redraw();
    lastDraw = COMClock() - REDRAW;                                                 // (The machine's time isn't known until
                                                                                    // this returns, so it is drawn again then.)
}

/**
 * @brief      Run (F5, or stepping over). If the PC is on a breakpoint, that instruction is run first.
 */
static void _Run(void) {
    if (CPU.pc == dbg.breakpoint || CPU.pc == dbg.stepBreakpoint) dbgMachine.step();
    dbg.running = true;
    dbg.showing = false;
    DBGPlatformShow();
}

// *******************************************************************************************
//
//                                          Keys
//
// *******************************************************************************************

/**
 * @brief      Where a call at the PC comes back to, or -1 if there isn't one.
 */
static int32_t _StepOverAddress(void) {
    const uint32_t d = dbgMachine.peek(CPU.pc);
    return ((d >> 28) == 13 || (d >> 28) == 15) ? (int32_t)((CPU.pc + 4) & RISC5_MASK) : -1; // (bl)
}

static const uint8_t hexKeys[16] = {
    KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8,KEY_9,KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F
};

/**
 * @brief      A key has been pressed. (This is in the keyboard's task.) It is kept until the debugger looks, so one that is
 *             let go again before that isn't missed.
 *
 * @param[in]  code  Its USB code
 */
void DBGKeyPressed(uint8_t code) { pressed[code] = true; }

/**
 * @brief      Take the keys pressed since last time, into hit[].
 */
static void _TakeKeys(void) {
    for (int i = 0;i < 256;i++) {
        hit[i] = pressed[i];
        if (hit[i]) pressed[i] = false;
    }
}

/**
 * @brief      Check the keys (at most once a millisecond), acting on those that have gone
 *             down.
 */
static void _Keys(void) {
    uint32_t now = COMClock();
    if (now == lastKeyCheck) return;
    lastKeyCheck = now;
    bool keys[256];
    for (int i = 0;i < 256;i++) keys[i] = KBDIsUSBKeyDown(i);
    _TakeKeys();
    #define PRESSED(k)  (hit[k])
    bool changed = false;
    if (dbg.running) {
        if (PRESSED(KEY_SCROLLLOCK)) _Stop();
    } else {
        if (PRESSED(KEY_F1)) resetRequest = true;
        for (int i = 0;i < 16;i++) {                                                // Hex digits into the code address,
            if (PRESSED(hexKeys[i])) {                                              // with SHIFT or CTRL the data address.
                bool data = KBDIsKeyDown(KBD_MODIFIER);
                uint32_t *a = data ? &dbg.dataAddress : &dbg.codeAddress;
                *a = ((*a << 4) | i) & RISC5_MASK;
                changed = true;
            }
        }
        if (PRESSED(KEY_F2)) { dbg.codeAddress = CPU.pc;changed = true; }
        if (PRESSED(KEY_F5) || PRESSED(KEY_ESC) || PRESSED(KEY_SCROLLLOCK)) runOnRelease = true;
        if (runOnRelease && !keys[KEY_F5] && !keys[KEY_ESC] && !keys[KEY_SCROLLLOCK]) {
            runOnRelease = false;runRequest = true;                                 // Run once the key is up, so the
        }                                                                           // program doesn't see it.
        if (PRESSED(KEY_F7)) stepRequest = true;
        if (PRESSED(KEY_F8)) {
            dbg.stepBreakpoint = _StepOverAddress();
            if (dbg.stepBreakpoint < 0) stepRequest = true; else runRequest = true;
        }
        if (PRESSED(KEY_F9)) {
            dbg.breakpoint = (dbg.breakpoint == (int32_t)(dbg.codeAddress & ~3)) ? -1 : (int32_t)(dbg.codeAddress & ~3);
            changed = true;
        }
        if (PRESSED(KEY_UP) || PRESSED(KEY_DOWN)) {                                 // The memory, a screen up or down.
            dbg.dataAddress = (dbg.dataAddress + (PRESSED(KEY_UP) ? -0x80 : 0x80)) & RISC5_MASK;
            changed = true;
        }
        bool showing = !keys[KEY_TAB];                                              // TAB held : the display.
        if (showing != dbg.showing) { dbg.showing = showing;changed = true; }
    }
    if (changed) _Redraw();
}

// *******************************************************************************************
//
//                                      DBGExecute()
//
// *******************************************************************************************

/**
 * @brief      Run an instruction at a time, for this long, or until the PC is somewhere to stop.
 */
static void _RunToBreak(int32_t clocks) {
    CPU.clocks = clocks;
    while (CPU.clocks > 0) {
        dbgMachine.step();
        if (CPU.pc == dbg.breakpoint || CPU.pc == dbg.stepBreakpoint) { _Stop();return; }
    }
}

/**
 * @brief      Run the CPU, under the debugger. Stopped, it waits here, until something is run or the application is
 *             being closed.
 *
 * @param[in]  clocks  How long to run for. What is left is in the CPU's.
 */
void DBGExecute(int32_t clocks) {
    if (!started) {
        started = true;
        DBGPlatformStart();
        if (startStopped) _Stop();
    }
    CPU.clocks = 0;
    if (--callsLeft < 0 || pressed[KEY_SCROLLLOCK] || !dbg.running) { callsLeft = KEY_CALLS;_Keys(); }
    while (true) {
        if (resetRequest) {                                                         // F1
            resetRequest = false;
            dbgMachine.reset();
            dbg.codeAddress = CPU.pc;
            _Redraw();
            return;                                                                 // (The time is a new one.)
        }
        if (dbg.running) break;
        if (runRequest) {
            runRequest = false;
            _Run();
            break;
        }
        if (stepRequest) {
            stepRequest = false;
            dbgMachine.step();
            dbg.codeAddress = CPU.pc;
            lastDraw = COMClock() - REDRAW;                                         // Drawn next time, as in _Stop().
            return;
        }
        if (!COMAppRunning()) return;                                               // Closed : let the application end.
        COMUpdate();
        if (idle != NULL) idle();
        _Keys();
        if (COMClock() - lastDraw >= REDRAW) _Redraw();
    }
    if (dbg.breakpoint < 0 && dbg.stepBreakpoint < 0) dbgMachine.run(clocks); else _RunToBreak(clocks);
}
