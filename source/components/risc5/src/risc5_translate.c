// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_translate.c
//      Purpose :   Running the RISC5 by making the board's own instructions from its
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The board's CPU is a RISC-V, with 32 registers, so the RISC5's 16 can always be in its own. When the RISC5 gets to
//      code that hasn't been run before, a block of it (up to a branch that is always taken, or 32 instructions) is
//      translated, and kept. Most instructions become one or two. A branch to another block goes straight there.
//
//      The registers :
//
//          x8      What is in WORK, below              x26     N and Z : the last result, but see "Flags"
//          x9      The memory                          x27     C, 0 or 1
//          x10-25  R0 to R15                           x28     V, its top bit
//          x1 x5-7 For anything                        x29     Clocks left
//                                                      x30     The size of the memory
//                                                      x31     trnMarks
//
//      Clocks are taken off as each block is left, and looked at as each is started, so it runs a few more than were asked
//      for. The interpreter would have run just as many.
//
//      Flags. Every instruction that changes a register sets N and Z, and almost none are looked at. As N and Z always are
//      of the register that was last changed, they are only copied to x26 when a block is left, if the next might look. C
//      and V are only worked out if something will look before the next addition or subtraction, and a subtraction followed
//      by a branch, which is what a comparison is, is done as the RISC-V's own comparison.
//
//      Memory. An address that is in the memory is used at once. Any other is a port, or the memory again a megabyte up :
//      those, and dividing by a number that isn't more than 0, and floating point, are done by _Helper(), which has the
//      interpreter do that one instruction.
//
//      Code that changes. trnMarks has a byte for each 64 bytes of memory, which isn't 0 if any of them was translated (or
//      looked at to see what flags matter). A write there goes to _Helper(), and if the very word was, everything is
//      forgotten. It happens when a module is loaded where another was.
//      (A program that changes an instruction it is about to do, so that it looks at a flag which it didn't before, may see an
//      old one. The interpreter wouldn't. Nothing that a compiler makes does that.)
//
//      Each block starts with a test of the clocks. A block that hasn't been made yet is left for by three instructions, that
//      put its address in x5 and call "link". It is made, and the first of the three becomes a jump to it.
//
//      On the PC, "-translated" runs this by rv32.c, for testing. So addresses in the code are never the PC's : _HostXXX().
//

#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "common_module.h"
#include "risc5_translate.h"
#ifdef RUNTIME
#include "rv32.h"
#else
#include "esp_heap_caps.h"
#include "esp_cache.h"
#endif

#define CODE_WANTED         (192 * 1024)                                            // Bytes, on the chip if there is room
#define CODE_LEAST          (96 * 1024)
#define CODE_OUTSIDE        (512 * 1024)                                            // or in the PSRAM
#define CODE_ALIGN          (128)
#define BLOCK_MOST          (32)                                                    // Instructions in a block. (A branch reaches 4K)
#define BLOCK_ROOM          (6 * 1024)                                              // Bytes that the longest could need
#define FOUND               (2048)                                                  // Entries in the quick table, for returns and so on
#define BLOCKS              (16384)                                                 // and in the one that has them all
#define LOOK_AHEAD          (12)                                                    // Instructions, to see which flags matter

typedef struct { uint32_t word,code; } FOUNDENTRY;                                  // The PC / 4, and where its code is

typedef struct {
    RISC5 cpu;
    uint32_t ram,marks,size,found,helper;                                           // Where these are, for the code
    uint32_t from;                                                                  // The call that "link" was called by, or _Helper()
    uint32_t reason;                                                                // Why it stopped
} WORK;

enum { REASON_TIME,REASON_FIND,REASON_LINK,REASON_ONE,REASON_CHANGED };             // No clocks ; no block (LINK : make a jump to it) ; an
                                                                                    // instruction to be done here ; code was written over
static WORK *work;
static uint8_t *ram;
static uint32_t *code;                                                              // What has been made
static uint32_t codeWords,used,afterCommon;                                         // Its size, how much is, and where blocks start
static FOUNDENTRY *found,*blocks;
static uint32_t blockCount = 0,size = 0,mostMemory = 0;
uint8_t *trnMarks;
static uint32_t *words;                                                             // A bit for each word that was translated
static bool changed = false;                                                        // One of them has been written
static TRNSTATISTICS statistics;
static uint32_t atLeave,atLink,atDynamic,atSlow;                                    // The parts that every block uses

const TRNSTATISTICS *TRNGetStatistics(void) { statistics.bytes = used * 4;statistics.most = codeWords * 4;return &statistics; }

// *******************************************************************************************
//
//                                     The board, and the PC
//
// *******************************************************************************************

#ifdef RUNTIME

static bool isOn = false;
bool TRNIsOn(void) { return isOn; }
void TRNSetOn(bool on) { isOn = on;if (work != NULL) TRNForget(); }

static uint32_t _Helper(WORK *w);
static uint32_t _CallHelper(void) { return _Helper(work); }

