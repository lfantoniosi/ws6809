#ifndef WS_NAVIGATION_H
#define WS_NAVIGATION_H
#include "ws_dispatch.h"
#define WS_EDIT_UNKNOWN 32767
typedef struct {
    WSByte *text;
    WSWord size,capacity,position,view_start,revision;
    WSByte height,modified,insert,document_mode;
    const WSByte *tabs;
    WSWord edit_begin,edit_old_end,edit_new_end;
    short edit_lines;
    WSWord block_begin,block_end;
    WSByte block_flags,block_hidden;
    WSWord saved[12],saved_flags;
    WSWord block_column_begin,block_column_end;
    WSByte column_mode;
    const WSByte *classes;
} WSNavigation;
WSWord ws_nav_line_start(const WSNavigation *,WSWord);
WSWord ws_nav_line_end(const WSNavigation *,WSWord);
WSWord ws_nav_next_line(const WSNavigation *,WSWord);
WSWord ws_nav_previous_line(const WSNavigation *,WSWord);
WSWord ws_nav_column(const WSNavigation *);
/* Logical line terminators: CR, LF, or one CR/LF pair. */
WSWord ws_nav_count_lines(const WSNavigation *,WSWord,WSWord);
void ws_nav_reveal(WSNavigation *);
int ws_nav_command(WSNavigation *,WSWord);
/* Position/edit operation without rescanning the viewport; UI caches can
 * decide whether revealing a new source window is necessary. */
int ws_nav_apply(WSNavigation *,WSWord);
int ws_nav_type(WSNavigation *,WSByte);
WSByte ws_nav_terminal_key(WSByte,WSByte);
int ws_nav_block_visible(const WSNavigation *);
int ws_nav_center(WSNavigation *,WSWord,WSWord);
int ws_nav_replace(WSNavigation *,WSWord,WSWord,const WSByte *,WSWord);
void ws_nav_changed(WSNavigation *,WSWord,WSWord,WSWord,short);
#endif
