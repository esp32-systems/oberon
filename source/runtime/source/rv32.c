// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      rv32.c
//      Purpose :   A small RISC-V, to try the board's translated code on the PC
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It has the instructions that risc5_translate.c uses : RV32IM, without the shortened ones. Its memory is up to 8
//      areas, each starting at a multiple of $10000000. Anything that the board wouldn't allow stops the program : an
//      address outside an area, or one that isn't on a multiple of its size, an instruction that isn't known, or coming back
//      with a register changed that should have been kept.
//
//      Whatever a function in C could change on the board is filled with rubbish when one is called.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "rv32.h"

#define FUNCTION            (0xF0000000)                                            // Where the function in C is
#define RETURN              (0xE0000000)                                            // and coming back goes
#define STACK               (0x1000)
#define RUBBISH             (0xDEADBEEF)

static struct { uint8_t *memory;uint32_t size; } areas[RV_AREAS];
static uint32_t (*function)(void);
static uint32_t x[32];
static uint64_t instructions = 0;
static uint8_t stack[STACK];

uint32_t RVMap(int area,void *memory,uint32_t size) { areas[area].memory = memory;areas[area].size = size;return RVAddress(area); }
uint32_t RVAddress(int area) { return (uint32_t)(area + 1) << 28; }
uint32_t RVFunction(uint32_t (*f)(void)) { function = f;return FUNCTION; }
uint64_t RVInstructions(void) { return instructions; }

static void _Stop(const char *why,uint32_t pc,uint32_t what) {
    printf("RISC-V : %s, at %08X (%08X)\n",why,(unsigned)pc,(unsigned)what);
    for (int i = 0;i < 32;i++) printf("x%-2d %08X%s",i,(unsigned)x[i],(i & 7) == 7 ? "\n" : "  ");
    exit(1);
}

static void *_At(uint32_t address,uint32_t bytes,uint32_t pc) {
    const uint32_t area = (address >> 28) - 1,offset = address & 0xFFFFFFF;
    if (area >= RV_AREAS || offset + bytes > areas[area].size) _Stop("nothing is there",pc,address);
    if (address & (bytes - 1)) _Stop("not on a multiple",pc,address);
    return areas[area].memory + offset;
}

void RVCall(uint32_t address,uint32_t a0,uint32_t a1) {
    uint32_t before[32];
    RVMap(0,stack,STACK);
    for (int i = 1;i < 32;i++) x[i] = RUBBISH + i;
    x[1] = RETURN;x[2] = RVAddress(0) + STACK;x[10] = a0;x[11] = a1;
    memcpy(before,x,sizeof(x));
    uint32_t pc = address;
    while (pc != RETURN) {
        if (pc == FUNCTION) {
            const uint32_t back = x[1],answer = function();
            for (int i = 0;i < 32;i++) if (i == 1 || (i >= 5 && i <= 7) || (i >= 10 && i <= 17) || i >= 28) x[i] = RUBBISH;
            x[10] = answer;pc = back;
            continue;
        }
        const uint32_t ir = *(uint32_t *)_At(pc,4,pc);
        const int d = (ir >> 7) & 31,f3 = (ir >> 12) & 7;
        const uint32_t a = x[(ir >> 15) & 31],b = x[(ir >> 20) & 31];
        const int32_t n = (int32_t)ir >> 20;
        uint32_t next = pc + 4,r = 0;
        bool writes = true;
        instructions++;
        switch (ir & 0x7F) {
            case 0x37:  r = ir & 0xFFFFF000;break;
            case 0x6F:
                r = next;
                next = pc + (((int32_t)ir >> 31) << 20 | ((ir >> 12) & 255) << 12 | ((ir >> 20) & 1) << 11 | ((ir >> 21) & 1023) << 1);
                break;
            case 0x67:  r = next;next = (a + n) & ~1u;break;
            case 0x63: {
                bool is;
                switch (f3) {
                    case 0: is = a == b;break;
                    case 1: is = a != b;break;
                    case 4: is = (int32_t)a < (int32_t)b;break;
                    case 5: is = (int32_t)a >= (int32_t)b;break;
                    case 6: is = a < b;break;
                    case 7: is = a >= b;break;
                    default: _Stop("not an instruction",pc,ir);is = false;
                }
                if (is) next = pc + (((int32_t)ir >> 31) << 12 | ((ir >> 7) & 1) << 11 | ((ir >> 25) & 63) << 5 | ((ir >> 8) & 15) << 1);
                writes = false;
                break;
            }
            case 0x03:
                if (f3 == 2) r = *(uint32_t *)_At(a + n,4,pc);
                else if (f3 == 4) r = *(uint8_t *)_At(a + n,1,pc);
                else _Stop("not an instruction",pc,ir);
                break;
            case 0x23: {
                const uint32_t to = a + (uint32_t)((((int32_t)ir >> 25) << 5) | ((ir >> 7) & 31));
                if (f3 == 2) *(uint32_t *)_At(to,4,pc) = b;
                else if (f3 == 0) *(uint8_t *)_At(to,1,pc) = (uint8_t)b;
                else _Stop("not an instruction",pc,ir);
                writes = false;
                break;
            }
            case 0x13: case 0x33: {
                const bool isMore = (ir & 0x7F) == 0x33;
                const uint32_t c = isMore ? b : (uint32_t)n,f7 = ir >> 25;
                if (isMore && f7 == 1) {
                    switch (f3) {
                        case 0: r = a * b;break;
                        case 1: r = (uint32_t)(((int64_t)(int32_t)a * (int32_t)b) >> 32);break;
                        case 2: r = (uint32_t)(((int64_t)(int32_t)a * (int64_t)(uint64_t)b) >> 32);break;
                        case 4: r = (b == 0) ? 0xFFFFFFFF : (a == 0x80000000 && b == 0xFFFFFFFF) ? a : (uint32_t)((int32_t)a / (int32_t)b);break;
                        case 5: r = (b == 0) ? 0xFFFFFFFF : a / b;break;
                        default: _Stop("not an instruction",pc,ir);
                    }
                    break;
                }
                if ((isMore || f3 == 1 || f3 == 5) && (f7 & ~32u) != 0) _Stop("not an instruction",pc,ir);
                switch (f3) {
                    case 0: r = (isMore && f7 != 0) ? a - c : a + c;break;
                    case 1: r = a << (c & 31);break;
                    case 2: r = (int32_t)a < (int32_t)c;break;
                    case 3: r = a < c;break;
                    case 4: r = a ^ c;break;
                    case 5: r = (f7 != 0) ? (uint32_t)((int32_t)a >> (c & 31)) : a >> (c & 31);break;
                    case 6: r = a | c;break;
                    case 7: r = a & c;break;
                }
                break;
            }
            default: _Stop("not an instruction",pc,ir);
        }
        if (writes && d != 0) x[d] = r;
        pc = next;
    }
    for (int i = 0;i < 32;i++)
        if ((i == 2 || i == 3 || i == 4 || i == 8 || i == 9 || (i >= 18 && i <= 27)) && x[i] != before[i]) _Stop("a register wasn't kept",pc,(uint32_t)i);
}
