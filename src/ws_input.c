/* Normalize terminal input when it is collected, before a repaint or a later
 * key release can change SS.KySns. Keep this queue outside WS's key tables. */
#include "ws_input.h"
int ws_input_full(const WSInput *i) {WSByte next=i->tail+1;next&=127;return next==i->head;}
int ws_input_take(WSInput *i,WSByte *c)
{
    if(i->head==i->tail)return 0;
    *c=i->bytes[i->head];i->head=(i->head+1)&127;return 1;
}
/* Only primary navigation/cancel repeats are lossy. Prefix/quote arguments and all
 * text/editing bytes retain FIFO ordering and normal full-queue backpressure. */
static const WSByte kind[32]={
    0,1,0,1,1,1,1,0,0,0,2,2,0,0,0,2,
    2,2,1,1,0,1,0,1,1,0,1,0,0,0,0,0
};
static void put(WSInput *i,WSByte c)
{
    WSByte flags=c<32?kind[c]:0;
    if(ws_input_full(i))return;
    if(!i->prefix && flags==1 && i->tail!=i->head &&
       i->bytes[(i->tail-1)&127]==c)return;
    i->prefix=i->prefix?0:flags&2;
    i->bytes[i->tail]=c;i->tail=(i->tail+1)&127;
}
void ws_input_byte(WSInput *i,WSByte c,WSByte sense)
{
    /* SCF sends ENQ for CoCo BREAK. Treat it as a complete Escape, even
     * inside editor dialogs; genuine Ctrl-E and Up keep their meanings. */
    if(c==5 && !(sense&10)) {
        if(i->escape==3 && i->head!=i->tail)i->tail=(i->tail-1)&127;
        i->escape=i->arrow=i->prefix=0;put(i,21);return;
    }
    if(i->escape==1) {
        i->escape=0;
        if(c=='[' || c=='O'){i->escape=2;return;}
    } else if((i->escape&3)==2) {
        if(c==';'){i->escape=6;return;}
        if(c>='0' && c<='9') {
            if(i->escape==6){i->escape=2;if(c>='5' && c<='8')i->escape=10;}
            return;
        }
        if(c=='?')return;
        {static const WSByte arrows[8]={5,24,4,19,5,24,7,31};
         WSByte control=i->escape&8;
         i->escape=0;c-='A';if(c>3)return;
         c=arrows[c+(control>>1)];
         if(c!=7 && c!=31)i->escape=3;}
        put(i,c);return;
    } else if(i->escape==3) {
        i->escape=0;
        /* Escape cancels an unconsumed CSI arrow. Keep the cancel itself
         * immediate, including a standalone Escape in a filename prompt. */
        if(c==27 && i->head!=i->tail)i->tail=(i->tail-1)&127;
    }
    if(c==27){put(i,21);i->escape=1;return;}
    /* SCF queues bytes, but SS.KySns describes keys held now. Retain the
     * last arrow until the caller observes an empty, released keyboard. */
    if(sense&120)i->arrow=sense&120;else sense|=i->arrow;
    if(c<32) {
        /* Bit 0 protects genuine Ctrl-I/L and distinct control-letter codes. */
        static const WSByte masks[32]={
        0,0,0,0,0,0,0,0,32,65,16,0,9,0,0,0,
        32,64,16,8,0,0,0,0,33,65,17,0,8,0,0,0 };
        static const WSByte normal[32]={
        0,0,0,0,0,0,0,0,19,4,24,0,5,0,0,0,
        31,7,24,5,0,0,0,0,19,4,24,0,5,0,0,0 };
        WSByte mask=masks[c];
        if((mask&sense&120) && (!(mask&1) || !(sense&2) || (sense&1)))c=normal[c];
    }
    /* Unmodified vertical arrows may already be released when a queued byte
     * becomes readable. Real Ctrl-J/L carry the sampled CTRL modifier. */
    if(!(sense&2)){if(c==12)c=5;else if(c==10)c=24;}
    put(i,c);
}
