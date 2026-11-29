/* Document-row path recovered from editor $5683..$5C1F.
 * Native selection spans supply $5A8D's reverse-video attribute. This entry
 * has formatting-command detection disabled. Specialized paragraph/paging
 * adapters remain outside its scope.
 * The source is a native contiguous document window, not a guest address space.
 */
#ifndef WS_ROW_H
#define WS_ROW_H
#include "ws_cursor.h"
typedef struct {
    const WSByte *control_classes;
    WSByte width,show_controls,keep_mask,soft_marker,hidden_space,scroll_padding;
    WSByte overflow_marker,eof_marker,cr_marker,lf_marker,bad_cr_marker;
    WSByte page_marker,soft_cr_marker,page_fill,special_marker,paging;
} WSRowOptions;
typedef struct {
    const WSByte *text;
    WSWord size,start,cursor_byte,horizontal_scroll;
    WSByte flags,cursor_line;
    const WSRowOptions *options;
    WSCursor *cursor;
    WSWord block_begin,block_end;
    WSByte block_visible,block_markers;
    WSWord block_left,block_right;
    WSByte block_columns;
} WSRowInput;
typedef struct {
    WSTextRun run;
    WSCharacter display;
    WSWord next,last_position,cursor_source_position,retained_column;
    WSByte end_flags,source_flags,restarts,cursor_found;
} WSRow;
/* line and map have width+2 bytes and retain their guard contents. Initialize
 * cursor_source_position/retained_column before the first use; they are kept
 * when the original would not update them. Returns 0 on invalid scope/bounds.
 */
int ws_row_render(WSRow *,const WSRowInput *,WSByte *line,WSByte *map);
#endif
