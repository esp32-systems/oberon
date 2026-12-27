// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      rv32.h
//      Purpose :   A small RISC-V, to try the board's translated code on the PC
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>

#define RV_AREAS            (8)                                                     // Pieces of memory it can see, 0-7

uint32_t RVMap(int area,void *memory,uint32_t size);                                // Give it one : the address that it has there
uint32_t RVAddress(int area);
uint32_t RVFunction(uint32_t (*function)(void));                                    // An address which, if called, calls this
void RVCall(uint32_t address,uint32_t a0,uint32_t a1);                              // Call something there, and run until it returns
uint64_t RVInstructions(void);                                                      // How many it has done, ever
