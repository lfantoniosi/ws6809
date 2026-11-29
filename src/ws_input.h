#ifndef WS_INPUT_H
#define WS_INPUT_H
#include "ws_dispatch.h"
typedef struct {WSByte head,tail,escape,prefix,arrow,bytes[128];} WSInput;
int ws_input_full(const WSInput *);
int ws_input_take(WSInput *,WSByte *);
void ws_input_byte(WSInput *,WSByte,WSByte);
#endif
