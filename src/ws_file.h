#ifndef WS_FILE_H
#define WS_FILE_H
#include "ws_extra.h"
/* OS-9 adapter for WS's backup + record-padded text save. Returns OS-9 error. */
WSByte ws_file_save(WSExtra *,const char *,const WSByte *,WSWord);
#endif
