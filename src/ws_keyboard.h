/* Interfaces recovered from resident $2E1F..$2EBA.
 * I/O and display calls remain explicit native callbacks while those callees
 * are reconstructed. No 8080 registers, flags, stack or dispatcher are used.
 */
#ifndef WS_KEYBOARD_H
#define WS_KEYBOARD_H
#include "ws_dispatch.h"

typedef struct {
    WSByte editing;            /* original $36F2: preserve its full byte */
    WSByte first_key;          /* $369A */
    WSByte second_key;         /* $369B */
    WSByte third_key;          /* $369C */
    WSByte prefix_status;      /* $36C3, also modified by prefix display */
    WSByte accepting_primary;  /* $36BD */
} WSKeyboardState;

typedef struct {
    void *context;
    void (*prepare)(void *, WSKeyboardState *);  /* $251E */
    void (*idle)(void *, WSKeyboardState *);     /* $2FB3 */
    int (*poll)(void *, WSKeyboardState *, WSByte *); /* $2EBB: 0=no key */
    void (*show_prefix)(void *, WSKeyboardState *, WSWord); /* $4E6F */
} WSKeyboardIO;

typedef struct {
    WSByte matched;
    WSByte is_message; /* original $2EAF..$2EBA selects common message handler */
    WSWord token;     /* message-catalog byte offset, or command token */
} WSKeyCommand;

WSByte ws_key_uppercase(WSByte character);
void ws_read_key_command(const WSByte *table, WSKeyboardState *state,
                          const WSKeyboardIO *io, WSKeyCommand *result);
#endif
