// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_memory.c
//      Purpose :   The memory, and the RISC5 that uses it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      000000-0FFFFF   1MB, which is there again every 1MB
//      0E7F00-0FFEFF   A part of it is the picture, 1024 x 768. Its first line is the bottom one
//      FFC000-FFFFFF   The ROM, but only for instructions : 2K, again and again
//      FFFFC0-FFFFFF   The machine's ports
//
//      Two things aren't as the real one was :
//
//      A 1280 x 720 picture doesn't fit where the other does. It has its own memory, above the 1MB. Three words at the start
//      of the usual place say so to Display.Mod, when it starts : this is as Peter De Wachter's emulator does it, for the
//      Display.Mod that he changed, which is in the system that comes with this one. If they have been written over, the
//      system is one that knows nothing of it, and what it draws is at the usual place.
//
//      With more than 1MB, the ROM's numbers for where the memory ends, and where the stack does (which is where the heap
//      starts) are changed as it is copied. The first half is for modules and the stack, as in the real one.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "oberon_module.h"
#include "risc5_translate.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define FULL_WIDTH          (1280)
#define FULL_HEIGHT         (720)
#define FULL_BYTES          (FULL_WIDTH / 8 * FULL_HEIGHT)
#define REAL_BYTES          (VID_REAL_WIDTH / 8 * VID_REAL_HEIGHT)
#define SCREEN_MAGIC        (0x53697A67)                                            // "SizG" : width, height and address are next
#define ALLOCATED           (MEM_MOST * MEM_REAL + FULL_BYTES)

uint8_t *memRAM;
uint32_t memSize = MEM_REAL;
static uint32_t rom[ROM_WORDS],romUsed[ROM_WORDS];                                  // As it is made available, and as it is used
static int megabytes = 1;

