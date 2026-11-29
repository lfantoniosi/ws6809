/* Cache native row-source spans, not instructions or captured screen images.
 * ws_row.c remains the recovered formatter. Unchanged rows reuse its previous
 * result in WSScreen.cells; structural edits use OS-9 line operations.
 */
#include "ws_view.h"

void ws_view_invalidate(WSView *v)
{
    WSByte r;
    for(r=0;r<24;++r)v->rows[r].valid=0;
    v->valid=0;
}
void ws_view_overlay(WSView *v,WSByte last)
{
    WSByte row;
    for(row=v->first;row<24 && row<=last;++row)
        if(v->rows[row].valid)v->rows[row].valid=2;
}
int ws_view_cursor_row(const WSViewRow *r,const WSNavigation *n)
{
    if(n->position<r->start)return 0;
    if(n->position<r->next)return 1;
    if(n->position!=n->size || r->next!=n->size)return 0;
    if(r->start==n->size)return 1;
    return n->size && (n->text[n->size-1]&127)!=10 &&
           (n->text[n->size-1]&127)!=13 && (n->text[n->size-1]&127)!=12;
}
void ws_view_set_row(WSView *v,WSByte row,const WSNavigation *n,WSWord start,WSWord next,WSWord number)
{
    WSViewRow *r=v->rows+row;
    WSWord p;
    WSByte c;
    r->start=start;r->next=next;r->line_before=number;r->simple=1;
    number+=ws_nav_count_lines(n,start,next);
    for(p=start;p<next;++p) {
        c=n->text[p];
        if(c==138 || (c&127)==127 || ((c&127)<32 && (c&127)!=9 && (c&127)!=13 && (c&127)!=10))r->simple=0;
    }
    r->line_after=number;r->valid=1;
}
int ws_view_contains_position(const WSView *v,const WSNavigation *n)
{
    WSByte row;
    if(!v->valid || v->revision!=n->revision || v->size!=n->size ||
       !v->rows[v->first].valid || v->rows[v->first].start!=n->view_start)return 0;
    for(row=v->first;row<24;++row)
        if(v->rows[row].valid && ws_view_cursor_row(v->rows+row,n))return 1;
    return 0;
}
/* Hardware-cursor movement does not change a plain row's glyphs. Locate it
 * from cached source spans; tabs advance to the next four-column stop.
 * Controls, page markers and pans retain the recovered formatter path. */
int ws_view_locate_cursor(const WSView *v,const WSNavigation *n,WSWord scroll,
                         WSByte *row,WSWord *column,WSWord *number)
{
    WSByte r;
    WSWord c;
    if(!v->valid || v->revision!=n->revision || v->size!=n->size || v->scroll!=scroll ||
       v->cursor_row>=24 || !v->rows[v->cursor_row].valid || !v->rows[v->cursor_row].simple ||
       v->rows[v->first].valid!=1 || v->rows[v->first].start!=n->view_start)return 0;
    for(r=v->first;r<24;++r) {
        const WSViewRow *line=v->rows+r;
        if(!line->valid || !line->simple || !ws_view_cursor_row(line,n))continue;
        c=ws_nav_column(n);
        if(c<scroll || c-scroll>=79)return 0;
        *row=r;*column=c;*number=line->line_before;return 1;
    }
    return 0;
}
static void insert(WSView *v,WSScreen *s,WSByte row)
{
    WSByte r;
    ws_screen_insert_line(s,row);++v->inserts;
    for(r=23;r>row;--r)v->rows[r]=v->rows[r-1];
    v->rows[row].valid=0;
}
static void remove_line(WSView *v,WSScreen *s,WSByte row)
{
    WSByte r;
    ws_screen_delete_line(s,row);++v->deletes;
    for(r=row;r<23;++r)v->rows[r]=v->rows[r+1];
    /* The old bottom row omitted its last glyph to prevent terminal wrap.
     * After moving up it needs the full-width formatter result. */
    v->rows[22].valid=0;
    v->rows[23].valid=0;
}
void ws_view_prepare(WSView *v,const WSNavigation *n,WSScreen *s)
{
    WSWord begin,old_end,revisions,old_cursor_start;
    short delta,remaining;
    WSByte row,dirty=24,whole,mark_cursor,slots;
    if(!v->valid)return;
    mark_cursor=(WSByte)(v->revision==n->revision && v->position!=n->position && v->cursor_row<24);
    old_cursor_start=v->cursor_row<24?v->rows[v->cursor_row].start:0;
    if(v->revision!=n->revision) {
        delta=(short)(n->size-v->size);begin=n->edit_begin;old_end=n->edit_old_end;
        revisions=n->revision-v->revision;
        if(revisions>1 && n->edit_begin>=v->position) { /* Ctrl-I inserts/overwrites several spaces. */
            begin=v->position;old_end=begin+revisions-delta;
        }
        for(row=v->first;row<24;++row)if(v->rows[row].valid &&
            begin>=v->rows[row].start && (begin<v->rows[row].next ||
            (begin==v->size && v->rows[row].next==v->size))) {dirty=row;break;}
        if(dirty==24){ws_view_invalidate(v);return;}
        whole=(WSByte)(begin==v->rows[dirty].start && old_end==v->rows[dirty].next);
        if(n->edit_lines==WS_EDIT_UNKNOWN){ws_view_invalidate(v);return;}
        remaining=n->edit_lines;
        row=dirty+1;if(remaining<0 && whole)row=dirty;
        slots=24-row;
        /* Reflow may add/remove several rows. Shift only the visible band;
         * retained rows below it still refer to unchanged source text. */
        while(remaining && slots--) {
            if(remaining>0){insert(v,s,row);--remaining;}
            else {remove_line(v,s,row);++remaining;}
        }
        for(row=v->first;row<24;++row)if(v->rows[row].valid) {
            WSViewRow *r=v->rows+row;
            if(r->start>=old_end) {
                r->start+=delta;r->next+=delta;
                r->line_before+=n->edit_lines;r->line_after+=n->edit_lines;
            } else if(r->next>begin)r->valid=0;
        }
        v->rows[dirty].valid=0;
    }
    if(v->rows[v->first].valid && v->rows[v->first].start==n->view_start)goto finish;
    /* One-row viewport movement uses a single terminal operation. Larger
     * jumps rebuild their rows; the status and ruler remain above this band. */
    if(v->first<23 && v->rows[v->first+1].valid &&
       v->rows[v->first+1].start==n->view_start)remove_line(v,s,v->first);
    else if(v->rows[v->first].valid && n->view_start<v->rows[v->first].start &&
            ws_nav_next_line(n,n->view_start)==v->rows[v->first].start)insert(v,s,v->first);
    else if(v->rows[v->first].valid && v->rows[v->first].start!=n->view_start)ws_view_invalidate(v);
finish:
    if(mark_cursor)for(row=v->first;row<24;++row)
        if(v->rows[row].valid && v->rows[row].start==old_cursor_start) {v->rows[row].valid=0;break;}
}
