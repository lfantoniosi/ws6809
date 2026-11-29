#define WS_PROMPT_CLEAR_SCREEN
#include "ws_extra_common.h"
#include "ws_disk_io.h"
#include "ws_disk_transaction.h"
static int block(WSExtra *api,WSByte operation)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;DiskIO io;WSStream s;
    WSOffset size,target=d->base+n->position,cursor,count=d->end-d->begin,p;WSByte i;int error;
    if(d->flags!=3 || d->begin>=d->end || (operation!=2 && target>=d->begin && target<d->end))return disk_notice(api,WS_STORE_RANGE);
    /* Validate growth before opening/truncating any destination. */
    if(operation==1 && count>api->state->disk_limit-(d->total+n->size-d->cached))return disk_notice(api,WS_STORE_LIMIT);
    api->state->disk_undo=*d;
    if(!transaction(api,&io,&s))return disk_notice(api,WS_STORE_IO);
    error=ws_store_block(&s,d->total,d->begin,d->end,target,operation,api->state->disk_limit,&size,&cursor);
    if(!publish(api,&io,error,size))return 1;
    for(i=0;i<12;++i)if(d->saved_flags&(1<<i)) {
        p=d->saved[i];
        if(operation==2)p=ws_store_rebase(p,d->begin,d->end,d->begin,1);
        else if(operation==1)p=ws_store_rebase(p,target,target,target+count,1);
        else if(p>=d->begin && p<d->end)p=cursor+p-d->begin;
        else if(target<d->begin && p>=target && p<d->begin)p+=count;
        else if(target>d->end && p>=d->end && p<target)p-=count;
        d->saved[i]=p;
    }
    d->saved[11]=target;d->saved_flags|=2048;d->begin=cursor;d->end=cursor+(operation==2?0UL:count);d->flags=operation==2?0:3;
    d->base=d->line=0;
    api->state->disk_target=cursor;api->state->disk_action=1;return 3;
}

int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSDisk *d=&api->state->disk;char name[66];
    if(token==WS_DISK_FLUSH || token==WS_SAVE || token==0x020a)return 256+WS_SAVEFILE;
    return block(api,token==0x020c?0:token==0x020e?1:2);
}
