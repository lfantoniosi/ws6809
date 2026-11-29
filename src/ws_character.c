#include "ws_character.h"

/* $55CA..$565D. A cell can advance the document column without being
 * visible, and a decoration can occupy a cell without advancing it.
 */
static void cell(WSCharacter *s,const WSCharacterIO *io,WSByte value)
{
    WSTextRun *r=s->run;
    WSByte column=(WSByte)r->column;
    if(s->advance) {
        ++r->column;
        if(!r->style_distance) --s->style_hold;
        --r->style_distance;
    }
    if(r->clipped) return;
    if(r->horizontal_scroll && !r->visible_started &&
       ((r->column&0x8000) || r->column<=r->horizontal_scroll)) return;
    r->visible_started=255;
    if(r->space_left==1) {
        s->overflowed=255;r->clipped=255;
        r->overflow_marker=s->overflow_base|r->attributes;
        if(!s->row_matches_cursor) return;
        r->clipped=s->cursor_recorded;
        if(s->cursor_recorded) {
            s->cursor_scroll=255;
            io->retain_cursor(io->context,s);
            return;
        }
        /* $5713 restarts this row's output at the native buffer beginnings. */
        r->shown=0;r->space_left=s->width;s->line_offset=s->map_offset=0;
    }
    s->map[s->map_offset++]=column;
    s->line[s->line_offset++]=value;
    ++r->shown;--r->space_left;
}

static void cursor_without_cell(WSCharacter *s,const WSCharacterIO *io)
{
    if(s->run->cursor_pending) io->cursor(io->context,s,s->run->shown);
}

/* $5408..$5426, after control presentation selected a printable byte. */
static void printable(WSCharacter *s,const WSCharacterIO *io,WSByte value,WSByte pump)
{
    if(pump) io->pump(io->context,s);
    if(value==127) value=126;
    cell(s,io,value^s->run->attributes);
    if(s->run->cursor_pending)
        io->cursor(io->context,s,(WSByte)(s->run->shown-1));
}

static void character(WSCharacter *,const WSCharacterIO *,WSByte,WSByte);

/* The installed $0A8D table names four control classes: 00 nonspacing,
 * 01 backspace, 03 spacing and 81 line control. Decode that application
 * classification directly instead of reproducing processor parity flags.
 */
static void character(WSCharacter *s,const WSCharacterIO *io,WSByte value,WSByte advance)
{
    WSByte kind,marker;
    s->advance=advance;
    if(value>=32) {
        printable(s,io,value,(WSByte)(value==32));
        return;
    }
    if(value==9) {
        do {
            character(s,io,32,255);
            if(s->restart) return;
            io->boundary(io->context,s);
            if(s->restart) return;
        } while(s->run->column&WS_TAB_MASK);
        return;
    }
    if(value==30) {
        if(!s->show_controls) { cursor_without_cell(s,io);return; }
        marker=s->soft_marker&s->keep_mask;
        character(s,io,marker,0);
        return;
    }
    if(value==31) {
        marker=s->soft_marker&s->keep_mask;
        character(s,io,marker,255);
        return;
    }
    kind=s->control_classes[value];
    if(kind==1) --s->run->column;
    if(s->show_controls) {
        character(s,io,'^',0);
        if(s->restart) return;
        character(s,io,(WSByte)(value+64),(WSByte)(kind==3?255:0));
        return;
    }
    if(value==s->hidden_space) printable(s,io,32,1);
    else if(value==6 || value==7) {
        marker=(WSByte)((value==6?165:189)&s->keep_mask);
        printable(s,io,marker,(WSByte)(!marker));
    } else cursor_without_cell(s,io);
}

void ws_character(WSCharacter *s,const WSCharacterIO *io,WSByte value)
{
    s->restart=0;character(s,io,value,255);
}

void ws_character_decoration(WSCharacter *s,const WSCharacterIO *io,WSByte value)
{
    s->restart=0;character(s,io,value,0);
}
