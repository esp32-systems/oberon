// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_module.h
//      Purpose :   Wirth's RISC5 processor, of Project Oberon (2013)
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The processor is a state, and three things that change it :
//
//          risc5_execute.h     an interpreter, which a file includes after macros that say how to read and write
//          risc5_translate.c   makes the board's own instructions from the RISC5's, which is much quicker
//          risc5_float.c       division and floating point, used by both
//
//      Time is in clocks : one for each instruction, and more for memory, multiplying, dividing and floating point, as
//      in Wirth's Verilog.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define RISC5_REGISTERS (16)
#define RISC5_LINK      (15)                                                        // The register that a call puts the return address in
#define RISC5_MASK      (0xFFFFFF)                                                  // Addresses are 24 bits
#define RISC5_ROM       (0xFFC000)                                                  // Code from here up is in the ROM
#define RISC5_START     (0xFFE000)                                                  // Where it starts
#define RISC5_IO        (0xFFFFC0)                                                  // The last 64 bytes are the machine's

typedef struct {
    uint32_t r[RISC5_REGISTERS];
    uint32_t pc;                                                                    // In bytes
    uint32_t h;                                                                     // A product's high half, or a remainder
    int32_t nz;                                                                     // N and Z : the last result, so it is negative, or 0
    uint32_t c;                                                                     // C : 0 or 1
    uint32_t v;                                                                     // V : its top bit
    int32_t clocks;                                                                 // Left to run. It stops when there are none
    uint32_t savedPC,savedFlags;                                                    // From before an interrupt
    uint32_t isEnabled,isPending,isInside;                                          // Interrupts : allowed, wanted, and being handled
} RISC5;

//
//      What each takes, in clocks.
//
#define RISC5_CLOCKS_MEMORY     (2)
#define RISC5_CLOCKS_MULTIPLY   (34)
#define RISC5_CLOCKS_DIVIDE     (34)
#define RISC5_CLOCKS_ADD        (4)                                                 // Floating point, from here
#define RISC5_CLOCKS_FMULTIPLY  (26)
#define RISC5_CLOCKS_FDIVIDE    (27)

//
//      The instructions' names : the register ones, in the order of their numbers.
//
enum { OP_MOV,OP_LSL,OP_ASR,OP_ROR,OP_AND,OP_ANN,OP_IOR,OP_XOR,OP_ADD,OP_SUB,OP_MUL,OP_DIV,OP_FAD,OP_FSB,OP_FML,OP_FDV };

static inline bool RISC5IsN(const RISC5 *s) { return s->nz < 0; }
static inline bool RISC5IsZ(const RISC5 *s) { return s->nz == 0; }
static inline bool RISC5IsC(const RISC5 *s) { return s->c != 0; }
static inline bool RISC5IsV(const RISC5 *s) { return (int32_t)s->v < 0; }

uint32_t RISC5GetFlags(const RISC5 *s);                                             // N Z C V, in the top four bits
void RISC5SetFlags(RISC5 *s,uint32_t flags);
void RISC5Reset(RISC5 *s);                                                          // The registers stay as they are
bool RISC5TakeInterrupt(RISC5 *s);                                                  // If there is one, and it may be

uint32_t RISC5Divide(uint32_t x,uint32_t y,bool isUnsigned,uint32_t *remainder);
uint32_t RISC5FloatAdd(uint32_t x,uint32_t y,bool fromInteger,bool toInteger);      // FLT and FLOOR are additions
uint32_t RISC5FloatMultiply(uint32_t x,uint32_t y);
uint32_t RISC5FloatDivide(uint32_t x,uint32_t y);

int RISC5Disassemble(uint32_t instruction,uint32_t address,char *buffer,int size);  // In lower case. How long it is
