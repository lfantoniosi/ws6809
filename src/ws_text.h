/* Document row fragments recovered from editor $5726..$57D6,
 * $5809..$5849, $5893..$58A7 and $594F..$5961.
 * These are native application values; no CPU state is represented.
 */
#ifndef WS_TEXT_H
#define WS_TEXT_H
#include "ws_dispatch.h"
typedef struct {
    WSWord column, horizontal_scroll;
    WSByte shown, space_left, remaining;
    WSByte boundary_distance, style_distance;
    WSByte clipped, visible_started, attributes, cursor_pending;
    WSByte end_marker, overflow_marker;
} WSTextRun;
/* Consume a printable source run, returning the number of source bytes.
 * line/map point at the next output cells. Their advances equal the increase
 * in shown; column maps retain the original low-byte column representation.
 * A zero result leaves a control/boundary/attribute case for the full parser.
 */
WSByte ws_text_copy_run(WSTextRun *,const WSByte *text,WSByte *line,WSByte *map);
void ws_text_end_marker(WSTextRun *,WSByte marker);
/* Caller supplies at least space_left bytes, and space_left must be nonzero. */
void ws_text_fill_tail(const WSTextRun *,WSByte fill,WSByte *line);
#endif
