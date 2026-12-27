// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_float.c
//      Purpose :   The RISC5's state, division and floating point
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The numbers are IEEE's single ones, but the arithmetic isn't : there are no infinities or very small numbers, and
//      the last bit is sometimes rounded differently. So this does what Wirth's FPAdder.v, FPMultiplier.v and FPDivider.v
//      do, with whole numbers, and gives the same bits. The names are theirs.
//

#include "risc5_module.h"

uint32_t RISC5GetFlags(const RISC5 *s) {
    return (RISC5IsN(s) ? 0x80000000 : 0) | (RISC5IsZ(s) ? 0x40000000 : 0) | (RISC5IsC(s) ? 0x20000000 : 0) | (RISC5IsV(s) ? 0x10000000 : 0);
}

void RISC5SetFlags(RISC5 *s,uint32_t flags) {                                       // (N and Z can't both be on.)
    s->nz = (flags & 0x80000000) ? -1 : (flags & 0x40000000) ? 0 : 1;
    s->c = (flags >> 29) & 1;
    s->v = (flags & 0x10000000) ? 0x80000000 : 0;
}

void RISC5Reset(RISC5 *s) {
    s->pc = RISC5_START;
    s->isEnabled = s->isPending = s->isInside = 0;
}

bool RISC5TakeInterrupt(RISC5 *s) {
    if (!s->isEnabled || !s->isPending || s->isInside) return false;
    s->isPending = 0;s->isInside = 1;
    s->savedPC = s->pc;s->savedFlags = RISC5GetFlags(s);
    s->pc = 4;
    return true;
}

/**
 * @brief      Divide, rounding down, so that a remainder is never negative.
 *
 *             The hardware is only right if it divides by more than 0. For anything else this does its 32 steps as it does.
 */
uint32_t RISC5Divide(uint32_t x,uint32_t y,bool isUnsigned,uint32_t *remainder) {
    const bool sign = !isUnsigned && (int32_t)x < 0;
    const uint32_t x0 = sign ? -x : x;
    uint32_t q,r;
    if ((int32_t)y > 0) {
        q = x0 / y;r = x0 % y;
    } else {
        uint64_t rq = x0;
        for (int i = 0;i < 32;i++) {
            const uint32_t w0 = (uint32_t)(rq >> 31),w1 = w0 - y;
            const bool less = (int32_t)w1 < 0;
            rq = ((uint64_t)(less ? w0 : w1) << 32) | (uint32_t)((uint32_t)rq << 1) | (less ? 0 : 1);
        }
        q = (uint32_t)rq;r = (uint32_t)(rq >> 32);
    }
    *remainder = !sign ? r : (r == 0) ? 0 : y - r;
    return !sign ? q : (r == 0) ? -q : -q - 1;
}

static int32_t _ShiftRight(int32_t m,int by) { return m >> ((by > 31) ? 31 : by); }

/**
 * @brief      x + y.
 *
 * @param[in]  fromInteger  FLT : x is a whole number (of 24 bits), and y says what 1 is
 * @param[in]  toInteger    FLOOR : the answer is a whole number
 */
uint32_t RISC5FloatAdd(uint32_t x,uint32_t y,bool fromInteger,bool toInteger) {
    const bool xs = (x >> 31) != 0,ys = (y >> 31) != 0;
    const bool xn = (x & 0x7FFFFFFF) == 0,yn = (y & 0x7FFFFFFF) == 0;
    const int xe = fromInteger ? 0x96 : (x >> 23) & 0xFF,ye = (y >> 23) & 0xFF;
    const uint32_t xm = ((!fromInteger || (x & 0x800000)) ? 0x1000000 : 0) | ((x & 0x7FFFFF) << 1);
    const uint32_t ym = ((!fromInteger && !toInteger) ? 0x1000000 : 0) | ((y & 0x7FFFFF) << 1);
    const int e0 = (xe < ye) ? ye : xe;
    const uint32_t x0 = ((xs && !fromInteger) ? -xm : xm) & 0x1FFFFFF,y0 = ((ys && !fromInteger) ? -ym : ym) & 0x1FFFFFF;
    const int32_t x3 = _ShiftRight((int32_t)(x0 | (xs ? 0xFE000000 : 0)),(ye > xe) ? ye - xe : 0);
    const int32_t y3 = _ShiftRight((int32_t)(y0 | (ys ? 0xFE000000 : 0)),(xe > ye) ? xe - ye : 0);
    const uint32_t sum = (uint32_t)(x3 + y3) & 0x7FFFFFF;                           // 27 bits
    const bool sign = (sum & 0x4000000) != 0;
    if (toInteger) return (sign ? 0xFE000000 : 0) | ((sum >> 1) & 0x1FFFFFF);
    if (xn) return (fromInteger || yn) ? 0 : y;
    if (yn) return x;
    const uint32_t s = ((sign ? -sum : sum) + 1) & 0x7FFFFFF;
    const uint32_t top = (s & 0x3FFFFFC) << 6;                                      // Bit 25 is the first, and 0 and 1 don't count.
    const int sc = (top == 0) ? 24 : __builtin_clz(top);
    const uint32_t e1 = (uint32_t)(e0 - sc + 1) & 0x1FF;
    const uint32_t t3 = (((s >> 1) & 0x1FFFFFF) << sc) & 0x1FFFFFF;
    if (t3 == 0 || (e1 & 0x100)) return 0;
    return (sign ? 0x80000000 : 0) | ((e1 & 0xFF) << 23) | ((t3 >> 1) & 0x7FFFFF);
}

/**
 * @brief      Put a sign, exponent and mantissa together : 0 if it is too small.
 */
static uint32_t _Join(uint32_t sign,uint32_t e1,uint32_t m,uint32_t tooBig) {
    if (!(e1 & 0x100)) return sign | ((e1 & 0xFF) << 23) | m;
    return !(e1 & 0x80) ? sign | 0x7F800000 | tooBig : 0;
}

uint32_t RISC5FloatMultiply(uint32_t x,uint32_t y) {
    const uint32_t xe = (x >> 23) & 0xFF,ye = (y >> 23) & 0xFF;
    if (xe == 0 || ye == 0) return 0;
    const uint64_t p = (uint64_t)((x & 0x7FFFFF) | 0x800000) * ((y & 0x7FFFFF) | 0x800000);
    const uint32_t top = (uint32_t)(p >> 47) & 1;
    const uint32_t z0 = (uint32_t)(p >> (top ? 23 : 22)) + 1,m = (z0 >> 1) & 0x7FFFFF;
    return _Join((x ^ y) & 0x80000000,xe + ye - 127 + top,m,m);
}

uint32_t RISC5FloatDivide(uint32_t x,uint32_t y) {
    const uint32_t xe = (x >> 23) & 0xFF,ye = (y >> 23) & 0xFF,sign = (x ^ y) & 0x80000000;
    if (xe == 0) return 0;
    if (ye == 0) return sign | 0x7F800000;
    const uint32_t q = (uint32_t)(((uint64_t)((x & 0x7FFFFF) | 0x800000) << 25) / ((y & 0x7FFFFF) | 0x800000)); // 26 bits
    const uint32_t top = (q >> 25) & 1,z0 = top ? q >> 1 : q;
    return _Join(sign,xe - ye + 126 + top,((z0 + 1) >> 1) & 0x7FFFFF,(z0 >> 1) & 0x7FFFFF);
}
