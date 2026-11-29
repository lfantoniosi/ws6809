#include "ws_cursor.h"

/* $5477/$553E rotate the first width-1 cells and leave guards alone.
 * Three reversals produce the same final bytes with linear work, replacing
 * the original repeated single-cell shifts. No callbacks observe the scratch
 * buffer until the complete rotation has finished.
 */
static void reverse(WSByte *buffer,WSByte first,WSByte last)
{
    WSByte value;
    while(first<last) {
        value=buffer[first];buffer[first++]=buffer[last];buffer[last--]=value;
    }
}

static void rotate(WSByte *buffer,WSByte length,WSByte count)
{
    count%=length;
    if(!count)return;
    reverse(buffer,0,(WSByte)(count-1));
    reverse(buffer,count,(WSByte)(length-1));
    reverse(buffer,0,(WSByte)(length-1));
}

/* $54E1..$5506. Reconstruct a word column by walking the byte map back
 * toward the requested padding position. Repeated map entries do not move
 * the word value; unequal entries move it one column in their direction.
 */
WSWord ws_cursor_map_column(const WSCharacter *s,WSWord value,WSByte target)
{
    WSByte index=s->width-3,previous=(WSByte)value,next;
    do {
        next=s->map[index];
        if(previous<next) ++value;
        else if(previous>next) --value;
        previous=next;
    } while(index--!=target);
    return value;
}

static WSByte restart(WSCharacter *s,WSCursor *cursor,WSWord column)
{
    s->run->horizontal_scroll=column;
    cursor->ruler_drawn=0;cursor->restart=255;s->restart=255;
    return 1;
}

WSByte ws_cursor_capture(WSCharacter *s,WSCursor *cursor,WSByte screen_column,WSByte after_cell)
{
    WSTextRun *r=s->run;
    WSWord column;
    WSByte shift,count,index;
    r->cursor_pending=0;
    if(cursor->suppressed) return 0;
    cursor->screen_column=screen_column;
    cursor->document_column=r->column-(s->advance?1:0);
    cursor->attributes=r->attributes;s->cursor_recorded=255;
    if(!s->overflowed) {
        if(r->visible_started) return 0;
        column=cursor->document_column-cursor->scroll_padding;
        if(column&0x8000) column=0;
        return restart(s,cursor,column);
    }
    rotate(s->line,(WSByte)(s->width-1),s->line_offset);
    rotate(s->map,(WSByte)(s->width-1),s->map_offset);
    column=cursor->document_column;
    if(!(column&0x8000)) {
        column=ws_cursor_map_column(s,column,cursor->scroll_padding);
        if(!(column&0x8000) && column>r->horizontal_scroll && r->column>r->horizontal_scroll)
            return restart(s,cursor,column);
    }
    /* $5508..$5534: compact from padding-2 through width-2, preserving
     * the original distinction between output pointers and shown columns. */
    shift=cursor->scroll_padding-2;
    count=s->width-1-shift;
    for(index=0;index<count;++index) {
        s->map[index]=s->map[index+shift];s->line[index]=s->line[index+shift];
    }
    s->map_offset=s->line_offset=count;
    cursor->screen_column=s->width-cursor->scroll_padding;
    r->shown=(WSByte)(cursor->screen_column+1+after_cell);
    r->space_left=cursor->scroll_padding-1;
    return 0;
}
