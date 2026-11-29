#ifndef WS_ACTIVITY_H
#define WS_ACTIVITY_H
#include "ws_screen.h"
#define WS_IO_READ 1
#define WS_IO_WRITE 2
#define WS_IO_DONE 0
typedef struct {
    WSScreen *screen;
    void (*flush)(void);
    WSWord bytes;
    WSByte enabled,modes,phase,saved[8];
} WSActivity;
void ws_activity_event(WSActivity *,WSByte,WSWord);
#endif
