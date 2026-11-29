/* Disk cache reads run in their own OS-9 subroutine, with the document and
 * editor state continuously mapped. Source bytes, including CR, stay intact. */
#include "ws_extra_common.h"
#include "ws_disk_io.h"
static int load_window(WSExtra *api,WSOffset target,WSWord behind,WSByte keep_view)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;
    WSOffset start=target>behind?target-behind:0UL,old=d->base,p,view=d->base+n->view_start,line=d->line;
    WSByte prior=10,c,look=0,counts[513];WSWord count=0,skip=0,i,part,request;DiskIO io;int got=0;
    if(target>d->total)target=d->total;
    if(keep_view && view<start)start=view;
    if(!disk_open(api,&io))return 0;
    if(start && (disk_read(&io,start-1,&prior,1)!=1)){disk_close(&io);return 0;}
    /* One byte of lookahead distinguishes a complete CR from half a CR/LF. */
    while(count<WS_WINDOW_BYTES && (got=disk_read(&io,start+count,api->scratch+count,WS_WINDOW_BYTES-count))>0)count+=got;
    if(got<0){disk_close(&io);return 0;}
    if(count==WS_WINDOW_BYTES && start+count<d->total && disk_read(&io,start+count,&look,1)!=1){disk_close(&io);return 0;}
    if(d->patch_head==WS_PATCH_NONE && !(d->owned&(1<<d->slot)))for(i=0;i<count;++i)if(api->scratch[i]==26){count=i;d->total=start+count;if(target>d->total)target=d->total;break;}
    prior&=127;
    if(start && prior==13 && (api->scratch[0]&127)==10)skip=1;
    else if(start && prior!=10 && prior!=13) {
        while(skip<count) {
            c=api->scratch[skip++]&127;
            if(c==10)break;
            if(c==13){if(start+skip<d->total && ((skip<WS_WINDOW_BYTES?api->scratch[skip]:look)&127)==10)++skip;break;}
        }
    }
    if(start+skip>target){disk_close(&io);return -1;}
    if(start+count<d->total) {
        while(count>skip) {
            c=api->scratch[count-1]&127;
            if(c==10 || (c==13 && ((count==WS_WINDOW_BYTES?look:api->scratch[count])&127)!=10))break;
            --count;
        }
    }
    if(count<=skip && target<d->total){disk_close(&io);return -1;}
    count-=skip;memmove(api->scratch,api->scratch+skip,count);start+=skip;
    p=start<old?start:old;
    while(p<(start>old?start:old)) {
        WSOffset remaining=(start>old?start:old)-p;
        part=remaining>512?512:(WSWord)remaining;request=part+(p+part<d->total?1:0);
        if(disk_read(&io,p,counts,request)!=request){disk_close(&io);return 0;}
        for(i=0;i<part;++i) {
            c=counts[i]&127;
            if(c==10 || (c==13 && (p+i+1==d->total || (counts[i+1]&127)!=10))) {
                if(start>old)++line;else --line;
            }
        }
        p+=part;
    }
    if(disk_close(&io))return 0;
    memcpy(n->text,api->scratch,count);n->size=count;n->position=(WSWord)(target-start);
    n->view_start=keep_view && view>=start && view<start+count?(WSWord)(view-start):0;
    d->base=start;d->line=line;d->cached=d->observed=count;d->revision=n->revision;d->error=d->dirty=0;
    ++d->loads;api->inspector[84]=(WSByte)(d->loads>>8);api->inspector[85]=(WSByte)d->loads;project(api);api->clear();return 1;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;
    WSByte i,owned,reload=(WSByte)(token==WS_DISK_RELOAD || token==0x0216 || token==0x659d);
    int result=load_window(api,api->state->disk_target,api->state->disk_behind,api->state->disk_keep_view);
    if(result!=1) {
        if(reload) {
            owned=d->owned;
            for(i=0;i<2;++i)if((owned&(1<<i)) && strcmp(d->names[i],api->state->disk_undo.names[i])) {
                file_delete(api,d->names[i]);owned&=(WSByte)~(1<<i);
            }
            if((owned&4) && strcmp(d->patch_name,api->state->disk_undo.patch_name)){file_delete(api,d->patch_name);owned&=251;}
            *d=api->state->disk_undo;d->owned|=owned;
        }
        if(result<0)notice(api,"Line exceeds the disk editing window. Text unchanged.");else disk_notice(api,WS_STORE_IO);
        return reload?0:1;
    }
    if(reload) {
        if(api->state->disk_action){n->modified=1;++n->revision;}
        d->revision=n->revision;n->block_hidden=0;
    }
    return 1;
}
