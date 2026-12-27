// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_execute.h
//      Purpose :   The RISC5's interpreter : one instruction
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A file includes this after these, so the memory is compiled into it :
//
//          FETCH(address)          The instruction there
//          LOADWORD(address)       Read a word, or a byte. The address is 24 bits, and a word's low two aren't used
//          LOADBYTE(address)
//          STOREWORD(address,d)
//          STOREBYTE(address,d)
//
//      It is from Wirth's "The RISC Architecture", and where that doesn't say, his Verilog (RISC5.v, 31.8.2018). Three
//      things aren't obvious :
//
//          - Whatever puts something in a register sets N and Z, so a load and a call do too.
//          - An address has 24 bits, so -64 is $FFFFC0.
//          - An interrupt's two instructions are branches with bit 4 or 5 set.
//

#pragma once

static inline bool _Condition(const RISC5 *s,uint32_t code) {
    bool is;
    switch (code & 7) {
        case 0:     is = RISC5IsN(s);break;                                         // MI
        case 1:     is = RISC5IsZ(s);break;                                         // EQ
        case 2:     is = RISC5IsC(s);break;                                         // CS
        case 3:     is = RISC5IsV(s);break;                                         // VS
        case 4:     is = RISC5IsC(s) || RISC5IsZ(s);break;                          // LS
        case 5:     is = (int32_t)((uint32_t)s->nz ^ s->v) < 0;break;               // LT : N isn't V
        case 6:     is = (int32_t)((uint32_t)s->nz ^ s->v) < 0 || RISC5IsZ(s);break;// LE
        default:    is = true;break;
    }
    return is != ((code & 8) != 0);
}

/**
 * @brief      Do an instruction that has been fetched. The PC is already past it.
 */
static inline __attribute__((always_inline)) void _Execute(RISC5 *s,const uint32_t ir) {
    const uint32_t a = (ir >> 24) & 15,b = s->r[(ir >> 20) & 15];
    const bool u = (ir & 0x20000000) != 0,v = (ir & 0x10000000) != 0;
    s->clocks--;
    if ((ir & 0x80000000) == 0) {                                                   // Registers
        const uint32_t c = (ir & 0x40000000) ? ((ir & 0xFFFF) | (v ? 0xFFFF0000 : 0)) : s->r[ir & 15];
        uint32_t d;
        switch ((ir >> 16) & 15) {
            case OP_MOV:
                if (!u) d = c; else if (ir & 0x40000000) d = ir << 16; else d = v ? (RISC5GetFlags(s) | 0x53) : s->h;
                break;
            case OP_LSL:    d = b << (c & 31);break;
            case OP_ASR:    d = (uint32_t)((int32_t)b >> (c & 31));break;
            case OP_ROR:    d = (b >> (c & 31)) | (b << (-c & 31));break;
            case OP_AND:    d = b & c;break;
            case OP_ANN:    d = b & ~c;break;
            case OP_IOR:    d = b | c;break;
            case OP_XOR:    d = b ^ c;break;
            case OP_ADD:
                d = b + c + ((u && s->c) ? 1 : 0);
                s->c = ((b & c) | ((b | c) & ~d)) >> 31;
                s->v = (b ^ d) & (c ^ d);
                break;
            case OP_SUB:
                d = b - c - ((u && s->c) ? 1 : 0);
                s->c = ((~b & c) | ((~b | c) & d)) >> 31;
                s->v = (b ^ c) & (b ^ d);
                break;
            case OP_MUL: {                                                          // MUL' has only its first number unsigned
                const int64_t product = (u ? (int64_t)b : (int64_t)(int32_t)b) * (int32_t)c;
                d = (uint32_t)product;s->h = (uint32_t)(product >> 32);
                s->clocks -= RISC5_CLOCKS_MULTIPLY - 1;
                break;
            }
            case OP_DIV:
                d = RISC5Divide(b,c,u,&s->h);
                s->clocks -= RISC5_CLOCKS_DIVIDE - 1;
                break;
            case OP_FAD: case OP_FSB:                                               // (These are always of registers.)
                d = RISC5FloatAdd(b,s->r[ir & 15] ^ ((ir & 0x10000) ? 0x80000000 : 0),u,v);
                s->clocks -= RISC5_CLOCKS_ADD - 1;
                break;
            case OP_FML:
                d = RISC5FloatMultiply(b,s->r[ir & 15]);
                s->clocks -= RISC5_CLOCKS_FMULTIPLY - 1;
                break;
            default:
                d = RISC5FloatDivide(b,s->r[ir & 15]);
                s->clocks -= RISC5_CLOCKS_FDIVIDE - 1;
                break;
        }
        s->r[a] = d;s->nz = (int32_t)d;
        return;
    }
    if ((ir & 0x40000000) == 0) {                                                   // Memory
        const uint32_t address = (b + ((uint32_t)((int32_t)(ir << 12) >> 12))) & RISC5_MASK;
        s->clocks -= RISC5_CLOCKS_MEMORY - 1;
        if (u) {
            if (v) STOREBYTE(address,(uint8_t)s->r[a]); else STOREWORD(address,s->r[a]);
        } else {
            const uint32_t d = v ? LOADBYTE(address) : LOADWORD(address);
            s->r[a] = d;s->nz = (int32_t)d;
        }
        return;
    }
    uint32_t to = s->r[ir & 15] & (RISC5_MASK & ~3);                                // Branches
    if (u) to = (s->pc + ((uint32_t)((int32_t)(ir << 8) >> 8) << 2)) & (RISC5_MASK & ~3);
    if (!u && !v && (ir & 0x20)) { s->isEnabled = ir & 1;if (RISC5TakeInterrupt(s)) return; }
    if (!u && !v && (ir & 0x10)) {                                                  // RTI
        s->pc = s->savedPC;RISC5SetFlags(s,s->savedFlags);
        s->isInside = 0;RISC5TakeInterrupt(s);
        return;
    }
    if (!_Condition(s,a)) return;
    if (v) { s->r[RISC5_LINK] = s->pc;s->nz = (int32_t)s->pc; }
    s->pc = to;
}

static inline __attribute__((always_inline)) void _Step(RISC5 *s) {
    const uint32_t ir = FETCH(s->pc);
    s->pc = (s->pc + 4) & RISC5_MASK;
    _Execute(s,ir);
}
