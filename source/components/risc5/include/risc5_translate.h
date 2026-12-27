// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_translate.h
//      Purpose :   Running the RISC5 by making the board's own instructions from its
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "risc5_module.h"

#define TRN_GRANULE         (6)                                                     // The memory is marked in pieces of 64 bytes

bool TRNInitialise(uint8_t *ram,uint32_t most);                                     // The memory, and the most there may be
void TRNSetSize(uint32_t size);                                                     // How much there is. It forgets everything
void TRNForget(void);                                                               // All that was made
void TRNRun(RISC5 *s);                                                              // Until its clocks are gone

extern uint8_t *trnMarks;                                                           // For each piece, if any of it was translated
void TRNStoredCode(uint32_t address);

static inline void TRNStored(uint32_t address) {                                    // Something is being written there
    if (trnMarks[address >> TRN_GRANULE]) TRNStoredCode(address);
}

typedef struct { uint32_t blocks,forgotten,bytes,most; } TRNSTATISTICS;             // Made, times all forgotten, and the room used
const TRNSTATISTICS *TRNGetStatistics(void);

//
//      On the PC it is only for testing : the board's instructions are run by a small emulator of them (rv32.c).
//
#ifdef RUNTIME
bool TRNIsOn(void);
void TRNSetOn(bool on);
#endif

//
//      What the machine must have : an instruction, from anywhere, and doing one.
//
uint32_t MEMFetch(uint32_t address);
void MEMDo(RISC5 *s,uint32_t instruction);
