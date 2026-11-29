#include "ws_row.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif

typedef struct {
    WSRow *row;
    const WSRowInput *input;
    WSByte cursor_window_open;
    WSByte markers_seen;
} RowContext;

static void pump(void *context,WSCharacter *display) {(void)context;(void)display;}

/* Native block spans/markers are handled at source boundaries below.
 * Style records and paragraph-formatting events remain outside this entry. */
static WSByte selected(const WSRowInput *in,WSWord position,WSWord column)
{
    return (WSByte)(in->block_visible && position>=in->block_begin && position<in->block_end &&
        (!in->block_columns || (column>=in->block_left && column<in->block_right))?128:0);
}
static void boundary(void *context,WSCharacter *display)
{
    RowContext *c=(RowContext *)context;
    if(c->input->block_columns)display->run->attributes=selected(c->input,c->row->last_position,display->run->column);
}

static void capture_cursor(void *context,WSCharacter *display,WSByte column)
{
    RowContext *c=(RowContext *)context;
    ws_cursor_capture(display,c->input->cursor,column,(WSByte)(column!=display->run->shown));
    if(!c->input->cursor->suppressed)c->row->cursor_found=1;
}

/* $5BDA..$5C12, with the document window adapter supplying native offsets. */
static void record_position(void *context,WSCharacter *display)
{
    RowContext *c=(RowContext *)context;
    WSWord column;
    if(!c->input->cursor_line)return;
    c->row->cursor_source_position=c->row->last_position;
    if(!display->cursor_scroll)return;
    column=ws_cursor_map_column(display,display->run->column,
        (WSByte)(display->map_offset-c->input->options->scroll_padding));
    c->row->retained_column=(column&0x8000)?(WSWord)0:column;
}

static int fetch(RowContext *c,WSWord *position,WSByte *value,WSByte save_position)
{
    const WSRowInput *in=c->input;
    if(save_position)c->row->last_position=*position;
    c->row->run.attributes=selected(in,*position,c->row->run.column);
    if(*position==in->cursor_byte) {c->row->run.cursor_pending=255;c->cursor_window_open=1;}
    if(*position>=in->size)return 0;
    *value=in->text[(*position)++];return 1;
}

/* $5A8D initializes the row; source-boundary spans supply block attributes. */
static void reset_boundary(WSRow *row)
{
    row->run.boundary_distance=row->run.style_distance=255;
    row->display.style_hold=0;row->run.attributes=0;
}

/* Original marker records at $82EA/$82EE supply <B>/<K> decorations
 * while the two endpoints do not yet form a visible selection. They take
 * display cells, never document columns or source bytes. */
static void markers(RowContext *c,const WSCharacterIO *io,WSWord position)
{
    WSByte bit,pending;
    const WSRowInput *in=c->input;
    for(bit=1;bit<=2;bit<<=1)if((in->block_markers&bit) && !(c->markers_seen&bit) &&
        position==(bit==1?in->block_begin:in->block_end)) {
        c->markers_seen|=bit;
        pending=c->row->run.cursor_pending;c->row->run.cursor_pending=0;
        ws_character_decoration(&c->row->display,io,188);
        ws_character_decoration(&c->row->display,io,(WSByte)(bit==1?194:203));
        ws_character_decoration(&c->row->display,io,190);
        c->row->run.cursor_pending=pending;
    }
}

