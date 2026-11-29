#ifndef WS_STORE_H
#define WS_STORE_H
#include "ws_dispatch.h"
#ifdef _CMOC_VERSION_
typedef unsigned long WSOffset;
#else
#include <stdint.h>
typedef uint32_t WSOffset;
#endif
#define WS_DISK_LIMIT 16777215UL
#define WS_STORE_IO 1
#define WS_STORE_RANGE 2
#define WS_STORE_LIMIT 3
/* Text stays continuously mapped; scratch storage remains independent. */
#define WS_TEXT_CAPACITY 7680
#define WS_INITIAL_READ 1536
#define WS_WINDOW_BYTES 6144
#define WS_WINDOW_GROW 6656
#define WS_LOCAL_GROW 7168
#define WS_WINDOW_BEHIND 2304
#define WS_DISK_NAME_BYTES 132
#define WS_PATCH_NONE 0xffffffffUL
typedef struct {
    void *context;
    int (*read)(void *,WSOffset,WSByte *,WSWord);
    int (*write)(void *,const WSByte *,WSWord);
    WSByte *buffer;
} WSStream;
typedef struct {
    WSOffset total,base,line,begin,end,saved[12],before;
    WSWord cached,observed,revision,saved_flags,token,loads;
    WSByte active,slot,flags,error,dirty,owned;
    char names[2][WS_DISK_NAME_BYTES];
    WSOffset patch_head,patch_bytes;
    WSWord patch_count,dirty_begin,dirty_old_end,dirty_new_end;
    char patch_name[WS_DISK_NAME_BYTES];
} WSDisk;
int ws_store_range(WSStream *,WSOffset,WSOffset);
int ws_store_replace(WSStream *,WSOffset,WSOffset,WSOffset,const WSByte *,WSWord,WSOffset *);
int ws_store_block(WSStream *,WSOffset,WSOffset,WSOffset,WSOffset,WSByte,WSOffset,WSOffset *,WSOffset *);
WSOffset ws_store_rebase(WSOffset,WSOffset,WSOffset,WSOffset,WSByte);
#endif
