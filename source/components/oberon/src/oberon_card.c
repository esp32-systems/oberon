// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_card.c
//      Purpose :   The SD card, which is a file on the storage
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The card is on the SPI, and knows the commands that Oberon and the ROM use : 0, 8, 55, 41, 58 and 16 to start it, 17 to
//      read a block and 24 to write one. A block is 512 bytes, and its address is its number.
//
//      Oberon's files start at block $80002 (half of a sector, which is 1K). There are two sorts of file :
//
//          .dsk        Starts there. It gets longer as the disk is used
//          .img        A whole card, as is made for the real machine
//
//      On the board, what is written goes in a queue, and is written to the real card by the other core, in the same order.
//      What is read is kept, 4K at a time. Reading something that isn't kept waits until the queue is empty, so it can't be
//      older than what was written.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "oberon_module.h"

#define BLOCK               (512)
#define FILES_START         (0x80002)                                               // The block that a .dsk starts at
#define FILES_MARK          (0x9B1EA38D)                                            // What the root of the directory starts with
#define BLOCKS_MOST         (0x20000)                                               // Of a .dsk : Oberon can have 64MB
#define PIECE               (4096)                                                  // Read this much at once
#define PIECES              (512)                                                   // and keep this many. A power of 2
#define QUEUE               (512)                                                   // Blocks. A power of 2
#define IDLE_FRAMES         (20)                                                    // Not written to for this long : make sure of it
#define SELECTED(c)         (((c) & 3) == 1)                                        // Bit 0 is the card, and bit 1 the network
#define NOTHING             (0xFFFFFFFF)

typedef struct { uint32_t offset;uint8_t data[BLOCK]; } WAITING;

static char where[FS_MAXFILENAMESIZE+1] = "";
static int32_t file = -1;
static uint32_t fileSize = 0,firstBlock = 0;
static bool canWrite = false,hasFailed = false;
static uint32_t *pieceAt = NULL;                                                    // Which each is
static uint8_t *pieces = NULL;
static WAITING *queue = NULL;
static volatile uint32_t queueIn = 0,queueOut = 0;
static volatile bool isUnsure = false;                                              // Written, but maybe not to the card itself
static int idle = 0;
static bool isUsed = false;                                                         // Since the last frame

static uint32_t control = 0;                                                        // The SPI's
static uint8_t incoming[6];                                                         // A command
static int incomingCount = 0;
static uint8_t out[BLOCK + 8];                                                      // What it is sending
static int outAt = 0,outCount = 0;
static uint8_t block[BLOCK + 2];                                                    // One being written, and its CRC
static int blockCount = -2;                                                         // -2 no, -1 waiting for its start
static uint32_t blockNumber;

const char *CRDWhere(void) { return where; }
bool CRDHasFailed(void) { return hasFailed; }

// *******************************************************************************************
//
//                                          The file
//
// *******************************************************************************************

/**
 * @brief      Write a block in the file. (On the board this is the other core.)
 */
static bool _Put(uint32_t offset,const uint8_t *data) {
    static uint8_t zeros[BLOCK];
    bool ok = true;
    if (offset > fileSize) {                                                        // Not whatever was on the card before
        ok = FSSeek(file,fileSize) >= 0;
        while (ok && fileSize < offset) { ok = FSWrite(file,zeros,BLOCK) == BLOCK;fileSize += BLOCK; }
    }
    ok = ok && FSSeek(file,offset) >= 0 && FSWrite(file,(void *)data,BLOCK) == BLOCK;
    if (ok && offset + BLOCK > fileSize) fileSize = offset + BLOCK;
    if (!ok && !hasFailed) { hasFailed = true;LOG("Can't write %s",where); }
    isUnsure = true;
    return ok;
}

void CRDWork(void) {
    while (queueOut != __atomic_load_n(&queueIn,__ATOMIC_ACQUIRE)) {
        const WAITING *w = &queue[queueOut % QUEUE];
        _Put(w->offset,w->data);
        __atomic_store_n(&queueOut,queueOut + 1,__ATOMIC_RELEASE);
    }
}

static void _Wait(void) {                                                           // Until all of it has been
    while (__atomic_load_n(&queueOut,__ATOMIC_ACQUIRE) != queueIn) { VIDWake();COMWait(1); }
}

bool CRDIsBusy(void) { return isUnsure || queueIn != queueOut; }

