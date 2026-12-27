// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      oberon_clipboard.c
//      Purpose :   Text to and from outside, for Clipboard.Mod
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      On the PC it is the PC's own clipboard. On the board it is only here, and control.py can read and change it. Oberon's
//      lines end with a CR.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "oberon_module.h"

static char *text = NULL;                                                           // With \n, and a 0 at the end
static int size = 0,at = 0,coming = 0;

static bool _HasRoom(void) { if (text == NULL) text = calloc(1,CLP_SIZE + 1);return text != NULL; }

void CLPSet(const char *from,int n) {
    if (!_HasRoom()) return;
    size = 0;
    for (int i = 0;i < n && size < CLP_SIZE;i++) if (from[i] != '\r' || i + 1 == n || from[i+1] != '\n') text[size++] = (from[i] == '\r') ? '\n' : from[i];
    text[size] = '\0';at = 0;coming = 0;
}

int CLPGet(const char **to) { *to = _HasRoom() ? text : "";return size; }

uint32_t CLPReadControl(void) {
    if (!_HasRoom()) return 0;
    #ifdef RUNTIME
    char *outside = SYSGetClipboard();
    if (outside != NULL) { CLPSet(outside,(int)strlen(outside));free(outside); }
    #endif
    at = 0;
    return size;
}
uint8_t CLPReadData(void) {
    if (at >= size) return 0;
    const char c = text[at++];
    return (c == '\n') ? '\r' : (uint8_t)c;
}

static void _Finished(void) {
    #ifdef RUNTIME
    SYSSetClipboard(text);
    #endif
}
void CLPWriteControl(uint32_t n) {
    if (!_HasRoom()) return;
    size = 0;text[0] = '\0';coming = (n > CLP_SIZE) ? CLP_SIZE : (int)n;
    if (coming == 0) _Finished();
}
void CLPWriteData(uint8_t d) {
    if (coming == 0) return;
    text[size++] = (d == '\r') ? '\n' : (char)d;text[size] = '\0';
    if (--coming == 0) _Finished();
}
