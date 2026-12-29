// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_rom.c
//      Purpose :   What comes with this : the ROM, and a disk
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Both are Project Oberon's own, and can be given to anybody (system/LICENSE.oberon). The disk is Peter De Wachter's of
//      18th August 2020 : the files of Project Oberon, with a Display and an Input for other sizes of screen, and Clipboard.
//

#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "oberon_module.h"

#ifdef _WIN32
#define SECTION ".section .rdata,\"dr\"\n"
#else
#define SECTION ".section .rodata\n"
#endif
__asm__(SECTION ".global oberonROM\n.global oberonROMEnd\n.balign 4\noberonROM:\n.incbin \"" OBERON_ROM_FILE "\"\noberonROMEnd:\n.byte 0\n.balign 4\n.text\n");
extern const uint8_t oberonROM[],oberonROMEnd[];
__asm__(SECTION ".global oberonDisk\n.global oberonDiskEnd\n.balign 4\noberonDisk:\n.incbin \"" OBERON_DISK_FILE "\"\noberonDiskEnd:\n.byte 0\n.balign 4\n.text\n");
extern const uint8_t oberonDisk[],oberonDiskEnd[];

#define OWN                 STG_ROMS "oberon/prom.mem"
#define MOST                (8 * 1024)                                              // Of a .mem file

const uint8_t *ROMGetDisk(int *size) { *size = oberonDiskEnd - oberonDisk;return oberonDisk; }

static int _Digit(char c) {
    return (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

/**
 * @brief      Make the words of a .mem file : each is 8 hex digits.
 */
static bool _Read(const char *text,int size,uint32_t *words) {
    int count = 0,digits = 0;
    uint32_t word = 0;
    for (int i = 0;i <= size;i++) {
        const int d = (i < size) ? _Digit(text[i]) : -1;
        if (d >= 0) { word = (word << 4) | d;digits++;continue; }
        if (digits == 0) continue;
        if (digits != 8 || count == ROM_WORDS) return false;
        words[count++] = word;digits = 0;word = 0;
    }
    return count == ROM_WORDS;
}

/**
 * @brief      The ROM : the one on the storage, if there is one there, or the one in this program.
 */
void ROMLoad(void) {
    static char text[MOST];
    uint32_t words[ROM_WORDS];
    const int32_t h = STGIsAvailable() ? FSOpenMode(OWN,FSMODE_READ) : -1;
    if (h >= 0) {
        const int size = FSRead(h,text,MOST);
        FSClose(h);
        if (_Read(text,size,words)) { LOG("The ROM is %s",OWN);MEMSetROM(words);return; }
        LOG("%s isn't a ROM : 512 words of 8 hex digits",OWN);
    }
    _Read((const char *)oberonROM,oberonROMEnd - oberonROM,words);
    MEMSetROM(words);
}
