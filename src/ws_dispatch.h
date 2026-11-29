/* Source-recovery interface, not a CPU register record.
 * Target values identify original functions/overlay entries for rebinding as
 * their C functions are recovered. No product executes these as guest PCs.
 */
#ifndef WS_DISPATCH_H
#define WS_DISPATCH_H
#include "ws_tabs.h"
typedef unsigned char WSByte;
typedef unsigned short WSWord;
typedef struct {
    WSByte is_overlay;
    WSWord target;
} WSDispatch;
void ws_resolve_dispatch(WSWord token, const WSByte *resident_commands,
                         const WSByte *editor_commands, WSDispatch *result);
#endif
