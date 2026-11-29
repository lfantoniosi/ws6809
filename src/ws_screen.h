/* Screen functions recovered from resident $1DB3, $1E89..$1ED8,
 * $1FB6..$2110, $2209..$2297 and $22C7..$2365.
 * This interface targets the supplied hardware-cursor OS-9 installation.
 */
#ifndef WS_SCREEN_H
#define WS_SCREEN_H
#include "ws_dispatch.h"
typedef struct {
    WSByte width, height, row, column;
    WSByte attribute, attribute_mask, suppressed, soft_marker;
    WSByte *cells;
    void *context;
    void (*output)(void *, WSByte);
    void (*pump)(void *);
    WSByte physical_height; /* OS-9 may expose 25 rows while WS uses 24. */
} WSScreen;
void ws_screen_attribute(WSScreen *screen, WSByte value);
void ws_screen_position(WSScreen *screen, WSByte row, WSByte column, WSByte force);
void ws_screen_raw(WSScreen *screen, WSByte value);
void ws_screen_glyph(WSScreen *screen, WSByte value);
void ws_screen_next_line(WSScreen *screen);
void ws_screen_clear_eol(WSScreen *screen);
void ws_screen_line(WSScreen *screen, WSByte row, WSByte column, const WSByte *line, WSByte count);
/* Native OS-9 window operations; keep the attributed shadow in step with
 * WInsLn ($1F30)/WDelLn ($1F31). Rows above the cursor stay fixed. */
void ws_screen_insert_line(WSScreen *,WSByte);
void ws_screen_delete_line(WSScreen *,WSByte);
#endif