bool CRDFlush(void) {
    if (file < 0) return true;
    _Wait();
    if (isUnsure) { isUnsure = false;if (FSSync(file) < 0) hasFailed = true; }
    return !hasFailed;
}

void CRDUpdate(void) {
    if (isUsed) { isUsed = false;idle = 0;STGLoading(); }
    if (!CRDIsBusy()) return;
    if (queueIn != queueOut) { VIDWake();idle = 0; }
    else if (++idle >= IDLE_FRAMES) CRDFlush();
}

static void _ReadBlock(uint32_t n,uint8_t *to) {
    const uint32_t offset = (n - firstBlock) * BLOCK,piece = offset / PIECE,p = piece % PIECES;
    isUsed = true;
    memset(to,0,BLOCK);
    if (n < firstBlock || n - firstBlock >= 0x800000) return;                       // (More than a file can be)
    uint8_t *data = pieces + p * PIECE;
    if (pieceAt[p] != piece) {
        _Wait();
        pieceAt[p] = NOTHING;
        memset(data,0,PIECE);
        if (piece * PIECE < fileSize && (FSSeek(file,piece * PIECE) < 0 || FSRead(file,data,PIECE) < 0)) { LOG("Can't read %s",where);return; }
        pieceAt[p] = piece;
    }
    memcpy(to,data + offset % PIECE,BLOCK);
}

static bool _WriteBlock(uint32_t n,const uint8_t *from) {
    const uint32_t offset = (n - firstBlock) * BLOCK,piece = offset / PIECE,p = piece % PIECES;
    isUsed = true;
    if (!canWrite || n < firstBlock || (firstBlock == 0 ? offset + BLOCK > fileSize : n - firstBlock >= BLOCKS_MOST)) return false;
    if (pieceAt[p] == piece) memcpy(pieces + p * PIECE + offset % PIECE,from,BLOCK);
    if (!VIDHasWorker()) return _Put(offset,from);
    while (queueIn - __atomic_load_n(&queueOut,__ATOMIC_ACQUIRE) >= QUEUE) { VIDWake();COMWait(1); }
    WAITING *w = &queue[queueIn % QUEUE];
    w->offset = offset;memcpy(w->data,from,BLOCK);
    __atomic_store_n(&queueIn,queueIn + 1,__ATOMIC_RELEASE);
    VIDWake();
    return true;
}

// *******************************************************************************************
//
//                                     Putting one in
//
// *******************************************************************************************

static bool _HasMark(int32_t h,uint32_t offset) {
    uint32_t d = 0;
    return FSSeek(h,offset) >= 0 && FSRead(h,&d,4) == 4 && d == FILES_MARK;
}

bool CRDInsert(const char *name) {
    if (pieces == NULL) {
        pieces = malloc(PIECES * PIECE);pieceAt = malloc(PIECES * sizeof(uint32_t));queue = malloc(QUEUE * sizeof(WAITING));
        if (pieces == NULL || pieceAt == NULL || queue == NULL) return false;
    }
    char copy[FS_MAXFILENAMESIZE+1];
    snprintf(copy,sizeof(copy),"%s",name);
    int32_t h = -1;
    uint32_t first = 0,size = 0;
    bool write = true;
    CRDFlush();
    if (copy[0] != '\0') {
        if (!STGIsAvailable()) return false;
        const bool isSame = file >= 0 && strcmp(copy,where) == 0;                   // (It isn't open twice.)
        if (isSame) { FSClose(file);file = -1;where[0] = '\0'; }
        h = FSOpenMode(copy,FSMODE_READ | FSMODE_WRITE);
        if (h < 0) { h = FSOpenMode(copy,FSMODE_READ);write = false; }
        if (h < 0) return false;
        size = FSSize(h);
        if (_HasMark(h,0)) first = FILES_START;
        else if (size <= FILES_START * BLOCK || !_HasMark(h,FILES_START * BLOCK)) { FSClose(h);return false; }
        if (first == 0) FSFastSeek(h);                                              // (A quarter of a gigabyte, often)
    }
    if (file >= 0) FSClose(file);
    file = h;fileSize = size;firstBlock = first;canWrite = write;hasFailed = false;isUnsure = false;
    strcpy(where,copy);
    memset(pieceAt,0xFF,PIECES * sizeof(uint32_t));
    CRDReset();
    if (h >= 0 && !write) LOG("%s can only be read",where);
    return true;
}