static void *_Allocate(uint32_t bytes,bool isInside) { return calloc(1,bytes); }
static bool _AllocateCode(void) { codeWords = CODE_WANTED / 4;code = calloc(4,codeWords);return code != NULL; }
static void _SetPlaces(void) {
    work->ram = RVMap(1,ram,mostMemory);work->marks = RVMap(2,trnMarks,(mostMemory >> TRN_GRANULE) + 1);
    work->found = RVMap(3,found,FOUND * sizeof(FOUNDENTRY));RVMap(4,work,sizeof(WORK));RVMap(5,code,codeWords * 4);
    work->helper = RVFunction(_CallHelper);
}
static uint32_t _HostCode(uint32_t at) { return RVAddress(5) + at * 4; }
static uint32_t _CodeAt(uint32_t address) { return (address - RVAddress(5)) / 4; }
static void _Written(uint32_t at,uint32_t count) { }
static void _Enter(uint32_t address) { RVCall(_HostCode(0),RVAddress(4),address); }

#else

static void *_Allocate(uint32_t bytes,bool isInside) {
    void *p = isInside ? heap_caps_aligned_calloc(64,1,bytes,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL) : NULL;
    return (p != NULL) ? p : heap_caps_aligned_calloc(64,1,bytes,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
}
static bool _AllocateCode(void) {                                                   // (sdkconfig.defaults lets data be run.)
    uint32_t bytes = CODE_WANTED;
    while (bytes >= CODE_LEAST && (code = heap_caps_aligned_calloc(CODE_ALIGN,1,bytes,MALLOC_CAP_EXEC | MALLOC_CAP_INTERNAL)) == NULL) bytes -= 16 * 1024;
    if (code == NULL) {
        LOG("The code it makes is in the PSRAM");
        bytes = CODE_OUTSIDE;code = heap_caps_aligned_calloc(CODE_ALIGN,1,bytes,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    }
    codeWords = bytes / 4;
    return code != NULL;
}
static uint32_t _Helper(WORK *w);
static void _SetPlaces(void) {
    work->ram = (uint32_t)ram;work->marks = (uint32_t)trnMarks;work->found = (uint32_t)found;work->helper = (uint32_t)_Helper;
}
static inline uint32_t _HostCode(uint32_t at) { return (uint32_t)(code + at); }
static inline uint32_t _CodeAt(uint32_t address) { return (address - (uint32_t)code) / 4; }
static void _Written(uint32_t at,uint32_t count) {                                  // From the data's cache to the memory, and out of the code's
    const uint32_t first = _HostCode(at) & ~(CODE_ALIGN - 1),end = (_HostCode(at + count) + CODE_ALIGN - 1) & ~(CODE_ALIGN - 1);
    esp_cache_msync((void *)first,end - first,ESP_CACHE_MSYNC_FLAG_DIR_C2M);
    esp_cache_msync((void *)first,end - first,ESP_CACHE_MSYNC_FLAG_DIR_M2C | ESP_CACHE_MSYNC_FLAG_TYPE_INST);
}
static inline void _Enter(uint32_t address) { ((void (*)(WORK *,uint32_t))code)(work,address); }

#endif

// *******************************************************************************************
//
//                                  The RISC-V's instructions
//
// *******************************************************************************************

enum { X0 = 0,X1 = 1,SP = 2,T0 = 5,T1 = 6,T2 = 7,WORKS = 8,RAM = 9,A0 = 10,A1 = 11,NZ = 26,CARRY = 27,OVER = 28,CLOCKS = 29,SIZE = 30,MARKS = 31 };
#define G(n)                (10 + (n))                                              // Where a register of the RISC5 is

static inline void _Out(uint32_t d) { code[used++] = d; }
static void _R(uint32_t base,int d,int a,int b) { _Out(base | (d << 7) | (a << 15) | (b << 20)); }
static void _I(uint32_t base,int d,int a,int32_t n) { _Out(base | (d << 7) | (a << 15) | ((uint32_t)n << 20)); }
static void _S(uint32_t base,int b,int a,int32_t n) {
    _Out(base | (((uint32_t)n & 31) << 7) | (a << 15) | (b << 20) | ((((uint32_t)n >> 5) & 127) << 25));
}
static uint32_t _BranchBits(int32_t n) {
    const uint32_t u = (uint32_t)n;
    return (((u >> 11) & 1) << 7) | (((u >> 1) & 15) << 8) | (((u >> 5) & 63) << 25) | (((u >> 12) & 1) << 31);
}
static uint32_t _JumpBits(int32_t n) {
    const uint32_t u = (uint32_t)n;
    return (((u >> 12) & 255) << 12) | (((u >> 11) & 1) << 20) | (((u >> 1) & 1023) << 21) | (((u >> 20) & 1) << 31);
}

#define ADD(d,a,b)          _R(0x00000033,d,a,b)
#define SUB(d,a,b)          _R(0x40000033,d,a,b)
#define SLL(d,a,b)          _R(0x00001033,d,a,b)
#define SLT(d,a,b)          _R(0x00002033,d,a,b)
#define SLTU(d,a,b)         _R(0x00003033,d,a,b)
#define XOR(d,a,b)          _R(0x00004033,d,a,b)
#define SRL(d,a,b)          _R(0x00005033,d,a,b)
#define SRA(d,a,b)          _R(0x40005033,d,a,b)
#define OR(d,a,b)           _R(0x00006033,d,a,b)
#define AND(d,a,b)          _R(0x00007033,d,a,b)
#define MUL(d,a,b)          _R(0x02000033,d,a,b)
#define MULH(d,a,b)         _R(0x02001033,d,a,b)
#define MULHSU(d,a,b)       _R(0x02002033,d,a,b)                                    // a signed, b not
#define DIV(d,a,b)          _R(0x02004033,d,a,b)
#define DIVU(d,a,b)         _R(0x02005033,d,a,b)
#define ADDI(d,a,n)         _I(0x00000013,d,a,n)
#define XORI(d,a,n)         _I(0x00004013,d,a,n)
#define ORI(d,a,n)          _I(0x00006013,d,a,n)
#define ANDI(d,a,n)         _I(0x00007013,d,a,n)
#define SLLI(d,a,n)         _I(0x00001013,d,a,n)
#define SRLI(d,a,n)         _I(0x00005013,d,a,n)
#define SRAI(d,a,n)         _I(0x00005013,d,a,(n) | 0x400)
#define LW(d,a,n)           _I(0x00002003,d,a,n)
#define LBU(d,a,n)          _I(0x00004003,d,a,n)
#define JALR(d,a,n)         _I(0x00000067,d,a,n)
#define SW(b,a,n)           _S(0x00002023,b,a,n)
#define SB(b,a,n)           _S(0x00000023,b,a,n)
#define BEQ                 (0x00000063)                                            // These, for _Branch()
#define BNE                 (0x00001063)
#define BLT                 (0x00004063)
#define BGE                 (0x00005063)
#define BGEU                (0x00007063)
#define MV(d,a)             ADDI(d,a,0)

static inline bool _IsShort(int32_t n) { return n >= -2048 && n < 2048; }

static void _Load(int d,uint32_t n) {                                               // d := n
    const uint32_t high = (n + 0x800) & 0xFFFFF000;
    if (high == 0) { ADDI(d,X0,(int32_t)n);return; }
    _Out(0x37 | (d << 7) | high);
    if (n != high) ADDI(d,d,(int32_t)(n - high));
}
static void _Jump(int link,uint32_t to) { _Out(0x6F | (link << 7) | _JumpBits(((int32_t)to - (int32_t)used) * 4)); }

//
//      A branch to something that isn't made yet : where it is, to be put right.
//
static uint32_t _Branch(uint32_t what,int a,int b) { _Out(what | (a << 15) | (b << 20));return used - 1; }
static void _Land(uint32_t from) { code[from] |= _BranchBits((int32_t)(used - from) * 4); }

// *******************************************************************************************
//
//                              What every block uses, made once
//
// *******************************************************************************************

#define IN_CPU(f)           ((int)(offsetof(WORK,cpu) + offsetof(RISC5,f)))
#define IN_WORK(f)          ((int)offsetof(WORK,f))
#define FRAME               (64)

static void _Registers(bool save) {                                                 // To WORK, or from it
    static const struct { int x,at; } others[] = { { NZ,IN_CPU(nz) },{ CARRY,IN_CPU(c) },{ OVER,IN_CPU(v) },{ CLOCKS,IN_CPU(clocks) } };
    for (int i = 0;i < RISC5_REGISTERS;i++) if (save) SW(G(i),WORKS,IN_CPU(r) + i * 4); else LW(G(i),WORKS,IN_CPU(r) + i * 4);
    for (int i = 0;i < 4;i++) if (save) SW(others[i].x,WORKS,others[i].at); else LW(others[i].x,WORKS,others[i].at);
    if (!save) { LW(RAM,WORKS,IN_WORK(ram));LW(SIZE,WORKS,IN_WORK(size));LW(MARKS,WORKS,IN_WORK(marks)); }
}

static void _MakeCommon(void) {
    static const uint8_t kept[] = { 1,8,9,18,19,20,21,22,23,24,25,26,27 };          // What a function has to keep
    used = 0;
    ADDI(SP,SP,-FRAME);                                                             // Going in : what WORK is, and where to go
    for (unsigned i = 0;i < sizeof(kept);i++) SW(kept[i],SP,i * 4);
    MV(WORKS,A0);MV(T1,A1);
    _Registers(false);
    JALR(X0,T1,0);

    atLeave = used;                                                                 // Coming out : x5 is the PC, and x6 why
    SW(T0,WORKS,IN_CPU(pc));SW(T1,WORKS,IN_WORK(reason));
    _Registers(true);
    const uint32_t out = used;
    for (unsigned i = 0;i < sizeof(kept);i++) LW(kept[i],SP,i * 4);
    ADDI(SP,SP,FRAME);
    JALR(X0,X1,0);

    atLink = used;                                                                  // To a block that isn't made
    SW(X1,WORKS,IN_WORK(from));_Load(T1,REASON_LINK);_Jump(X0,atLeave);

    atDynamic = used;                                                               // To wherever x5 is
    SLLI(T0,T0,8);SRLI(T0,T0,10);                                                   // 24 bits of it, / 4
    LW(T1,WORKS,IN_WORK(found));
    ANDI(T2,T0,FOUND - 1);SLLI(T2,T2,3);ADD(T1,T1,T2);
    LW(T2,T1,0);
    const uint32_t missed = _Branch(BNE,T2,T0);
    LW(T1,T1,4);JALR(X0,T1,0);
    _Land(missed);
    SLLI(T0,T0,2);_Load(T1,REASON_FIND);_Jump(X0,atLeave);

    atSlow = used;                                                                  // An instruction for _Helper()
    SW(X1,WORKS,IN_WORK(from));
    _Registers(true);
    MV(A0,WORKS);LW(T1,WORKS,IN_WORK(helper));JALR(X1,T1,0);
    const uint32_t stop = _Branch(BNE,A0,X0);
    _Registers(false);
    LW(X1,WORKS,IN_WORK(from));JALR(X0,X1,8);                                       // Two words are after the call
    _Land(stop);
    _Jump(X0,out);
    afterCommon = used;
    _Written(0,used);
}

/**
 * @brief      Do the instruction after the call, by the interpreter.
 *
 *             After the call are two words : where the instruction is, with the register that N and Z are of in the top 8 bits
 *             (16 is x26, so what was saved), and the clocks of the block so far, with this one's.
 *
 * @return     1 if it has to stop : code was changed.
 */
static uint32_t _Helper(WORK *w) {
    const uint32_t *after = code + _CodeAt(w->from);
    const uint32_t pc = after[0] & RISC5_MASK,flagged = after[0] >> 24;
    const int32_t clocks = w->cpu.clocks,nz = w->cpu.nz;
    const uint32_t ir = MEMFetch(pc);
    if (flagged < RISC5_REGISTERS) w->cpu.nz = (int32_t)w->cpu.r[flagged];
    w->cpu.pc = (pc + 4) & RISC5_MASK;
    MEMDo(&w->cpu,ir);
    w->cpu.clocks = clocks;
    if (!changed) { w->cpu.nz = nz;return 0; }                                      // (N and Z are of a register again.)
    w->cpu.clocks -= (int32_t)after[1];
    w->reason = REASON_CHANGED;
    return 1;
}

// *******************************************************************************************
//
//                                 What is known, and forgetting it
//
// *******************************************************************************************

void TRNForget(void) {
    memset(found,0xFF,FOUND * sizeof(FOUNDENTRY));
    memset(blocks,0xFF,BLOCKS * sizeof(FOUNDENTRY));
    memset(trnMarks,0,(size >> TRN_GRANULE) + 1);
    memset(words,0,(size >> 5) + 4);
    blockCount = 0;changed = false;used = afterCommon;
    statistics.forgotten++;
}

void TRNSetSize(uint32_t n) { size = n;work->size = n;TRNForget(); }

void TRNStoredCode(uint32_t address) {
    if (words[address >> 7] & (1u << ((address >> 2) & 31))) changed = true;
}

static void _Mark(uint32_t pc) {
    if (pc >= size) return;                                                         // (The ROM)
    trnMarks[pc >> TRN_GRANULE] = 1;
    words[pc >> 7] |= 1u << ((pc >> 2) & 31);
}

static uint32_t _BlockAt(uint32_t pc) {                                             // Which entry it is, or could be, in blocks
    uint32_t n = (pc >> 2) * 0x9E3779B1u >> 18;                                     // (14 bits)
    while (blocks[n].word != 0xFFFFFFFF && blocks[n].word != pc >> 2) n = (n + 1) % BLOCKS;
    return n;
}

static bool _CanBeCode(uint32_t pc) { return pc < size || (pc >= RISC5_ROM && pc <= RISC5_MASK); }

// *******************************************************************************************
//
//                                    Which flags matter
//
// *******************************************************************************************

#define FLAG_NZ             (1)
#define FLAG_C              (2)
#define FLAG_V              (4)
#define FLAGS_ALL           (7)

static const uint8_t conditionUses[8] = { FLAG_NZ,FLAG_NZ,FLAG_C,FLAG_V,FLAG_C | FLAG_NZ,FLAG_NZ | FLAG_V,FLAG_NZ | FLAG_V,0 };

static inline bool _IsBranch(uint32_t ir) { return (ir >> 30) == 3; }
static inline bool _IsOdd(uint32_t ir) { return (ir >> 28) == 12 && (ir & 0x30) != 0; } // RTI, STI and CLI
static inline bool _IsAlways(uint32_t ir) { return ((ir >> 24) & 15) == 7; }
static inline bool _IsNever(uint32_t ir) { return ((ir >> 24) & 15) == 15; }
static inline uint32_t _Target(uint32_t pc,uint32_t ir) { return (pc + 4 + ((uint32_t)((int32_t)(ir << 8) >> 8) << 2)) & (RISC5_MASK & ~3); }

static uint32_t _Uses(uint32_t ir) {                                                // The flags that an instruction looks at
    if (_IsBranch(ir)) return _IsOdd(ir) ? FLAGS_ALL : conditionUses[(ir >> 24) & 7];
    if ((ir & 0x80000000) != 0 || (ir & 0x20000000) == 0) return 0;
    const int op = (ir >> 16) & 15;
    if (op == OP_MOV) return ((ir & 0x50000000) == 0x10000000) ? FLAGS_ALL : 0;
    return (op == OP_ADD || op == OP_SUB) ? FLAG_C : 0;
}
static uint32_t _Changes(uint32_t ir) {                                             // and that it always changes
    if ((ir & 0x80000000) == 0) return (((ir >> 16) & 14) == OP_ADD) ? FLAGS_ALL : FLAG_NZ;
    if (_IsBranch(ir)) return (_IsAlways(ir) && (ir & 0x10000000)) ? FLAG_NZ : 0;
    return (ir & 0x20000000) ? 0 : FLAG_NZ;
}

/**
 * @brief      Which flags might be looked at, by what is from here on, before they are changed.
 */
static uint32_t _Matter(uint32_t pc,int depth) {
    uint32_t unknown = FLAGS_ALL,matter = 0;
    for (int i = 0;i < LOOK_AHEAD && unknown != 0;i++) {
        if (!_CanBeCode(pc)) return matter | unknown;
        const uint32_t ir = MEMFetch(pc);
        _Mark(pc);
        const uint32_t uses = _Uses(ir) & unknown;
        matter |= uses;unknown &= ~uses;
        unknown &= ~_Changes(ir);
        if (_IsBranch(ir) && !_IsNever(ir)) {
            const bool isStatic = (ir & 0x20000000) != 0;
            if (_IsOdd(ir) || (!isStatic && _IsAlways(ir))) return matter | unknown;
            if (_IsAlways(ir)) { pc = _Target(pc,ir);continue; }
            if (depth == 0 || !isStatic) return matter | unknown;
            return matter | (unknown & (_Matter(_Target(pc,ir),depth - 1) | _Matter(pc + 4,depth - 1)));
        }
        pc += 4;
    }
    return matter | unknown;
}

// *******************************************************************************************
//
//                                         A block
//
// *******************************************************************************************

typedef struct {
    uint32_t branch,branch2;                                                        // What comes here. 0 : there isn't a second
    uint32_t back;                                                                  // Where to go afterwards, for an instruction for _Helper()
    uint32_t pc,ir;
    int32_t clocks;
    uint8_t flagged;                                                                // The register N and Z are of
    bool isBranch;                                                                  // A branch that is taken
} LATER;

static LATER later[BLOCK_MOST + 1];
static int laterCount;
static int flagged;                                                                 // Now
static int32_t clocks;

static inline int _FlagRegister(void) { return (flagged < RISC5_REGISTERS) ? G(flagged) : NZ; }

static void _CallSlow(uint32_t pc) {
    _Jump(X1,atSlow);
    _Out(pc | ((uint32_t)flagged << 24));
    _Out((uint32_t)clocks);
}

static LATER *_Later(uint32_t branch,uint32_t pc,uint32_t ir,bool isBranch) {
    LATER *l = &later[laterCount++];
    *l = (LATER){ .branch = branch,.pc = pc,.ir = ir,.clocks = clocks,.flagged = (uint8_t)flagged,.isBranch = isBranch };
    return l;
}

/**
 * @brief      Leave the block, for an address that is known.
 */
static void _Leave(uint32_t to) {
    if (flagged < RISC5_REGISTERS && (_Matter(to,2) & FLAG_NZ)) MV(NZ,G(flagged));
    ADDI(CLOCKS,CLOCKS,-clocks);
    const uint32_t n = _BlockAt(to);
    if (blocks[n].word == to >> 2) { _Jump(X0,blocks[n].code);return; }
    _Out(0x37 | (T0 << 7) | ((to + 0x800) & 0xFFFFF000));                           // Always three, as they are to be changed
    ADDI(T0,T0,(int32_t)(to - ((to + 0x800) & 0xFFFFF000)));
    _Jump(X1,atLink);
}

static void _Go(uint32_t pc,uint32_t ir) {                                          // A branch that is taken
    if (ir & 0x20000000) {
        if (ir & 0x10000000) { _Load(G(RISC5_LINK),pc + 4);flagged = RISC5_LINK; }
        _Leave(_Target(pc,ir));
        return;
    }
    MV(T0,G(ir & 15));
    if (ir & 0x10000000) { _Load(G(RISC5_LINK),pc + 4);flagged = RISC5_LINK; }
    if (flagged < RISC5_REGISTERS) MV(NZ,G(flagged));
    ADDI(CLOCKS,CLOCKS,-clocks);
    _Jump(X0,atDynamic);
}

static void _Memory(uint32_t pc,uint32_t ir) {
    const int a = G((ir >> 24) & 15),b = G((ir >> 20) & 15);
    const int32_t offset = (int32_t)(ir << 12) >> 12;
    const bool isStore = (ir & 0x20000000) != 0,isByte = (ir & 0x10000000) != 0;
    int at = T0;
    if (offset == 0) at = b;
    else if (_IsShort(offset)) ADDI(T0,b,offset);
    else { _Load(T0,(uint32_t)offset);ADD(T0,T0,b); }
    LATER *l = _Later(_Branch(BGEU,at,SIZE),pc,ir,false);
    if (isStore) {
        SRLI(T1,at,TRN_GRANULE);ADD(T1,T1,MARKS);LBU(T1,T1,0);
        l->branch2 = _Branch(BNE,T1,X0);
    }
    if (!isByte) { ANDI(T0,at,-4);at = T0; }
    ADD(T0,at,RAM);
    if (isStore) { if (isByte) SB(a,T0,0); else SW(a,T0,0); } else { if (isByte) LBU(a,T0,0); else LW(a,T0,0); }
    l->back = used;
    if (!isStore) flagged = (ir >> 24) & 15;
}

/**
 * @brief      Adding and subtracting.
 *
 * @param[in]  c        The register that has the second number, if isShort is false
 * @param[in]  n        Or it, if it is
 * @param[in]  matter   The flags to be worked out
 * @param[in]  compare  The condition of a branch that follows a subtraction, to be answered in x7. -1 : there isn't one
 */
static void _AddSubtract(bool isSubtract,bool withCarry,int a,int b,int c,int32_t n,bool isShort,uint32_t matter,int compare) {
    const bool needsRegister = withCarry || (matter & (FLAG_C | FLAG_V)) != 0 || compare >= 0 || (isSubtract && n == -2048);
    if (isShort && !needsRegister) { ADDI(a,b,isSubtract ? -n : n);return; }
    if (isShort) { if (n == 0) c = X0; else { c = T1;ADDI(T1,X0,n); } }
    if (withCarry) {                                                                // The carry of each half
        if (isSubtract) { SLTU(X1,b,c);SUB(T0,b,c);SLTU(T2,T0,CARRY);SUB(T0,T0,CARRY); }
        else { ADD(T0,b,c);SLTU(X1,T0,b);ADD(T0,T0,CARRY);SLTU(T2,T0,CARRY); }
        OR(CARRY,X1,T2);
        XOR(OVER,b,isSubtract ? c : T0);XOR(X1,isSubtract ? b : c,T0);AND(OVER,OVER,X1);
        MV(a,T0);
        return;
    }
    switch (compare) {
        case 2: SLTU(T2,b,c);break;                                                 // CS
        case 4: SLTU(T2,c,b);break;                                                 // LS : not this
        case 5: SLT(T2,b,c);break;                                                  // LT
        case 6: SLT(T2,c,b);break;                                                  // LE : not this
    }
    if ((matter & (FLAG_C | FLAG_V)) == 0) { if (isSubtract) SUB(a,b,c); else ADD(a,b,c);return; }
    if (isSubtract) SUB(T0,b,c); else ADD(T0,b,c);
    if (matter & FLAG_C) { if (isSubtract) SLTU(CARRY,b,c); else SLTU(CARRY,T0,b); }
    if (matter & FLAG_V) { XOR(OVER,b,isSubtract ? c : T0);XOR(X1,isSubtract ? b : c,T0);AND(OVER,OVER,X1); }
    MV(a,T0);
}

static void _Divide(uint32_t pc,uint32_t ir,int a,int b,int c) {                    // c has been found to be more than 0
    if (ir & 0x20000000) { DIVU(T0,b,c);MUL(T2,T0,c);SUB(T2,b,T2); }
    else {
        DIV(T0,b,c);MUL(T2,T0,c);SUB(T2,b,T2);
        const uint32_t positive = _Branch(BGE,T2,X0);
        ADDI(T0,T0,-1);ADD(T2,T2,c);
        _Land(positive);
    }
    MV(a,T0);SW(T2,WORKS,IN_CPU(h));
}

/**
 * @brief      An instruction that only has registers.
 */
static void _Operate(uint32_t pc,uint32_t ir,uint32_t matter,int compare) {
    const int op = (ir >> 16) & 15,a = G((ir >> 24) & 15),b = G((ir >> 20) & 15);
    const bool q = (ir & 0x40000000) != 0,u = (ir & 0x20000000) != 0,v = (ir & 0x10000000) != 0;
    int32_t n = (int32_t)((ir & 0xFFFF) | (v ? 0xFFFF0000 : 0));
    int c = G(ir & 15);
    bool isShort = q && _IsShort(n);
    if (op >= OP_FAD) { _CallSlow(pc);return; }
    switch (op) {
        case OP_MOV:
            if (q) _Load(a,u ? ir << 16 : (uint32_t)n);
            else if (!u) { if (a != c) MV(a,c); }
            else if (!v) LW(a,WORKS,IN_CPU(h));
            else _CallSlow(pc);
            return;
        case OP_LSL:
            if (q) SLLI(a,b,n & 31); else SLL(a,b,c);
            return;
        case OP_ASR:
            if (q) SRAI(a,b,n & 31); else SRA(a,b,c);
            return;
        case OP_ROR:
            if (q && (n & 31) == 0) { if (a != b) MV(a,b);return; }
            if (q) { SRLI(T0,b,n & 31);SLLI(T1,b,32 - (n & 31)); }
            else { SRL(T0,b,c);SUB(T1,X0,c);SLL(T1,b,T1); }
            OR(a,T0,T1);
            return;
        case OP_ANN:
            if (!q) { XORI(T0,c,-1);AND(a,b,T0);return; }
            n = ~n;isShort = _IsShort(n);
            break;
        case OP_DIV:
            if (q && n <= 0) { _CallSlow(pc);return; }
            break;
    }
    if (q && !isShort) { c = T1;_Load(T1,(uint32_t)n); }
    switch (op) {
        case OP_AND: case OP_ANN: if (isShort) ANDI(a,b,n); else AND(a,b,c);break;
        case OP_IOR: if (isShort) ORI(a,b,n); else OR(a,b,c);break;
        case OP_XOR: if (isShort) XORI(a,b,n); else XOR(a,b,c);break;
        case OP_ADD: case OP_SUB: _AddSubtract(op == OP_SUB,u,a,b,c,n,isShort,matter,compare);break;
        case OP_MUL:
            if (isShort) { c = T1;ADDI(T1,X0,n); }
            if (u) MULHSU(T0,c,b); else MULH(T0,b,c);
            MUL(a,b,c);SW(T0,WORKS,IN_CPU(h));
            break;
        case OP_DIV: {
            LATER *l = NULL;
            if (isShort) { c = T1;ADDI(T1,X0,n); }
            if (!q) l = _Later(_Branch(BGE,X0,c),pc,ir,false);
            _Divide(pc,ir,a,b,c);
            if (l != NULL) l->back = used;
            break;
        }
    }
}

static int32_t _Clocks(uint32_t ir) {
    if (ir & 0x80000000) return (ir & 0x40000000) ? 1 : RISC5_CLOCKS_MEMORY;
    switch ((ir >> 16) & 15) {
        case OP_MUL:    return RISC5_CLOCKS_MULTIPLY;
        case OP_DIV:    return RISC5_CLOCKS_DIVIDE;
        case OP_FAD: case OP_FSB: return RISC5_CLOCKS_ADD;
        case OP_FML:    return RISC5_CLOCKS_FMULTIPLY;
        case OP_FDV:    return RISC5_CLOCKS_FDIVIDE;
    }
    return 1;
}

//
//      A comparison : a subtraction, and then a branch that wants C, or whether one number is less.
//
static inline bool _IsCompared(uint32_t subtract,uint32_t branch) {
    if ((subtract & 0xA0000000) != 0 || ((subtract >> 16) & 15) != OP_SUB || !_IsBranch(branch) || _IsOdd(branch)) return false;
    const int condition = (branch >> 24) & 7;
    return condition == 2 || (condition >= 4 && condition <= 6);
}

/**
 * @brief      Make the block that starts here.
 *
 * @return     Where it is, in code.
 */
static uint32_t _Make(uint32_t pc) {
    static uint32_t ir[BLOCK_MOST + 1];
    uint8_t matter[BLOCK_MOST];
    if (used + BLOCK_ROOM / 4 > codeWords || blockCount >= BLOCKS / 2) TRNForget();
    const uint32_t start = pc,at = used;
    int count = 0;
    bool isOpen = true;                                                             // It goes on, past the end
    while (count < BLOCK_MOST && _CanBeCode(pc)) {
        const uint32_t i = MEMFetch(pc);
        _Mark(pc);
        if (_IsBranch(i) && _IsOdd(i)) break;
        ir[count++] = i;pc += 4;
        if (_IsBranch(i) && _IsAlways(i)) { isOpen = false;break; }
    }
    ir[count] = 0;
    uint32_t next = isOpen ? _Matter(pc,2) : (ir[count-1] & 0x20000000) ? _Matter(_Target(pc - 4,ir[count-1]),2) : FLAGS_ALL;
    for (int i = count - 1;i >= 0;i--) {                                            // Which flags matter after each
        const bool isTaken = _IsBranch(ir[i]) && !_IsAlways(ir[i]) && !_IsNever(ir[i]);
        if (isTaken) next |= (ir[i] & 0x20000000) ? _Matter(_Target(start + i * 4,ir[i]),2) : FLAGS_ALL;
        matter[i] = (uint8_t)next;
        next &= ~_Changes(ir[i]);
        if (i == 0 || !_IsCompared(ir[i-1],ir[i])) next |= _Uses(ir[i]);
    }

    blocks[_BlockAt(start)] = (FOUNDENTRY){ start >> 2,at };blockCount++;statistics.blocks++;
    const uint32_t noTime = _Branch(BGE,X0,CLOCKS);
    laterCount = 0;clocks = 0;flagged = RISC5_REGISTERS;
    for (int i = 0;i < count;i++) {
        const uint32_t here = start + i * 4,d = ir[i];
        clocks += _Clocks(d);
        if ((d & 0x80000000) == 0) {
            const int compare = _IsCompared(d,ir[i+1]) ? (ir[i+1] >> 24) & 7 : -1;
            _Operate(here,d,matter[i],compare);
            flagged = (d >> 24) & 15;
        } else if ((d & 0x40000000) == 0) _Memory(here,d);
        else if (_IsAlways(d)) _Go(here,d);
        else if (!_IsNever(d)) {
            const bool isNot = (d & 0x08000000) != 0;
            const int condition = (d >> 24) & 7,nz = _FlagRegister();
            uint32_t from = 0;
            if (i > 0 && _IsCompared(ir[i-1],d)) {                                  // x7 has the answer, for LS and LE the opposite
                const bool isOn = (condition == 2 || condition == 5) != isNot;
                from = _Branch(isOn ? BNE : BEQ,T2,X0);
            } else switch (condition) {
                case 0: from = _Branch(isNot ? BGE : BLT,nz,X0);break;
                case 1: from = _Branch(isNot ? BNE : BEQ,nz,X0);break;
                case 2: from = _Branch(isNot ? BEQ : BNE,CARRY,X0);break;
                case 3: from = _Branch(isNot ? BGE : BLT,OVER,X0);break;
                case 4:                                                             // C or Z : x7 is 0 if it is neither
                    _I(0x00003013,T2,nz,1);OR(T2,T2,CARRY);                         // (sltiu : 1 if it is 0)
                    from = _Branch(isNot ? BEQ : BNE,T2,X0);
                    break;
                case 5: XOR(T2,nz,OVER);from = _Branch(isNot ? BGE : BLT,T2,X0);break;
                case 6:
                    XOR(T2,nz,OVER);SRLI(T2,T2,31);_I(0x00003013,T0,nz,1);OR(T2,T2,T0);
                    from = _Branch(isNot ? BEQ : BNE,T2,X0);
                    break;
            }
            _Later(from,here,d,true);
        }
    }
    if (isOpen && count > 0) _Leave(pc & RISC5_MASK);
    if (count == 0) {                                                               // One that is only for the interpreter
        _Load(T0,start);_Load(T1,REASON_ONE);_Jump(X0,atLeave);
    }
    for (int i = 0;i < laterCount;i++) {                                            // What was put off
        const LATER *l = &later[i];
        _Land(l->branch);if (l->branch2 != 0) _Land(l->branch2);
        flagged = l->flagged;clocks = l->clocks;
        if (l->isBranch) _Go(l->pc,l->ir);
        else { _CallSlow(l->pc);_Jump(X0,l->back); }
    }
    _Land(noTime);
    _Load(T0,start);_Load(T1,REASON_TIME);_Jump(X0,atLeave);
    _Written(at,used - at);
    return at;
}

// *******************************************************************************************
//
//                                         Running
//
// *******************************************************************************************

bool TRNInitialise(uint8_t *memory,uint32_t most) {
    ram = memory;mostMemory = most;size = most;
    work = _Allocate(sizeof(WORK),true);
    found = _Allocate(FOUND * sizeof(FOUNDENTRY),true);
    trnMarks = _Allocate((most >> TRN_GRANULE) + 1,false);
    words = _Allocate((most >> 5) + 4,false);
    blocks = _Allocate(BLOCKS * sizeof(FOUNDENTRY),false);
    if (work == NULL || found == NULL || trnMarks == NULL || words == NULL || blocks == NULL || !_AllocateCode()) return false;
    _SetPlaces();
    _MakeCommon();
    TRNSetSize(most);
    return true;
}

void TRNRun(RISC5 *s) {
    if (changed) TRNForget();                                                       // (Something else wrote there.)
    work->cpu = *s;
    uint32_t link = 0;                                                              // A call to be made a jump, + 1
    while (work->cpu.clocks > 0) {
        const uint32_t pc = work->cpu.pc;
        if (!_CanBeCode(pc)) {
            const uint32_t ir = MEMFetch(pc);
            work->cpu.pc = (pc + 4) & RISC5_MASK;
            MEMDo(&work->cpu,ir);
            if (changed) TRNForget();
            link = 0;
            continue;
        }
        const uint32_t n = _BlockAt(pc),before = statistics.forgotten;
        const uint32_t at = (blocks[n].word == pc >> 2) ? blocks[n].code : _Make(pc);
        if (link != 0 && before == statistics.forgotten) {
            code[link - 1] = 0x6F | _JumpBits(((int32_t)at - (int32_t)(link - 1)) * 4);
            _Written(link - 1,1);
        }
        link = 0;
        found[(pc >> 2) & (FOUND - 1)] = (FOUNDENTRY){ pc >> 2,_HostCode(at) };
        _Enter(_HostCode(at));
        if (work->reason == REASON_LINK) link = _CodeAt(work->from) - 3 + 1;        // The first of the three
        if (work->reason == REASON_ONE) {
            const uint32_t ir = MEMFetch(work->cpu.pc);
            work->cpu.pc = (work->cpu.pc + 4) & RISC5_MASK;
            MEMDo(&work->cpu,ir);
        }
        if (changed) TRNForget();
    }
    *s = work->cpu;
}
