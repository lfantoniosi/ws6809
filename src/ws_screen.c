#include "ws_screen.h"

static void output(WSScreen *screen, WSByte value)
{
    screen->output(screen->context, value);
}

/* $20FD/$2281/$228D, configured strings at $0267/$026E. */
void ws_screen_attribute(WSScreen *screen, WSByte value)
{
    if ((screen->attribute ^ value) & 128) {
        screen->attribute = value;
        if (!screen->suppressed) {
            output(screen, 31);
            output(screen, (value & 128) ? 32 : 33);
        }
    }
}

/* $22C7/$22F2 and the installed $0234/$0247/$0248 sequence.
 * $2198 suppresses redundant positioning; direct $22C7 does not.
 */
void ws_screen_position(WSScreen *screen, WSByte row, WSByte column, WSByte force)
{
    if (!force && screen->row == row && screen->column == column)
        return;
    screen->row = row;
    screen->column = column;
    ws_screen_attribute(screen, 0);
    output(screen, 2);
    output(screen, (WSByte)(column + 32));
    output(screen, (WSByte)(row + 32));
}

/* $2018/$203A: terminal bytes and the separate screen image must both be
 * maintained. Suppression skips terminal byte/attribute output, not updates.
 */
void ws_screen_raw(WSScreen *screen, WSByte value)
{
    WSByte ascii = value & 127;
    WSWord index, end;
    if (!screen->suppressed) {
        if (value == 32)
            screen->pump(screen->context);
        if (value >= 32)
            ws_screen_attribute(screen, value);
        output(screen, ascii); /* installed $0293 is zero */
    }
    if (ascii == 13) {
        screen->column = 0;
    } else if (ascii == 10) {
        if (screen->row + 1 < screen->height) {
            ++screen->row;
        } else {
            /* $208B..$20CA: retain attributes while moving the image. */
            end = (WSWord)(screen->height - 1) * screen->width;
            screen->pump(screen->context);
            for (index = 0; index < end; ++index)
                screen->cells[index] = screen->cells[index + screen->width];
            screen->pump(screen->context);
            for (; index < end + screen->width; ++index)
                screen->cells[index] = 32;
        }
    } else {
        index = (WSWord)screen->row * screen->width + screen->column;
        screen->cells[index] = value;
        ++screen->column;
    }
}

/* $2209: skip existing plain spaces, trim the remaining dirty span, and
 * preserve the final lower-right cell when the installed $028D is zero.
 */
void ws_screen_clear_eol(WSScreen *screen)
{
    WSWord first, end, index;
    WSByte column = screen->column;
    WSByte limit = screen->width;
    if (screen->row == screen->height - 1)
        --limit;
    if (column >= limit)
        return;
    first = (WSWord)screen->row * screen->width + column;
    end = (WSWord)screen->row * screen->width + limit;
    if (!screen->suppressed) {
        while (first < end && screen->cells[first] == 32) {
            ++first; ++column;
        }
        if (first == end)
            return;
        while (screen->cells[end - 1] == 32)
            --end;
        ws_screen_attribute(screen, 0);
        ws_screen_position(screen, screen->row, column, 0);
        output(screen, 4); /* installed erase-to-EOL sequence at $0250 */
    }
    for (index = first; index < end; ++index)
        screen->cells[index] = 32;
}

/* $1EC0: make room before $1E89/$1E9A advance to a new line. */
static void ensure_next_line(WSScreen *screen)
{
    if (screen->row + 1 >= screen->height) {
        ws_screen_raw(screen, 10);
        ws_screen_position(screen, (WSByte)(screen->row - 1), screen->column, 1);
    }
}

/* $1E89: unlike CR/LF, this clears the current line's remainder and then
 * addresses column zero of the following row. */
void ws_screen_next_line(WSScreen *screen)
{
    WSByte row;
    screen->pump(screen->context);
    ensure_next_line(screen);
    row = screen->row;
    ws_screen_clear_eol(screen);
    ws_screen_position(screen, (WSByte)(row + 1), 0, 1);
}

