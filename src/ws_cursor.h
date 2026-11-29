/* Cursor capture and viewport decisions recovered from editor $5431..$5547
 * and $566A..$5674. Restart is an application result, not a guest stack jump.
 */
#ifndef WS_CURSOR_H
#define WS_CURSOR_H
#include "ws_character.h"
typedef struct {
    WSWord document_column;
    WSByte screen_column, attributes, suppressed, scroll_padding;
    WSByte restart, ruler_drawn;
} WSCursor;
/* Buffers have width+2 bytes. The installed padding is 20; the recovered
 * map-walk/compaction entry requires 2 <= scroll_padding <= width-3.
 * after_cell identifies $541B/$5423's temporary screen-column decrement.
 * Returns 1 when the caller must rebuild the row at the new scroll offset.
 */
WSWord ws_cursor_map_column(const WSCharacter *,WSWord column,WSByte target);
WSByte ws_cursor_capture(WSCharacter *,WSCursor *,WSByte screen_column,WSByte after_cell);
#endif