int ws_row_render(WSRow *row,const WSRowInput *in,WSByte *line,WSByte *map)
{
    const WSRowOptions *o=in->options;
    WSCharacterIO io;
    RowContext context;
    WSWord position,available,scroll;
    WSByte first,value,fill,consumed,written,done,more,record_end,i;
    if(o->width<5 || o->width>80 || o->scroll_padding<2 || o->scroll_padding>o->width-3 || in->start>in->size)return 0;
    context.row=row;context.input=in;
    io.context=&context;io.pump=pump;io.boundary=boundary;io.cursor=capture_cursor;io.retain_cursor=record_position;
    row->source_flags=in->flags;row->restarts=0;scroll=in->horizontal_scroll;
    /* $566A requests a fresh $5683 pass using the saved source position. */
    do {
        if(row->restarts>32)return 0;
        memset(&row->run,0,sizeof(row->run));memset(&row->display,0,sizeof(row->display));
        row->display.run=&row->run;row->display.line=line;row->display.map=map;
        row->display.control_classes=o->control_classes;row->display.width=o->width;
        row->display.show_controls=o->show_controls;row->display.keep_mask=o->keep_mask;
        row->display.soft_marker=o->soft_marker;row->display.hidden_space=o->hidden_space;row->display.overflow_base=o->overflow_marker;
        row->display.row_matches_cursor=in->cursor_line;
        row->run.horizontal_scroll=scroll;row->run.visible_started=scroll?0:255;
        row->run.space_left=o->width;row->run.overflow_marker=o->overflow_marker;row->run.end_marker=32;
        row->cursor_found=0;row->end_flags=16;reset_boundary(row);
        position=in->start;context.cursor_window_open=0;context.markers_seen=0;
        /* $56EE's lookahead leaves the source stack position unchanged. */
        available=position;fetch(&context,&available,&first,1);
        done=0;fill=32;record_end=1;
        if(in->flags&4) {ws_text_end_marker(&row->run,o->special_marker);done=1;}
        while(!done) {
            markers(&context,&io,position);
            row->run.attributes=selected(in,position,row->run.column);
            available=in->size-position;
            if(in->block_columns && position>=in->block_begin && position<in->block_end && row->run.column<in->block_left &&
               in->block_left-row->run.column<available)available=in->block_left-row->run.column;
            if(in->block_visible && position<in->block_begin && in->block_begin-position<available)
                available=in->block_begin-position;
            if((in->block_markers&1) && position<in->block_begin && in->block_begin-position<available)
                available=in->block_begin-position;
            if((in->block_markers&2) && position<in->block_end && in->block_end-position<available)
                available=in->block_end-position;
            if(!context.cursor_window_open && position==in->cursor_byte)available=0;
            if(in->cursor_byte>position && in->cursor_byte-position<available)available=in->cursor_byte-position;
            row->run.remaining=(WSByte)available;
            written=row->run.shown;
            consumed=ws_text_copy_run(&row->run,in->text+position,line+row->display.line_offset,map+row->display.map_offset);
            written=row->run.shown-written;
            row->display.line_offset+=written;row->display.map_offset+=written;position+=consumed;
            /* $57D7/$57DA: native source boundaries replace the original
             * marker-record frame choreography. */
            boundary(&context,&row->display);
            while(--row->run.boundary_distance==0) {
                reset_boundary(row);
            }
            markers(&context,&io,position);
            more=(WSByte)fetch(&context,&position,&value,1);
            if(!more) {
                ws_text_end_marker(&row->run,o->eof_marker);row->end_flags|=2;done=1;
            } else if(value==13 || value==141) {
                ws_text_end_marker(&row->run,value==13?o->cr_marker:o->soft_cr_marker);
                more=(WSByte)fetch(&context,&position,&value,0);
                if(more && value==10) {}
                else if(more && value==138) {if(o->paging)--position;}
                else {
                    if(more)--position;
                    ws_text_end_marker(&row->run,o->bad_cr_marker);row->end_flags|=64;
                }
                done=1;
            } else if(value==10 || value==138) {
                if(value==138 && o->paging) {ws_text_end_marker(&row->run,o->page_marker);fill=o->page_fill;record_end=0;}
                else ws_text_end_marker(&row->run,o->lf_marker);
                done=1;
            } else if((value&127)==12 && o->paging) {
                ws_character(&row->display,&io,12);
                if(row->display.restart)break;
                row->end_flags|=32;ws_text_end_marker(&row->run,o->page_marker);fill=o->page_fill;record_end=0;done=1;
            } else {
                ws_character(&row->display,&io,value&127);
                if(row->display.restart)break;
            }
        }
        if(!row->display.restart) {
            if(record_end && !row->display.cursor_scroll)record_position(&context,&row->display);
            row->display.advance=0;
            if(!(in->flags&2) && row->run.cursor_pending)capture_cursor(&context,&row->display,row->run.shown);
        }
        if(row->display.restart) {
            scroll=row->run.horizontal_scroll;row->source_flags&=127;++row->restarts;
        }
    } while(row->display.restart);
    row->next=position;
    line[row->display.line_offset]=0;
    ws_text_fill_tail(&row->run,fill,line+row->display.line_offset);
    if(in->block_columns)for(i=row->run.shown;i<o->width;++i)
        line[i]=(WSByte)((line[i]&127)|selected(in,in->start,row->run.column+i-row->run.shown));
    return 1;
}