bool MEMInitialise(void) {
    #ifdef RUNTIME
    memRAM = calloc(1,ALLOCATED);
    #else
    memRAM = heap_caps_aligned_calloc(64,1,ALLOCATED,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    return memRAM != NULL && TRNInitialise(memRAM,ALLOCATED);
}

void MEMSetMegabytes(int n) { megabytes = (n >= 8) ? 8 : (n >= 4) ? 4 : (n >= 2) ? 2 : 1; }
int MEMGetMegabytes(void) { return megabytes; }

bool MEMSetROM(const uint32_t *words) { memcpy(rom,words,sizeof(rom));return true; }

static void _PutWord(uint32_t address,uint32_t d) { memcpy(memRAM + address,&d,4); }

/**
 * @brief      Copy the ROM, and if there is more than 1MB, change where it says that the memory and the stack end.
 *
 * @return     false if it isn't one that has them as they should be.
 */
static bool _CopyROM(void) {
    memcpy(romUsed,rom,sizeof(rom));
    if (megabytes == 1) return true;
    const uint32_t end = megabytes * MEM_REAL - 16,middle = megabytes * MEM_REAL / 2;
    int found = 0;
    for (int i = 0;i < ROM_WORDS - 1;i++) {
        if ((rom[i] & 0xF0FFFFFF) == 0x6000000E && (rom[i+1] & 0xF00FFFFF) == 0x40067EF0) { // mov rn,$E0000 : ior rn,rn,$7EF0
            romUsed[i] = (rom[i] & 0xFFFF0000) | (end >> 16);romUsed[i+1] = (rom[i+1] & 0xFFFF0000) | (end & 0xFFFF);found |= 1;
        }
        if ((rom[i] & 0xF0FFFFFF) == 0x60000008 && (rom[i+1] == 0x0E000000 || (rom[i+1] >> 28) == 10)) { // mov rn,$80000 : mov sp,r0, or a store
            romUsed[i] = (rom[i] & 0xFFFF0000) | (middle >> 16);found |= 2; // (The disk's start is $80000, too.)
        }
    }
    if (found == 3) return true;
    LOG("This ROM can only have 1MB");
    memcpy(romUsed,rom,sizeof(rom));
    return false;
}

void MEMPowerUp(void) {
    memset(memRAM,0,ALLOCATED);
    const bool isMore = _CopyROM() && megabytes > 1,isFull = VIDGetScreen() == SCREEN_FULL;
    const uint32_t base = isMore ? megabytes * MEM_REAL : MEM_REAL;
    memSize = base;
    if (isMore || isFull) {
        const int width = isFull ? FULL_WIDTH : VID_REAL_WIDTH,height = isFull ? FULL_HEIGHT : VID_REAL_HEIGHT;
        _PutWord(VID_REAL_ADDRESS,SCREEN_MAGIC);
        _PutWord(VID_REAL_ADDRESS + 4,width);_PutWord(VID_REAL_ADDRESS + 8,height);_PutWord(VID_REAL_ADDRESS + 12,base);
        memSize += width / 8 * height;
        VIDSetPlace(base,width,height);
    } else VIDSetPlace(VID_REAL_ADDRESS,VID_REAL_WIDTH,VID_REAL_HEIGHT);
    TRNSetSize(memSize);
}

/**
 * @brief      If the system draws where the real one's picture is, though it was asked not to, that is what is shown.
 */
void MEMCheckScreen(void) {
    if (megabytes > 1 || VIDGetScreen() != SCREEN_FULL) return;                     // (With more, there is a heap there.)
    uint32_t d;
    memcpy(&d,memRAM + VID_REAL_ADDRESS,4);
    if (d != SCREEN_MAGIC) VIDSetPlace(VID_REAL_ADDRESS,VID_REAL_WIDTH,VID_REAL_HEIGHT);
}

// *******************************************************************************************
//
//                                       What the CPU sees
//
// *******************************************************************************************

static inline uint32_t _Place(uint32_t address) { return (address < memSize) ? address : address & (MEM_REAL - 1); }

static inline uint32_t _Fetch(uint32_t address) {
    if (address >= RISC5_ROM) return romUsed[(address >> 2) & (ROM_WORDS - 1)];
    return *(const uint32_t *)(memRAM + (_Place(address) & ~3));
}

static inline uint32_t _LoadWord(uint32_t address) {
    if (address >= RISC5_IO) return PRTRead((address >> 2) & 15);
    return *(const uint32_t *)(memRAM + (_Place(address) & ~3));
}

static inline uint32_t _LoadByte(uint32_t address) {
    if (address >= RISC5_IO) return (PRTRead((address >> 2) & 15) >> ((address & 3) * 8)) & 0xFF;
    return memRAM[_Place(address)];
}

static inline void _StoreWord(uint32_t address,uint32_t d) {
    if (address >= RISC5_IO) { PRTWrite((address >> 2) & 15,d);return; }
    address = _Place(address) & ~3;
    TRNStored(address);
    *(uint32_t *)(memRAM + address) = d;
}

static inline void _StoreByte(uint32_t address,uint8_t d) {
    if (address >= RISC5_IO) { PRTWrite((address >> 2) & 15,(uint32_t)d << ((address & 3) * 8));return; }
    address = _Place(address);
    TRNStored(address);
    memRAM[address] = d;
}

#define FETCH(a)            _Fetch(a)
#define LOADWORD(a)         _LoadWord(a)
#define LOADBYTE(a)         _LoadByte(a)
#define STOREWORD(a,d)      _StoreWord(a,d)
#define STOREBYTE(a,d)      _StoreByte(a,d)
#include "risc5_execute.h"

void MEMStep(void) { _Step(&cpu); }
void MEMDo(RISC5 *s,uint32_t instruction) { _Execute(s,instruction); }

uint32_t MEMFetch(uint32_t address) { return _Fetch(address & RISC5_MASK); }

/**
 * @brief      Run until its clocks are gone. On the board it is translated, unless the debugger wants it a step at a time.
 */
void MEMExecute(void) {
    #ifndef RUNTIME
    TRNRun(&cpu);
    #else
    if (TRNIsOn()) { TRNRun(&cpu);return; }
    while (cpu.clocks > 0) _Step(&cpu);
    #endif
}

// *******************************************************************************************
//
//                                   What the emulator does to it
//
// *******************************************************************************************

uint32_t MEMPeekWord(uint32_t address) {
    address &= RISC5_MASK & ~3;
    if (address >= RISC5_IO) return 0;                                              // Reading some of them does things.
    return _Fetch(address);
}
uint8_t MEMPeek(uint32_t address) { return MEMPeekWord(address) >> ((address & 3) * 8); }

void MEMPoke(uint32_t address,uint8_t d) {
    address &= RISC5_MASK;
    if (address >= RISC5_ROM) return;
    _StoreByte(address,d);
}