static WSWord advance(WSByte character, WSWord column)
{
    if (character >= 32)
        return column + 1;
    if (character == 9)
        return WS_TAB_NEXT(column);
    return column + 2;
}

/* $1E9A reserves the final column for a continuation marker. */
static void wrap_line(WSScreen *screen)
{
    ensure_next_line(screen);
    while (screen->column + 1 < screen->width)
        ws_screen_raw(screen, 32);
    if (screen->column + 1 == screen->width)
        ws_screen_raw(screen, '+');
    ws_screen_position(screen, (WSByte)(screen->row + 1), 0, 1);
}

/* $1FB6..$2011. Input already has the message-format attribute inversion
 * applied by $1EEE. Literal control characters are shown using caret notation.
 */
void ws_screen_glyph(WSScreen *screen, WSByte value)
{
    WSByte character, attribute;
    do {
        attribute = screen->attribute_mask & value;
        character = value & 127;
        if (character != 30 && character != 31)
            break;
        value = screen->soft_marker ^ attribute;
    } while (1);
    if (character == 127)
        character = '~';
    if (character != 13 && character != 10 &&
        screen->width < (WSByte)(advance(character, screen->column) + 1))
        wrap_line(screen);
    if (character == 9) {
        do {
            ws_screen_raw(screen, (WSByte)(32 | attribute));
        } while (screen->column & WS_TAB_MASK);
    } else if (character >= 32 || character == 10 || character == 13) {
        ws_screen_raw(screen, (WSByte)(character >= 32 ? character | attribute : character));
    } else {
        ws_screen_raw(screen, (WSByte)('^' | attribute));
        ws_screen_raw(screen, (WSByte)((character + 64) | attribute));
    }
}

/* $1E21..$1E7C: an already formatted status/editor row uses raw attributed
 * bytes. Find its changed interval, address it once, and update only that span.
 */
void ws_screen_line(WSScreen *screen, WSByte row, WSByte column, const WSByte *line, WSByte count)
{
    WSWord base = (WSWord)row * screen->width + column;
    WSByte first = 0, end = count, index;
    if (screen->suppressed) {
        for (index=0; index<count; ++index)
            screen->cells[base+index]=line[index];
        return;
    }
    while (first<end && screen->cells[base+first]==line[first]) ++first;
    if (first==end) return;
    while (screen->cells[base+end-1]==line[end-1]) --end;
    ws_screen_position(screen,row,(WSByte)(column+first),1);
    for (index=first; index<end; ++index) ws_screen_raw(screen,line[index]);
}

void ws_screen_insert_line(WSScreen *s,WSByte row)
{
    WSWord begin=(WSWord)row*s->width,end=(WSWord)s->height*s->width,p;
    if(row>=s->height)return;
    if(!s->suppressed){ws_screen_position(s,row,0,1);ws_screen_attribute(s,0);output(s,31);output(s,48);}
    for(p=end;p>begin+s->width;--p)s->cells[p-1]=s->cells[p-1-s->width];
    for(p=begin;p<begin+s->width;++p)s->cells[p]=32;
    /* Preserve WS's unwritten lower-right cell. */
    if(s->cells[end-1]!=32) {
        if(!s->suppressed){ws_screen_position(s,(WSByte)(s->height-1),(WSByte)(s->width-1),1);output(s,4);}
        s->cells[end-1]=32;
    }
    /* IL affects the whole OS-9 window, including any spare physical row
     * below WordStar's 24-line viewport. Do not leave shifted text there. */
    if(!s->suppressed) {
        WSByte spare;
        for(spare=s->height;spare<s->physical_height;++spare) {
            ws_screen_position(s,spare,0,1);output(s,4);
        }
    }
}
void ws_screen_delete_line(WSScreen *s,WSByte row)
{
    WSWord begin=(WSWord)row*s->width,end=(WSWord)s->height*s->width,p;
    if(row>=s->height)return;
    if(!s->suppressed){ws_screen_position(s,row,0,1);ws_screen_attribute(s,0);output(s,31);output(s,49);}
    for(p=begin;p+s->width<end;++p)s->cells[p]=s->cells[p+s->width];
    for(;p<end;++p)s->cells[p]=32;
}
