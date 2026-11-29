#ifndef WS_PAGING_H
#define WS_PAGING_H
#include "ws_extra.h"
/* -1/1 means the requested navigation needs earlier/later source text.
 * There are no cursor-distance watermarks: cached text remains usable. */
int ws_paging_need(WSExtra *,WSByte,WSByte,WSWord);
#endif
