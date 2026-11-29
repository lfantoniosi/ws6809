#include "ws_text.h"

/* $5726..$57D6 and the offscreen branch at $5809..$5849. Source spans
 * stop before control/DEL bytes so the original slow path can handle them.
 */
WSByte ws_text_copy_run(WSTextRun *state,const WSByte *text,WSByte *line,WSByte *map)
{
    WSByte count=0,limit=state->remaining,visible;
    WSWord distance;
    if(state->attributes || state->cursor_pending) return 0;
    if(!state->clipped) {
        /* The original subtracts one after taking the minimum of these
         * three distances, then compares it with the segment length. */
        limit=state->boundary_distance;
        if(state->style_distance<limit) limit=state->style_distance;
        if(state->space_left<limit) limit=state->space_left;
        --limit;
        if(state->remaining<limit) limit=state->remaining;
    }
    visible=(WSByte)(!state->clipped && state->visible_started);
    if(!state->clipped && !state->visible_started) {
        distance=state->horizontal_scroll+1-state->column;
        /* $5816 uses FF for any nonzero high byte, not saturation to 255
         * before subtracting one. This leaves a maximum skip of 254. */
        count=(distance&0xff00)?255:(WSByte)distance;
        --count;
        if(count<limit) limit=count;
        count=0;
    }
    while(count<limit) {
        WSByte value=text[count]&127;
        if(value<32 || value==127) break;
        if(visible) {
            line[count]=value;
            map[count]=(WSByte)(state->column+count);
        }
        ++count;
    }
    if(visible) {
        state->shown+=count;
        state->space_left-=count;
    }
    state->remaining-=count;
    state->column+=count;
    state->boundary_distance-=count;
    state->style_distance-=count;
    return count;
}

/* $5893: a clipped row substitutes the overflow marker; a plain blank
 * requests no change to the marker selected by an earlier condition.
 */
void ws_text_end_marker(WSTextRun *state,WSByte marker)
{
    if(state->clipped) marker=state->overflow_marker;
    if(marker!=32) state->end_marker=marker;
}

/* $594F..$5961: retain the final cell for the end/overflow marker. */
void ws_text_fill_tail(const WSTextRun *state,WSByte fill,WSByte *line)
{
    WSByte remaining=state->space_left;
    while(--remaining) *line++=fill|state->attributes;
    *line=state->end_marker|state->attributes;
}
