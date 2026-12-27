// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu.c
//      Purpose :   The RISC5 by itself, for run.py
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      cpu one             Each line read is an instruction, R1, R2, R3, H and the flags. It does it, and writes how R1, H, the
//                          flags, R15 and the PC are after it, by the interpreter and then by the translated code
//      cpu random <n>      n programs of rubbish, run by both. What they leave has to be the same, in the same clocks. The
//                          flags can be different when they stop, as the translated code doesn't work out any that are never
//                          looked at. Each goes on with its own, so if one was looked at, something else would be different
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "risc5_translate.h"

#define SIZE                (0x10000)                                               // The memory. It isn't there again above, but for the last
#define CODE                (0x2000)                                                // The programs are here
#define WORDS               (0x400)
#define ROUNDS              (12)                                                    // Each program is run for this many goes

static uint8_t *ram;
static uint32_t rom[512],portReads,portSum;

static uint32_t _Port(uint32_t address) { return (++portReads * 0x9E3779B1u) ^ address; }

static uint32_t _Fetch(uint32_t a) { return (a >= RISC5_ROM) ? rom[(a >> 2) & 511] : *(uint32_t *)(ram + (a & (SIZE - 1) & ~3)); }
static uint32_t _LoadWord(uint32_t a) { return (a >= RISC5_IO) ? _Port(a & ~3) : *(uint32_t *)(ram + (a & (SIZE - 1) & ~3)); }
static uint32_t _LoadByte(uint32_t a) { return (a >= RISC5_IO) ? _Port(a) & 0xFF : ram[a & (SIZE - 1)]; }
static bool isTranslated;
static void _StoreWord(uint32_t a,uint32_t d) {
    if (a >= RISC5_IO) { portSum = portSum * 33 + d + a;return; }
    a &= (SIZE - 1) & ~3;
    if (isTranslated) TRNStored(a);
    *(uint32_t *)(ram + a) = d;
}
static void _StoreByte(uint32_t a,uint8_t d) {
    if (a >= RISC5_IO) { portSum = portSum * 33 + d + a;return; }
    a &= SIZE - 1;
    if (isTranslated) TRNStored(a);
    ram[a] = d;
}

#define FETCH(a)            _Fetch(a)
#define LOADWORD(a)         _LoadWord(a)
#define LOADBYTE(a)         _LoadByte(a)
#define STOREWORD(a,d)      _StoreWord(a,d)
#define STOREBYTE(a,d)      _StoreByte(a,d)
#include "risc5_execute.h"

uint32_t MEMFetch(uint32_t a) { return _Fetch(a & RISC5_MASK); }
void MEMDo(RISC5 *s,uint32_t ir) { _Execute(s,ir); }

static void _Say(const RISC5 *s) {
    printf("%08X %08X %X %08X %06X ",(unsigned)s->r[1],(unsigned)s->h,(unsigned)(RISC5GetFlags(s) >> 28),(unsigned)s->r[15],(unsigned)s->pc);
}

static void _One(void) {
    unsigned ir,a,b,c,h,flags;
    while (scanf("%x %x %x %x %x %x",&ir,&a,&b,&c,&h,&flags) == 6) {
        RISC5 start = { 0 };
        for (int i = 0;i < RISC5_REGISTERS;i++) start.r[i] = 0x01010101 * i;
        start.r[1] = a;start.r[2] = b;start.r[3] = c;start.h = h;start.pc = CODE;
        RISC5SetFlags(&start,flags << 28);
        uint32_t *code = (uint32_t *)(ram + CODE);
        for (int i = 0;i < 64;i++) code[i] = 0xCF000000;                            // Never branch
        code[0] = ir;
        RISC5 s = start;
        isTranslated = false;
        _Step(&s);
        _Say(&s);
        isTranslated = true;
        TRNForget();
        s = start;s.clocks = 1;
        TRNRun(&s);                                                                 // A whole block, but the others do nothing
        if (s.pc > CODE && s.pc < CODE + 256) s.pc = CODE + 4;
        _Say(&s);
        printf("\n");
    }
}

// *******************************************************************************************
//
//                                      Programs of rubbish
//
// *******************************************************************************************

static uint64_t seed;
static uint32_t _Random(void) { seed ^= seed << 13;seed ^= seed >> 7;seed ^= seed << 17;return (uint32_t)(seed >> 16); }
static uint32_t _Below(uint32_t n) { return _Random() % n; }

static uint32_t _Number(void) {                                                     // Mostly ones that find something out
    static const uint32_t good[] = { 0,1,2,3,0xFFFFFFFF,0x7FFFFFFF,0x80000000,0x80000001,0x3F800000,0xBF800000,0x40490FDB,0x7F7FFFFF,0x00800000,0x4B00,0xFFFF };
    return _Below(3) ? _Random() : good[_Below(sizeof(good) / sizeof(good[0]))];
}

