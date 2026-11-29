#ifndef WS_VIEW_H
#define WS_VIEW_H
#include "ws_navigation.h"
#include "ws_screen.h"
typedef struct {
    WSWord start,next,line_before,line_after;
    WSByte valid,simple;
} WSViewRow;
typedef struct {
    WSViewRow rows[24];
    WSWord position,size,revision,scroll;
    WSWord inserts,deletes;
    WSByte valid,first,cursor_row;
} WSView;
void ws_view_invalidate(WSView *);
/* Menus dirty glyphs without discarding the cached source spans. */
void ws_view_overlay(WSView *,WSByte);
void ws_view_prepare(WSView *,const WSNavigation *,WSScreen *);
int ws_view_cursor_row(const WSViewRow *,const WSNavigation *);
int ws_view_contains_position(const WSView *,const WSNavigation *);
void ws_view_set_row(WSView *,WSByte,const WSNavigation *,WSWord,WSWord,WSWord);
int ws_view_locate_cursor(const WSView *,const WSNavigation *,WSWord,WSByte *,WSWord *,WSWord *);
#endif
