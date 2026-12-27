// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Oberon emulator
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -disk <file>        The disk, on the storage : .dsk or .img
//          -memory <n>         1, 2, 4 or 8 megabytes
//          -screen <which>     full (1280 x 720) or real (1024 x 768)
//          -shown <which>      exact, whole or tall : how 1024 x 768 is shown
//          -serial             Start from the serial port, and not the disk
//          -turbo              The CPU as fast as it will go
//          -translated         Run the board's translated code, by an emulator of its instructions : a test, and slow
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the memory when it closes
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started. \\n is RETURN
//

#include "oberon.h"
#include "oberon_module.h"
#include "risc5_translate.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define TYPE_AFTER      (120)                                                       // Frames

static int speed = -1;
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*typeText = NULL;

static void _DisplayOptions(void) {                                                 // Those that its size depends on
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-screen") == 0) VIDSetScreen((value[0] == 'r') ? SCREEN_REAL : SCREEN_FULL);
        if (strcmp(option,"-shown") == 0) VIDSetShown((value[0] == 'w') ? SHOWN_WHOLE : (value[0] == 't') ? SHOWN_TALL : SHOWN_EXACT);
    }
}

static void _Options(void) {
    _DisplayOptions();
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        #ifdef RUNTIME
        if (strcmp(option,"-translated") == 0) TRNSetOn(true);
        #endif
        if (strcmp(option,"-turbo") == 0) MCHSetTurbo(true);
        if (strcmp(option,"-serial") == 0) MCHSetSwitches(MCHGetSwitches() | SWITCH_LINE);
        if (value == NULL) continue;
        if (strcmp(option,"-memory") == 0) MEMSetMegabytes(atoi(value));
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-disk") == 0 && !CRDInsert(value)) LOG("%s can't be used as a disk",value);
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();VIDFrame();VIDFlush();
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    fwrite(memRAM,1,memSize,f);
    return fclose(f) == 0;
}

/**
 * @brief      -type : \\n is RETURN.
 */
static void _Type(void) {
    char *text = strdup(typeText),*to = text;
    for (const char *p = typeText;*p != '\0';p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    *to = '\0';
    INTType(text);
    free(text);
    typeText = NULL;
}

#ifdef CPU_DEBUGGER
static void _Info(int item,const char **name,char *value) {                         // The debugger's, for what isn't the CPU
    int x,y;
    INTGetMouse(&x,&y);
    switch (item) {
        case 0: *name = "MS";sprintf(value,"%X",(unsigned)PRTGetMilliseconds());break;
        case 1: *name = "LED";sprintf(value,"%02X",MCHGetLEDs());break;
        case 2: *name = "SW";sprintf(value,"%02X",MCHGetSwitches());break;
        case 3: *name = "X";sprintf(value,"%d",x);break;
        case 4: *name = "Y";sprintf(value,"%d",y);break;
        case 5: *name = "KEY";sprintf(value,"%s",(INTMouse() & 0x10000000) ? "YES" : "NO");break;
    }
}
static void _DebuggerReset(void) { MCHReset(true); }
#endif

int MAINPROGRAM(void) {
    STGInitialise();
    SETLoadDisplay();
    _DisplayOptions();
    VIDChooseDisplay();
    DSPInitialise();
    HIDInitialise();
    if (!MCHInitialise()) { LOG("Not enough memory");return 1; }
    ROMLoad();
    INPInitialise();
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE debugged = { .cpu = &cpu,.peek = MEMPeekWord,.run = MCHRunTo,.step = MCHStep,.reset = _DebuggerReset,.info = _Info };
    DBGSetMachine(&debugged);
    DBGSetIdle(CTLUpdate);
    #endif
    SETLoad();
    _Options();
    INPRestart();
    if (speed >= 0) MCHSetSpeed(speed);
    LOG("Oberon started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (start != NULL && !INPStart(start)) LOG("%s can't be started",start);
        if (MENUpdate()) { CRDUpdate();COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (typeText != NULL && s->frames >= TYPE_AFTER) _Type();
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * MCH_FRAME_US)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        if (MCHIsPaused()) CRDUpdate();
        COMUpdate();
    }
    CRDFlush();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
