#include "ws_ruler.h"

static WSByte tab_kind(const WSRuler *state,WSByte column)
{
    WSByte value=state->packed_tabs[column>>1];
    return (column&1 ? value : value>>4)&15;
}

/* $3133: formatting-enabled and margin-release are raw option bytes. */
static WSByte outside_tabs(const WSRuler *state)
{
    return (WSByte)(~state->format_option)|state->margin_release;
}

/* $62E7..$631E. Tabs override L/R markers. Tabs outside the margins have
 * their attribute inverted; the byte increment before testing R wraps.
 */
WSByte ws_ruler_glyph(const WSRuler *state,WSByte column)
{
    WSByte value=173,kind;
    if(column>=state->left_margin) {
        if(column==state->left_margin) value=204;
        if((WSByte)(column+1)<=state->right_margin) {
            if((WSByte)(column+1)==state->right_margin) value=210;
            kind=tab_kind(state,column);
            if(kind) return (WSByte)(kind==1 ? 161 : 163);
            return value;
        }
    }
    if(!outside_tabs(state)) return 32;
    kind=tab_kind(state,column);
    return kind ? (kind==1 ? 33 : 35) : 32;
}

/* $6268..$62E6. Build only the visible slice of the original ruler.
 * A zero byte extent denotes 256 columns. The final '+' marks clipping.
 * Row display ($2C97) remains the caller's native screen operation.
 */
int ws_ruler_build(WSRuler *state,WSByte *line)
{
    WSByte extent=state->right_margin,value;
    WSWord column,remaining,used=0;
    if(state->drawn) return 0;
    if(!state->enabled && !state->alternate) return 0;
    if(!state->enabled) {
        for(column=0;column+1<state->width;++column) line[column]=state->keep_mask&189;
        line[state->width-1]=32;
    } else {
        if(outside_tabs(state) && extent<state->last_tab) extent=state->last_tab;
        remaining=extent ? (WSWord)extent : (WSWord)256;
        column=state->horizontal_scroll;
        if(column<256 && column<remaining) {
            while(column<remaining) {
                value=ws_ruler_glyph(state,(WSByte)column);
                if(column<state->highlight_from) value&=127;
                line[used++]=value&state->keep_mask;
                ++column;
                if(column==remaining) break;
                if(used+1==state->width) { line[used++]='+';break; }
            }
        }
        while(used<state->width) line[used++]=32;
    }
    state->next_row=state->source_row+1;
    state->drawn=255;
    return 1;
}
