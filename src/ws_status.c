/* Original resident $287A..$28B7, $28E9..$28F2, $2855..$2879.
 * Unlike the message parser, the status builder renders control characters
 * literally and uses backslash to request an attributed space.
 */
#include "ws_status.h"

void ws_status_character(WSStatusBuffer *buffer, WSByte value)
{
    if (!value) return;
    if (value<32) {
        ws_status_character(buffer,'^');
        value+=64;
    }
    if (value=='\\') value=32 ^ buffer->attribute_mask;
    else if (value!=32) value^=buffer->attribute_mask;
    value&=buffer->keep_mask;
    buffer->data[buffer->length]=value;
    /* $28AE's comparison permits the pointer at limit to advance once. */
    if (buffer->length<=buffer->limit) ++buffer->length;
}

void ws_status_string(WSStatusBuffer *buffer,const WSByte *text)
{
    while (*text) ws_status_character(buffer,*text++);
}

void ws_status_pad(WSStatusBuffer *buffer,WSByte column)
{
    do { ws_status_character(buffer,32); } while(buffer->length<=column);
}

void ws_status_word(WSStatusBuffer *buffer,WSWord value)
{
    ws_status_character(buffer,(WSByte)value);
    ws_status_character(buffer,(WSByte)(value>>8));
}

/* $2813..$282D. Each recorded word emits low byte before high byte. */
void ws_status_prefix(WSStatusBuffer *buffer,const WSOpeningStatus *state)
{
    if(state->previous_visible) ws_status_word(buffer,state->previous_keys);
    ws_status_word(buffer,state->current_keys);
    ws_status_character(buffer,state->third_key);
    ws_status_pad(buffer,7);
}

/* $28D8 resolves a relative reference in the resident UI resource. */
static void status_reference(WSStatusBuffer *buffer,const WSByte *text,WSWord offset)
{
    WSWord displacement=text[offset] | ((WSWord)text[offset+1]<<8);
    ws_status_string(buffer,text+offset+displacement);
}

/* Non-editing branch of $27BA..$280B. Caller handles refresh scheduling;
 * the editor's $60FC branch remains separate until recovered. */
void ws_status_opening(WSStatusBuffer *buffer,const WSOpeningStatus *state,
                       const WSByte *resident_text,WSByte width)
{
    buffer->length=0;
    ws_status_prefix(buffer,state);
    if(state->print_paused) status_reference(buffer,resident_text,0x0868 - 0x0834);
    if(state->printing) {
        ws_status_character(buffer,32);
        if(state->document) status_reference(buffer,resident_text,0x086a - 0x0834);
        status_reference(buffer,resident_text,0x086c - 0x0834);
        ws_status_string(buffer,state->printing_name);
    }
    status_reference(buffer,resident_text,0x086e - 0x0834);
    ws_status_pad(buffer,width);
}

/* $187E/$1888 and editor $6227/$6233: decimal with minimum field width. */
static void status_decimal(WSStatusBuffer *buffer,unsigned long number,WSByte minimum)
{
    WSByte digits[10],count=0;
    do { digits[count++]=(WSByte)(number%10)+'0'; number/=10; } while(number);
    while(count<minimum) digits[count++]='0';
    while(count) ws_status_character(buffer,digits[--count]);
}

/* $28B8/$2847: common blank and width-dependent field alignment. */
static void editor_label(WSStatusBuffer *buffer,const WSEditorStatus *state,
                          const WSByte *text,WSByte width,WSByte column,WSWord offset)
{
    if(!state->common.print_paused &&
       (!(state->spacing_option&254) || !(state->insert&state->margin_release)))
        ws_status_character(buffer,32);
    ws_status_pad(buffer,(WSByte)(column+(width>=80?16:0)));
    status_reference(buffer,text,offset);
}

/* Editor $60FC..$6226 with the common $27BA..$280B prefix and padding.
 * Arithmetic used for the filename-fit decision is intentionally byte-sized.
 */
