#include "ws_patch.h"
static WSOffset get32(const WSByte *p)
{return ((WSOffset)p[0]<<24)|((WSOffset)p[1]<<16)|((WSWord)p[2]<<8)|p[3];}
static void put32(WSByte *p,WSOffset n)
{p[0]=(WSByte)(n>>24);p[1]=(WSByte)(n>>16);p[2]=(WSByte)(n>>8);p[3]=(WSByte)n;}
void ws_patch_encode(WSByte *out,const WSPatch *p)
{
    out[0]='W';out[1]='S';out[2]='P';out[3]=1;
    put32(out+4,p->previous);put32(out+8,p->at);
    out[12]=(WSByte)(p->removed>>8);out[13]=(WSByte)p->removed;
    out[14]=(WSByte)(p->added>>8);out[15]=(WSByte)p->added;
}
int ws_patch_decode(const WSByte *in,WSPatch *p)
{
    if(in[0]!='W' || in[1]!='S' || in[2]!='P' || in[3]!=1)return 0;
    p->previous=get32(in+4);p->at=get32(in+8);
    p->removed=((WSWord)in[12]<<8)|in[13];p->added=((WSWord)in[14]<<8)|in[15];return 1;
}
/* Walk immutable replacements backwards to a contiguous source/log span.
 * There is no fixed piece-table capacity and no whole-file eviction copy. */
int ws_patch_resolve(void *context,WSPatchRead read,WSOffset head,WSOffset total,WSOffset position,WSPatchMap *map)
{
    WSPatch p;WSOffset span;
    if(position>=total)return 0;
    span=total-position;
    while(head!=WS_PATCH_NONE) {
        if(!read(context,head,&p) || (p.previous!=WS_PATCH_NONE && p.previous>=head))return -1;
        if(position<p.at) {if(p.at-position<span)span=p.at-position;}
        else if(position-p.at<p.added) {
            if(p.added-(position-p.at)<span)span=p.added-(position-p.at);
            map->physical=head+WS_PATCH_HEADER+position-p.at;map->span=span;map->patch=1;return 1;
        } else position=position-p.added+p.removed;
        head=p.previous;
    }
    map->physical=position;map->span=span;map->patch=0;return 1;
}
void ws_patch_mark(WSDisk *d,WSWord begin,WSWord end,WSWord size,WSWord revision)
{
    short delta=(short)(size-d->observed);WSWord next;
    if((WSWord)(revision-d->revision)!=1){begin=0;end=d->observed;}
    if(!d->dirty){d->dirty_begin=begin;d->dirty_old_end=end;d->dirty_new_end=end+delta;}
    else {
        next=d->dirty_new_end;
        if(begin<d->dirty_begin)d->dirty_begin=begin;
        if(end>next)d->dirty_old_end+=end-next;
        d->dirty_new_end=(end>next?end:next)+delta;
    }
    d->dirty=1;
}