static uint32_t _Instruction(int at) {
    const uint32_t b = _Below(16) << 20,uv = _Below(4) << 28;
    const int kind = _Below(100);
    if (kind < 55) {                                                                // R12 to R14 are for addresses, and stay
        uint32_t op = _Below(100) < 85 ? _Below(10) : _Below(16);
        uint32_t d = (_Below(12) << 24) | b | (op << 16) | uv;
        if (_Below(2)) return d | 0x40000000 | (_Below(2) ? _Random() & 0xFFFF : _Below(2) ? _Below(40) : 0x10000 - _Below(40) - 1);
        return d | _Below(16);
    }
    if (kind < 80) {
        const uint32_t base = (12 + _Below(3)) << 20;
        const bool isStore = _Below(2);
        uint32_t offset = _Below(0x1000);
        if (_Below(12) == 0) offset = _Random() & 0xFFFFF;                          // Anywhere : ports, and code
        return 0x80000000 | (isStore ? 0x20000000 : 0) | (_Below(2) << 28) | ((isStore ? _Below(16) : _Below(12)) << 24) | (_Below(20) ? base : b) | offset;
    }
    if (kind < 82) return 0xC7000010 | _Below(0x40);                                // sti, cli, rti
    if (kind < 85) return 0xC7000000 | (_Below(2) << 28) | (_Below(4) ? 15 : _Below(16)); // b lnk
    const int to = (_Below(3) == 0) ? (int)_Below(WORDS) : at + (int)_Below(40) - 12;
    return 0xE0000000 | (_Below(4) ? 0 : 0x10000000) | (_Below(16) << 24) | ((uint32_t)(to - at - 1) & 0xFFFFFF);
}

static bool _IsSame(const RISC5 *a,const RISC5 *b) {
    return memcmp(a->r,b->r,sizeof(a->r)) == 0 && a->pc == b->pc && a->h == b->h && a->isEnabled == b->isEnabled &&
           a->isInside == b->isInside;
}

static int _Programs(int count) {
    static uint8_t first[SIZE],after[SIZE];
    uint64_t instructions = 0,clocks = 0;
    for (int n = 1;n <= count;n++) {
        seed = 0x9E3779B97F4A7C15ull * n;
        RISC5 t = { 0 };
        for (int i = 0;i < SIZE;i += 4) *(uint32_t *)(ram + i) = _Number();
        for (int i = 0;i < 512;i++) rom[i] = 0xE7000000 | ((CODE / 4 - (RISC5_ROM / 4 + i) - 1) & 0xFFFFFF); // Back to the program
        for (int i = 0;i < WORDS;i++) *(uint32_t *)(ram + CODE + i * 4) = _Instruction(i);
        for (int i = 0;i < RISC5_REGISTERS;i++) t.r[i] = _Number();
        t.r[12] = 0x4000 + _Below(0x1000);t.r[13] = 0x5000;t.r[14] = _Below(3) ? 0x6000 : 0xFFF000;t.r[15] = CODE + _Below(WORDS) * 4;
        t.pc = CODE;RISC5SetFlags(&t,_Random());
        RISC5 s = t;
        memcpy(first,ram,SIZE);
        TRNForget();
        for (int go = 0;go < ROUNDS;go++) {
            const int most = 1 + _Below(400);
            const uint32_t reads = portReads,sum = portSum;
            isTranslated = true;t.clocks = most;
            TRNRun(&t);
            const uint32_t readsAfter = portReads,sumAfter = portSum;
            memcpy(after,ram,SIZE);memcpy(ram,first,SIZE);
            isTranslated = false;portReads = reads;portSum = sum;
            const RISC5 before = s;
            s.clocks = most;
            while (s.clocks > t.clocks) { _Step(&s);instructions++; }
            clocks += most - t.clocks;
            if (s.clocks != t.clocks || !_IsSame(&s,&t) || portReads != readsAfter || portSum != sumAfter || memcmp(ram,after,SIZE) != 0) {
                printf("Program %d, go %d of %d clocks, from %06X : they aren't the same\n",n,go,most,(unsigned)before.pc);
                printf("clocks %d and %d, PC %06X and %06X, flags %X and %X, H %08X and %08X\n",(int)s.clocks,(int)t.clocks,(unsigned)s.pc,(unsigned)t.pc,
                       (unsigned)RISC5GetFlags(&s) >> 28,(unsigned)RISC5GetFlags(&t) >> 28,(unsigned)s.h,(unsigned)t.h);
                for (int i = 0;i < 16;i++) printf("R%-2d %08X %08X %s\n",i,(unsigned)s.r[i],(unsigned)t.r[i],s.r[i] == t.r[i] ? "" : "<");
                for (int i = 0;i < SIZE;i++) if (ram[i] != after[i]) { printf("%06X has %02X and %02X\n",i,ram[i],after[i]);break; }
                RISC5 again = before;
                memcpy(ram,first,SIZE);again.clocks = most;
                while (again.clocks > s.clocks) {
                    char text[80];
                    const uint32_t ir = MEMFetch(again.pc);
                    RISC5Disassemble(ir,again.pc,text,sizeof(text));
                    printf("%06X %08X %s\n",(unsigned)again.pc,(unsigned)ir,text);
                    _Step(&again);
                }
                return 1;
            }
            memcpy(first,ram,SIZE);
        }
    }
    printf("%llu instructions, %llu clocks\n",(unsigned long long)instructions,(unsigned long long)clocks);
    return 0;
}

int main(int argc,char *argv[]) {
    ram = calloc(1,SIZE + 4);
    if (!TRNInitialise(ram,SIZE)) return 1;
    if (argc > 1 && strcmp(argv[1],"one") == 0) { _One();return 0; }
    return _Programs((argc > 2) ? atoi(argv[2]) : 1000);
}