void ws_status_editor_fields(WSStatusBuffer *buffer,WSEditorStatus *state,
                      const WSByte *resident_text,const WSByte *editor_text,
                      const WSByte *fcb_name,WSByte width,WSStatusFields *fields)
{
    WSByte budget,insert,i;
    WSWord column;
    unsigned long character;
    buffer->length=0;
    ws_status_prefix(buffer,&state->common);
    if(state->common.print_paused) status_reference(buffer,resident_text,0x0868 - 0x0834);
    insert=state->insert;
    budget=(WSByte)(((state->spacing_option&254)?254:0)+insert);
    if(state->margin_release) --budget;
    if(state->notification) { budget=253;insert=0; }
    budget=(WSByte)((((WSByte)(state->common.print_paused*2+budget)*2+
                       state->fit_adjustment)*2+insert)*2);
    for(i=0;i<11;++i) if(fcb_name[i]!=32) --budget;
    budget+=width;
    /* JM after CPI $27 tests the sign of the wrapped subtraction. */
    if(!((WSByte)(budget-39)&128)) {
        ws_status_character(buffer,32);
        ws_status_string(buffer,state->filename);
    }
    editor_label(buffer,state,editor_text,width,0,
                 (state->page_option&state->page_option_mask)?0:4);
    if(fields)fields->start[0]=(WSByte)buffer->length;
    if(state->page_option&state->page_option_mask) {
        status_decimal(buffer,(WSWord)(state->page+1),1);
        if(fields)fields->length[0]=(WSByte)(buffer->length-fields->start[0]);
        status_reference(buffer,editor_text,2);
        if(fields)fields->start[1]=(WSByte)buffer->length;
        status_decimal(buffer,(WSWord)(state->page_line+1),1);
    } else {
        character=((0UL-state->negative_file_character)&0xffffffUL)+1;
        character&=0xffffffUL;
        status_decimal(buffer,character,1);
        if(fields)fields->length[0]=(WSByte)(buffer->length-fields->start[0]);
        status_reference(buffer,editor_text,6);
        if(fields)fields->start[1]=(WSByte)buffer->length;
        status_decimal(buffer,(WSWord)(state->file_line+1),1);
    }
    if(fields)fields->length[1]=(WSByte)(buffer->length-fields->start[1]);
    status_reference(buffer,editor_text,8);
    column=state->column+1;
    /* Original $61A6 tests H's sign, preserving the complete word. */
    if(column&0x8000) {
        column=(WSWord)(0-column);
        ws_status_character(buffer,'-');
    }
    if(fields)fields->start[2]=(WSByte)buffer->length;
    status_decimal(buffer,column,2);
    if(fields)fields->length[2]=(WSByte)(buffer->length-fields->start[2]);
    ws_status_character(buffer,state->column_marker);
    if(state->notification) {
        ws_status_pad(buffer,(WSByte)(43+(width>=80?16:0)));
        ws_status_string(buffer,state->notification);
        state->notification_column=buffer->length<<8;
    } else {
        if(!(state->insert&state->margin_release)) ws_status_character(buffer,32);
        if(state->margin_release) editor_label(buffer,state,editor_text,width,28,10);
        if(state->decimal) editor_label(buffer,state,editor_text,width,28,14);
        if(state->insert) editor_label(buffer,state,editor_text,width,37,12);
        /* JM is a signed comparison of the 8-bit subtraction, as above. */
        if(!((WSByte)(state->spacing_option-2)&128)) {
            editor_label(buffer,state,editor_text,width,48,18);
            ws_status_character(buffer,state->spacing_option|48);
        }
    }
    ws_status_pad(buffer,width);
}
void ws_status_editor(WSStatusBuffer *buffer,WSEditorStatus *state,
                      const WSByte *resident_text,const WSByte *editor_text,
                      const WSByte *fcb_name,WSByte width)
{
    ws_status_editor_fields(buffer,state,resident_text,editor_text,fcb_name,width,0);
}
