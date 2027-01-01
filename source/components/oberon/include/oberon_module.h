// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_module.h
//      Purpose :   The computer of Project Oberon (2013) : a RISC5, 1MB, a screen, an SD card, and so on
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      MCH the machine, MEM its memory, VID the picture, INT the keyboard and mouse (its input), CRD the SD card,
//      SER the serial port, CLP the clipboard.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "risc5_module.h"

#define MCH_CLOCK           (25000000)                                              // The real one's
#define MCH_FRAMES          (60)                                                    // Pictures a second, here. (Its own had 70, but no program can tell)
#define MCH_FRAME_US        (1000000 / MCH_FRAMES)
#define MCH_MAX_SPEED       (16)

typedef struct {
    uint64_t busy;                                                                  // Microseconds, running it
    uint64_t clocks;                                                                // Ever
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, in microseconds. -1 : it isn't followed
} MCHSTATISTICS;

// oberon_machine.c
extern RISC5 cpu;
bool MCHInitialise(void);                                                           // Take the memory. false : there isn't enough
void MCHReset(bool isCold);                                                         // Off and on, or only its reset button : the memory stays
void MCHRunFrame(bool draw);
void MCHAdjustTurbo(int taken,int available);                                       // Microseconds : how long the last frame took, and may
int MCHGetTurbo(void);
void MCHSetTurbo(int on);
int MCHGetLEDs(void);                                                               // The eight on the board. They say how starting goes
int MCHGetSwitches(void);
void MCHSetSwitches(int bits);
#define SWITCH_INVERSE      (0x80)                                                  // The picture's
#define SWITCH_LINE         (1)                                                     // Start from the serial port, and not the disk
void MCHStep(void);                                                                 // One instruction, for the debugger
void MCHRunTo(int32_t clocks);                                                      // Run this many more, or a few over

// oberon_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 1 to 16 times real speed, or 0 flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // This many, then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);

// oberon_memory.c
#define MEM_REAL            (0x100000)                                              // 1MB
#define MEM_MOST            (8)                                                     // In MB
#define ROM_WORDS           (512)
extern uint8_t *memRAM;
extern uint32_t memSize;                                                            // With the screen, if that is above the rest
bool MEMInitialise(void);
void MEMPowerUp(void);                                                              // As it is when turned on, with the screen and size chosen
void MEMSetMegabytes(int n);                                                        // 1, 2, 4 or 8 : when it is next turned on
int MEMGetMegabytes(void);
bool MEMSetROM(const uint32_t *words);
uint8_t MEMPeek(uint32_t address);                                                  // Without any effect. The ROM is there too
uint32_t MEMPeekWord(uint32_t address);
void MEMPoke(uint32_t address,uint8_t d);
void MEMExecute(void);                                                              // Until cpu.clocks is gone
void MEMCheckScreen(void);                                                          // Is the picture where it was asked to be ?
void MEMStep(void);

// oberon_ports.c
uint32_t PRTRead(int port);                                                         // 0-15 : $FFFFC0, $FFFFC4 ...
void PRTWrite(int port,uint32_t d);
void PRTReset(void);
void PRTMillisecond(void);                                                          // Another has gone
uint32_t PRTGetMilliseconds(void);

// oberon_rom.c
void ROMLoad(void);
const uint8_t *ROMGetDisk(int *size);                                               // The disk that comes with this

// oberon_card.c
bool CRDInsert(const char *name);                                                   // A file on the storage : .dsk or .img. "" takes it out
const char *CRDWhere(void);
void CRDReset(void);
void CRDSelect(uint32_t control);                                                   // What is written to the SPI's control
uint32_t CRDExchange(uint32_t d);                                                   // Send a byte or a word, and get one
void CRDUpdate(void);                                                               // Each frame
void CRDWork(void);                                                                 // Write what waits : the other core's part
bool CRDHasFailed(void);                                                            // Something couldn't be written
bool CRDFlush(void);                                                                // Everything written is really on the storage
bool CRDIsBusy(void);                                                               // Something is still to be written
bool CRDNew(char *name,int size);                                                   // A new disk, as the one that comes with this
bool CRDMakeUsual(void);                                                            // The usual one, if there isn't one yet
#define CRD_USUAL           "/software/oberon/oberon.dsk"

// oberon_input.c
void INTReset(void);
uint32_t INTMouse(void);                                                            // As the machine reads it, with whether there is a key
uint8_t INTKey(void);                                                               // The next code from the keyboard
void INTUpdate(void);                                                               // Each frame : keys that repeat, and typing
void INTUSBKey(uint8_t code,bool isDown);
void INTType(const char *text);                                                     // Type this. "" stops it
int INTTypingLeft(void);
void INTMoveMouse(int dx,int dy);                                                   // Right, and down
void INTPlaceMouse(int x,int y);                                                    // From the top left of the picture
void INTGetMouse(int *x,int *y);
void INTSetButtons(int buttons);
#define MOUSE_RIGHT         (1)
#define MOUSE_MIDDLE        (2)
#define MOUSE_LEFT          (4)

// oberon_serial.c
void SERReset(void);
void SERUpdate(void);
uint32_t SERStatus(void);                                                           // 1 a byte has come, 2 one can be sent
uint8_t SERRead(void);
void SERWrite(uint8_t d);
void SERSetFast(bool on);                                                           // 115200, and not 19200

// oberon_clipboard.c
#define CLP_SIZE            (256 * 1024)
uint32_t CLPReadControl(void);                                                      // How much there is : the next reads are of it
void CLPWriteControl(uint32_t size);                                                // This much is coming
uint8_t CLPReadData(void);
void CLPWriteData(uint8_t d);
void CLPSet(const char *text,int size);                                             // From outside. Lines end with \n
int CLPGet(const char **text);                                                      // How long it is

// oberon_video.c
enum { SCREEN_FULL,SCREEN_REAL,SCREENS };                                           // 1280 x 720, or 1024 x 768
enum { SHOWN_EXACT,SHOWN_WHOLE,SHOWN_TALL,SHOWNS };                                 // 1024 x 768 : each dot is one, and it moves ; smaller ; or
                                                                                    // each is one, on a display of 1152 x 864
enum { COLOURS_REAL,COLOURS_PAPER,COLOURS_SOFT,COLOURS_GREEN,COLOURS };
#define VID_REAL_ADDRESS    (0xE7F00)                                               // Where 1024 x 768 is
#define VID_REAL_WIDTH      (1024)
#define VID_REAL_HEIGHT     (768)
bool VIDInitialise(void);
bool VIDDisplayIsRight(void);                                                       // false : what is wanted needs the display's other size
bool VIDChooseDisplay(void);                                                        // Give it that size. The board can only before it is started
void VIDFrame(void);                                                                // Draw what has changed
bool VIDReady(void);
bool VIDHasWorker(void);                                                            // The other core draws, and writes the disk
void VIDWake(void);                                                                 // It has something to do
void VIDRedraw(void);                                                               // All of it, next time
void VIDFlush(void);                                                                // Wait until it is drawn
void VIDSetPlace(uint32_t address,int width,int height);                            // Where in the memory it is
void VIDGetSize(int *width,int *height);                                            // What there is now
int VIDGetScreen(void);
void VIDSetScreen(int which);                                                       // When it is next turned on
int VIDGetShown(void);
void VIDSetShown(int which);
int VIDGetColours(void);
void VIDSetColours(int which);
void VIDToMachine(int *x,int *y);                                                   // From a place on the display, to one in its picture
bool VIDPixel(int x,int y);                                                         // From the top left
