/* Small, synchronous activity lamp. Disk callbacks never repaint document
 * rows. Advance once per 16 KiB of transfers, not once per byte/chunk. */
#include "ws_activity.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif
void ws_activity_event(WSActivity *a,WSByte mode,WSWord bytes)
{
    WSScreen *s=a->screen;
    WSByte row,column,attribute,line[8],old=a->modes;
    static const char wheel[]="|/-\\";
    if(!a->enabled)return;
    if(!mode) {
        if(!old)return;
        memcpy(line,a->saved,8);a->modes=0;a->bytes=0;
    } else {
        if(!old){memcpy(a->saved,s->cells,8);a->bytes=0;a->phase=0;}
        a->modes|=mode;
        if(bytes>=16384 || a->bytes>=16384-bytes){a->bytes=0;a->phase=(a->phase+1)&3;}
        else {a->bytes+=bytes;if(old==a->modes)return;}
        line[0]='['|128;line[1]=(a->modes&1?'R':' ')|128;
        line[2]=(a->modes&2?'W':' ')|128;line[3]=160;
        line[4]=(WSByte)wheel[a->phase]|128;line[5]=']'|128;line[6]=line[7]=160;
    }
    row=s->row;column=s->column;attribute=s->attribute;
    ws_screen_line(s,0,0,line,8);ws_screen_position(s,row,column,1);ws_screen_attribute(s,attribute);
    a->flush();
}
