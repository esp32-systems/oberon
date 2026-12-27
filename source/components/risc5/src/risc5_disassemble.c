// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      risc5_disassemble.c
//      Purpose :   The RISC5's instructions, as text
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The names are those of ORTool, Oberon's own, but in lower case. The last four registers have the names that the
//      compiler's book uses, for what it does with them : mt (the module table), sb (the module's variables), sp and lnk.
//
//          mov r0,$1C          add' r1,r2,r3       (' : with the carry, or MUL and DIV unsigned)
//          ldw r0,[sb+$10]     stb r3,[r2]         words and bytes
//          bne $001234         blt r3              a branch, to an address or what is in a register
//          bl $001234          blhi mt ; 12.7      calls. The second is a check : the compiler puts where it is in the
//                                                  source, and the trap's number, in bits that aren't used
//

#include <stdio.h>
#include <string.h>
#include "risc5_module.h"

static const char *registers[] = { "r0","r1","r2","r3","r4","r5","r6","r7","r8","r9","r10","r11","mt","sb","sp","lnk" };
static const char *operations[] = { "mov","lsl","asr","ror","and","ann","ior","xor","add","sub","mul","div","fad","fsb","fml","fdv" };
static const char *conditions[] = { "mi","eq","cs","vs","ls","lt","le","","pl","ne","cc","vc","hi","ge","gt","nv" };

int RISC5Disassemble(uint32_t ir,uint32_t address,char *buffer,int size) {
    const char *a = registers[(ir >> 24) & 15],*b = registers[(ir >> 20) & 15],*c = registers[ir & 15];
    const int op = (ir >> 16) & 15;
    const bool u = (ir & 0x20000000) != 0,v = (ir & 0x10000000) != 0,q = (ir & 0x40000000) != 0;
    if ((ir & 0x80000000) == 0) {
        char last[16];
        const uint32_t im = (ir & 0xFFFF) | (v ? 0xFFFF0000 : 0);
        if (!q) snprintf(last,sizeof(last),"%s",c);
        else if (v && im > 0xFFFFF000) snprintf(last,sizeof(last),"-$%X",(unsigned)-im);
        else snprintf(last,sizeof(last),"$%X",(unsigned)im);
        if (op == OP_MOV) {
            if (u && q) snprintf(last,sizeof(last),"$%X",(unsigned)(ir << 16));
            else if (u) snprintf(last,sizeof(last),"%s",v ? "flags" : "h");
            return snprintf(buffer,size,"mov %s,%s",a,last);
        }
        if (op == OP_FAD && u != v) return snprintf(buffer,size,"%s %s,%s,%s",u ? "flt" : "floor",a,b,c);
        return snprintf(buffer,size,"%s%s %s,%s,%s",operations[op],(u && op >= OP_ADD) ? "'" : "",a,b,(op >= OP_FAD) ? c : last);
    }
    if (!q) {
        const int32_t offset = (int32_t)(ir << 12) >> 12;
        char at[16] = "";
        if (offset != 0) snprintf(at,sizeof(at),"%c$%X",(offset < 0) ? '-' : '+',(unsigned)((offset < 0) ? -offset : offset));
        return snprintf(buffer,size,"%s%c %s,[%s%s]",u ? "st" : "ld",v ? 'b' : 'w',a,b,at);
    }
    if (!u && !v && (ir & 0x20)) return snprintf(buffer,size,(ir & 1) ? "sti" : "cli");
    if (!u && !v && (ir & 0x10)) return snprintf(buffer,size,"rti");
    const char *condition = conditions[(ir >> 24) & 15];
    if (u) {
        const uint32_t to = (address + 4 + ((uint32_t)((int32_t)(ir << 8) >> 8) << 2)) & RISC5_MASK;
        return snprintf(buffer,size,"b%s%s $%06X",v ? "l" : "",condition,(unsigned)to);
    }
    if (v && (ir & 0xFFFFF0) != 0) return snprintf(buffer,size,"bl%s %s ; trap %u at %u",condition,c,(unsigned)((ir >> 4) & 15),(unsigned)((ir >> 8) & 0xFFFF));
    return snprintf(buffer,size,"b%s%s %s",v ? "l" : "",condition,c);
}
