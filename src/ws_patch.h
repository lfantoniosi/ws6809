#ifndef WS_PATCH_H
#define WS_PATCH_H
#include "ws_store.h"
#define WS_PATCH_HEADER 16
typedef struct {WSOffset previous,at;WSWord removed,added;} WSPatch;
typedef struct {WSOffset physical,span;WSByte patch;} WSPatchMap;
typedef int (*WSPatchRead)(void *,WSOffset,WSPatch *);
int ws_patch_resolve(void *,WSPatchRead,WSOffset,WSOffset,WSOffset,WSPatchMap *);
void ws_patch_encode(WSByte *,const WSPatch *);
int ws_patch_decode(const WSByte *,WSPatch *);
void ws_patch_mark(WSDisk *,WSWord,WSWord,WSWord,WSWord);
#endif
