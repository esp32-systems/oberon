// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   TMS9900 debugger : the screen, as a grid of characters.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (a 5 x 7 font in 6 x 8 cells), which platform.c shows. The rows and
//      columns below are from 0, after a blank row at the top and a blank column on the left (and there is a blank row at
//      the bottom, and a blank column on the right) :
//
//          Rows 0-17, columns 0-41     Disassembly from the code address : the address, then the instruction from column 8
//          Rows 0-7, columns 42-65     r0-r15, in 2 columns
//          Rows 9-13, columns 42-65    PC, H, the flags (letters, if set) ; interrupts ; the breakpoint
//          Rows 15-17                  The machine's own
//          Rows 19-26                  Memory from the data address : the address, 16 bytes, and as characters
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "risc5_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (18)                                                        // Disassembly lines
#define CODE_WIDTH      (33)                                                        // Its text, at most
#define MEMORY_TOP      (19)                                                        // Memory rows
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)                                                         // A blank column each side,
#define TOP_MARGIN      (1)                                                         // and a blank row above and below.
#define REGISTERS       (42)                                                        // Where the registers start

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where the screen is drawn first : only
static uint8_t workShift[GRID_HEIGHT];                                              // the changes are copied.
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };

/**
 * @brief      Put text in the grid. (Not inlined : GCC's array bounds check, -O2, then
 *             wrongly thinks it runs past the end of the strings.)
 */
static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    row += TOP_MARGIN;
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put a hex number in the grid.
 */
static void _Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

/**
 * @brief      A register : its name, then its value.
 */
static void _Register(int col,int row,const char *name,uint32_t value,int digits) {
    _Text(col,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    _Hex(col + strlen(name) + 1,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }

    char buffer[96];
    const RISC5 *cpu = dbgMachine.cpu;
    uint32_t a = dbg.codeAddress & ~3;                                              // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == cpu->pc);
        _Hex(0,row,a,6,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int32_t)a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        RISC5Disassemble(dbgMachine.peek(a),a,buffer,sizeof(buffer));
        buffer[CODE_WIDTH] = '\0';
        _Text(8,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = (a + 4) & RISC5_MASK;
    }

    static const char *names[4] = { "MT ","SB ","SP ","LNK" };                      // What Oberon uses the last four for
    for (int i = 0;i < 16;i++) {
        char name[4];
        snprintf(name,sizeof(name),"R%-2d",i);
        _Register(REGISTERS + (i / 8) * 12,i % 8,(i < 12) ? name : names[i - 12],cpu->r[i],8);
    }
    _Register(REGISTERS,9,"PC ",cpu->pc,6);
    _Register(REGISTERS + 12,9,"H  ",cpu->h,8);
    const uint32_t flags = RISC5GetFlags(cpu);
    for (int i = 0;i < 4;i++) buffer[i] = (flags & (0x80000000 >> i)) ? "NZCV"[i] : '-';
    buffer[4] = '\0';
    _Text(REGISTERS,10,"FL",DBG_ADDRESS,DBG_BACKGROUND);
    _Text(REGISTERS + 4,10,buffer,DBG_DATA,DBG_BACKGROUND);
    if (cpu->isEnabled) _Text(REGISTERS + 12,10,"INT ON",DBG_HIGHLIGHT,DBG_BACKGROUND);
    if (cpu->isInside) _Text(REGISTERS + 12,11,"IN AN INT",DBG_HIGHLIGHT,DBG_BACKGROUND);
    _Text(REGISTERS,13,"BP",DBG_ADDRESS,DBG_BACKGROUND);                            // The breakpoint, if there is one.
    if (dbg.breakpoint >= 0) _Hex(REGISTERS + 4,13,dbg.breakpoint,6,DBG_DATA,DBG_BACKGROUND);
    else _Text(REGISTERS + 4,13,"------",DBG_DATA,DBG_BACKGROUND);

    for (int i = 0;i < 6 && dbgMachine.info != NULL;i++) {                                  // The machine's own : 2 columns of 3
        const char *name = "";
        buffer[0] = '\0';
        dbgMachine.info(i,&name,buffer);
        const int column = REGISTERS + (i / 3) * 12;
        _Text(column,15 + i % 3,name,DBG_ADDRESS,DBG_BACKGROUND);
        _Text(column + 4,15 + i % 3,buffer,DBG_DATA,DBG_BACKGROUND);
    }

    a = dbg.dataAddress;                                                            // Memory : 16 bytes, then as text.
    for (int row = MEMORY_TOP;row < MEMORY_TOP + MEMORY_LINES;row++) {
        _Hex(0,row,a,6,DBG_ADDRESS,DBG_BACKGROUND);
        for (int i = 0;i < 16;i++) {
            const uint8_t b = dbgMachine.peek((a + i) & RISC5_MASK) >> (((a + i) & 3) * 8);
            _Hex(7 + i * 2 + i / 2,row,b,2,DBG_DATA,DBG_BACKGROUND);
            const char ch[2] = { (char)((b >= 0x20 && b < 0x7F) ? b : '.'),'\0' };
            _Text(49 + i,row,ch,DBG_DATA,DBG_BACKGROUND);
        }
        a = (a + 16) & RISC5_MASK;
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
