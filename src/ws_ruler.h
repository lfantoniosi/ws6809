/* Original editor $6268..$6334; resident $2956/$3133. */
#ifndef WS_RULER_H
#define WS_RULER_H
#include "ws_dispatch.h"
typedef struct {
    WSByte width, enabled, alternate, keep_mask;
    WSByte format_option, margin_release, last_tab;
    WSByte highlight_from, left_margin, right_margin;
    WSWord horizontal_scroll;
    WSByte source_row, next_row, drawn;
    const WSByte *packed_tabs; /* 128 bytes, even column in high nibble */
} WSRuler;
WSByte ws_ruler_glyph(const WSRuler *, WSByte column);
/* Returns 1 when the caller must display width bytes at source_row.
 * Returns 0 when the original would leave the existing screen unchanged.
 * The caller supplies a buffer of at least width bytes.
 */
int ws_ruler_build(WSRuler *, WSByte *line);
#endif
