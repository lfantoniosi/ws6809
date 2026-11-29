#include "ws_extra_common.h"
#include "ws_disk_io.h"
#include "ws_paging.h"
static int flush_window(WSExtra *api)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;int error;
    if(!d->dirty)return 1;
    error=patch_commit(api,d->base+d->dirty_begin,d->dirty_old_end-d->dirty_begin,
        n->text+d->dirty_begin,d->dirty_new_end-d->dirty_begin);
    if(error){disk_notice(api,error);return 0;}
    d->cached=n->size;d->revision=n->revision;d->error=d->dirty=0;return 1;
}
static void post(WSExtra *api)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;WSOffset begin,end,new_end,p=d->base+n->position;WSByte i;
    if(d->revision!=n->revision) {
        begin=d->base+n->edit_begin;end=d->base+n->edit_old_end;
        new_end=end+n->size-d->observed;
        for(i=0;i<2;++i)if(d->flags&(1<<i)) {
            WSOffset *mark=i?&d->end:&d->begin;*mark=ws_store_rebase(*mark,begin,end,new_end,i);
        }
        for(i=0;i<12;++i)if(d->saved_flags&(1<<i))d->saved[i]=ws_store_rebase(d->saved[i],begin,end,new_end,1);
        ws_patch_mark(d,n->edit_begin,n->edit_old_end,n->size,n->revision);
        d->observed=n->size;d->revision=n->revision;
        if((n->column_mode && (d->token==0x020c || d->token==0x020e || d->token==0x0210)) || d->token==0x0208) {
            d->begin=d->base+n->block_begin;d->end=d->base+n->block_end;d->flags=n->block_flags;
        }
        project(api);
    }
    if(p!=d->before && d->token!=0x6b5c){d->saved[10]=d->before;d->saved_flags|=1024;}
}
/* Command implementation also used by the second disk overlay. */
#include "ws_disk_commands.h"
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;
    if(token==WS_DISK_CLOSE){if(d->active==1){if(d->owned&1)file_delete(api,d->names[0]);if(d->owned&2)file_delete(api,d->names[1]);if(d->owned&4)file_delete(api,d->patch_name);}memset(d,0,sizeof(*d));return 1;}
    if(token==WS_DISK_RELOAD) {
        return window_request(api,api->state->disk_target,WS_WINDOW_BEHIND,0);
    }
    if(token==WS_DISK_POST){post(api);return 1;}
    if(token==WS_DISK_FLUSH){if(!flush_window(api))return 0;return d->token==0x0106 && d->patch_head!=WS_PATCH_NONE?2:1;}
    if(token==WS_DISK_PRE) {
        WSOffset remaining=api->state->disk_limit-(d->total-d->cached+n->size);
        n->capacity=remaining>WS_TEXT_CAPACITY-n->size?WS_TEXT_CAPACITY:n->size+(WSWord)remaining;
        d->token=0;d->before=d->base+n->position;
        if(d->error==WS_STORE_IO)return 1;
        if(n->size>WS_WINDOW_GROW) {
            WSOffset target=d->base+n->position;
            if(!flush_window(api))return 0;return window_request(api,target,WS_WINDOW_BEHIND,1);
        }
        return 1;
    }
    {
        int need=ws_paging_need(api,(WSByte)(d->base!=0),(WSByte)(d->base+d->cached<d->total),token);
        if(need) {
            WSOffset target=d->base+n->position;
            WSWord behind=need<0?(token==0x6552?5632:4608):1024;
            if(!flush_window(api))return 1;return window_request(api,target,behind,1);
        }
    }
    return disk_command(api,token);
}