static bool _Make(char *name) {
    int size;
    const uint8_t *data = ROMGetDisk(&size);
    const int32_t h = FSOpenMode(name,FSMODE_READ | FSMODE_WRITE | FSMODE_NEW);
    if (h < 0) return false;
    bool ok = true;
    for (int at = 0;at < size && ok;at += PIECE) {
        const int n = (size - at < PIECE) ? size - at : PIECE;
        uint8_t copy[PIECE];                                                        // (It is in the flash, and that can't be sent.)
        memcpy(copy,data + at,n);
        STGLoading();
        ok = FSWrite(h,copy,n) == n;
    }
    ok = FSClose(h) >= 0 && ok;
    if (!ok) FSDelete(name);
    return ok;
}

bool CRDNew(char *name,int size) {
    FSOBJECTINFO info;
    if (!STGIsAvailable()) return false;
    FSCreateDirectory("/software"),FSCreateDirectory("/software/oberon");
    for (int i = 1;i < 100;i++) {
        snprintf(name,size,"/software/oberon/disk%d.dsk",i);
        if (FSStatus(name,&info) < 0) return _Make(name) && CRDInsert(name);
    }
    return false;
}

bool CRDMakeUsual(void) {
    FSOBJECTINFO info;
    char name[] = CRD_USUAL;
    if (!STGIsAvailable()) return false;
    if (FSStatus(name,&info) >= 0) return true;
    FSCreateDirectory("/software"),FSCreateDirectory("/software/oberon");
    LOG("Making %s",name);
    return _Make(name);
}

// *******************************************************************************************
//
//                                    What is on the SPI
//
// *******************************************************************************************

void CRDReset(void) { incomingCount = outAt = outCount = 0;blockCount = -2; }

void CRDSelect(uint32_t d) {
    if (SELECTED(d) != SELECTED(control)) CRDReset();
    control = d;
}

static void _Send(int count,uint8_t a,uint8_t b,uint8_t c,uint8_t d,uint8_t e) {
    const uint8_t all[] = { 0xFF,a,b,c,d,e };                                       // (It takes a byte's time to answer.)
    memcpy(out,all,count + 1);outAt = 0;outCount = count + 1;
}

static void _Command(void) {
    const uint32_t n = ((uint32_t)incoming[1] << 24) | (incoming[2] << 16) | (incoming[3] << 8) | incoming[4];
    switch (incoming[0] & 63) {
        case 0:     _Send(1,1,0,0,0,0);break;
        case 8:     _Send(5,1,0,0,1,0xAA);break;
        case 41: case 16: case 13: _Send(1,0,0,0,0,0);break;
        case 55:    _Send(1,0,0,0,0,0);break;
        case 58:    _Send(5,0,0xC0,0xFF,0x80,0);break;                              // It is one with block numbers
        case 17:
            _Send(3,0,0xFF,0xFE,0,0);
            _ReadBlock(n,out + 4);
            out[4 + BLOCK] = out[5 + BLOCK] = 0;outCount = BLOCK + 6;
            break;
        case 24:    _Send(1,0,0,0,0,0);blockNumber = n;blockCount = -1;break;
        default:    _Send(1,4,0,0,0,0);break;                                       // What is that ?
    }
}

static uint8_t _Exchange(uint8_t d) {
    if (file < 0 || !SELECTED(control)) return 0xFF;
    const uint8_t reply = (outAt < outCount) ? out[outAt++] : 0xFF;
    if (blockCount >= 0) {
        block[blockCount++] = d;
        if (blockCount == BLOCK + 2) {
            blockCount = -2;
            out[0] = _WriteBlock(blockNumber,block) ? 5 : 0x0D;outAt = 0;outCount = 1;
        }
    } else if (blockCount == -1 && outAt >= outCount && d == 0xFE) blockCount = 0;
    else if (incomingCount > 0 || (d & 0xC0) == 0x40) {
        incoming[incomingCount++] = d;
        if (incomingCount == 6) { incomingCount = 0;blockCount = -2;_Command(); }
    }
    return reply;
}

uint32_t CRDExchange(uint32_t d) {
    if ((control & 4) == 0) return _Exchange((uint8_t)d);
    if (blockCount == -2 && incomingCount == 0 && outCount - outAt >= 4 && d == 0xFFFFFFFF) { // A word being read, quickly
        uint32_t w;
        memcpy(&w,out + outAt,4);outAt += 4;
        return w;
    }
    uint32_t reply = 0;
    for (int i = 0;i < 32;i += 8) reply |= (uint32_t)_Exchange((uint8_t)(d >> i)) << i;
    return reply;
}
