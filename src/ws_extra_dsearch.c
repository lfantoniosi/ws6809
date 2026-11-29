#include "ws_extra_common.h"
#include "ws_disk_io.h"
typedef struct {DiskIO io;int error;WSOffset base,total;WSWord size;WSByte backwards;WSByte *buffer;WSExtra *api;} Search;
static int get(Search *s,WSOffset p)
{
    int count;WSOffset base;
    if(p>=s->total)return -1;
    base=s->backwards?p&0xfffffe00UL:p;
    if(!s->size || p<s->base || p-s->base>=s->size) {
        count=disk_read(&s->io,base,s->buffer,512);
        if(count<=0){s->error=1;return -1;}
        s->size=(WSWord)count;s->base=base;
    }
    if(p-s->base>=s->size){s->error=1;return -1;}
    return s->buffer[(WSWord)(p-s->base)]&127;
}
static int upper(int c){return c>='a' && c<='z'?c-32:c;}
static int word(int c){c=upper(c);return (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_';}
static int match(Search *s,WSExtraState *state,WSOffset p,WSWord length)
{
    WSWord i;int a,b;
    if(length>s->total-p)return 0;
    if((state->find_options&4) && p && word(get(s,p-1)))return 0;
    for(i=0;i<length;++i){a=get(s,p+i);b=(WSByte)state->find[i];if(a<0)return 0;if(b==1)continue;
        if(state->find_options&2){a=upper(a);b=upper(b);}if(a!=b)return 0;}
    return !(state->find_options&4) || p+length==s->total || !word(get(s,p+length));
}
static void rollback(WSExtra *api)
{
    WSByte owned=api->state->disk.owned;
    api->state->disk=api->state->disk_undo;api->state->disk.owned|=owned;
}
static int failed(WSExtra *api,int error){rollback(api);return disk_notice(api,error);}
static int search_open(WSExtra *api,Search *s)
{
    WSDisk *d=&api->state->disk;
    s->api=api;s->total=d->total;s->error=0;s->size=0;s->backwards=api->state->find_options&1;s->buffer=api->scratch+512;return disk_open(api,&s->io);
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *state=api->state;WSDisk *d=&state->disk;WSNavigation *n=api->navigation;
    Search s;WSOffset p=d->base+n->position,last=p,total;WSWord length=(WSWord)strlen(state->find),replacement=(WSWord)strlen(state->replacement),remaining=state->find_repeats;
    WSByte found=0,changed=0,i,matches=0;int answer,error,done=0;
    WSByte spelling=(WSByte)(token==0x0214 || (token==0x659d && state->spell_active));
    if(spelling)state->spell_prompt=0;
    if(!length || !search_open(api,&s))return disk_notice(api,WS_STORE_IO);
    if(state->find_first && (state->find_options&8))p=state->find_options&1?d->total:0UL;
    else if(!state->find_first){if(state->find_options&1){if(!p)done=1;else --p;}else if(p<d->total)++p;else done=1;}
    d->saved[11]=d->base+n->position;d->saved_flags|=2048;state->disk_undo=*d;
    while(!done) {
        if(!match(&s,state,p,length)) {
            if(s.error)break;
            if(state->find_options&1){if(!p)break;--p;}else {if(p>=d->total)break;++p;}
            continue;
        }
        found=1;last=p;if(!state->replace_mode)break;
        /* Sparse replacements remain tiny records. Dense commands restart on
         * their immutable checkpoint and stream bounded chunks instead. */
        if((state->find_options&24)==24 && ++matches==16) {
            disk_close(&s.io);rollback(api);return 256+WS_REPLACE;
        }
        answer='y';
        if(!(state->find_options&16)) {
            api->position(1,0);api->clear_eol(api->screen);api->text(" REPLACE THIS OCCURRENCE? (Y/N; Ctrl-U stops) ");api->position(2,0);api->clear_eol(api->screen);
            for(i=0;i<60 && p+i<d->total;++i){int c=get(&s,p+i);api->glyph((WSByte)(c>=32 && c<127?c:'.'));}
            answer=api->key();if(answer<0 || answer==21 || answer==27)break;
        }
        if(answer=='y' || answer=='Y') {
            if(d->total-length+replacement>state->disk_limit){disk_close(&s.io);return failed(api,WS_STORE_LIMIT);}
            error=patch_commit(api,p,length,(const WSByte *)state->replacement,replacement);
            if(error){disk_close(&s.io);return failed(api,error);}
            d->begin=ws_store_rebase(d->begin,p,p+length,p+replacement,0);d->end=ws_store_rebase(d->end,p,p+length,p+replacement,1);
            for(i=0;i<12;++i)if(d->saved_flags&(1<<i))d->saved[i]=ws_store_rebase(d->saved[i],p,p+length,p+replacement,1);
            changed=1;
            disk_after_patch(&s.io,p,length,replacement,s.backwards);s.total=d->total;s.size=0;
        }
        if(!(state->find_options&8) && !--remaining)break;
        if(state->find_options&1){if(!p)break;--p;}
        else {p+=(answer=='y' || answer=='Y')?replacement:length;if(p>d->total)break;}
        if(api->pending()){api->key();break;}
    }
    disk_close(&s.io);
    if(s.error)return failed(api,WS_STORE_IO);
    if(!found)return notice(api,"NOT FOUND");
    if(spelling)state->spell_prompt=1;
    state->disk_target=last;state->disk_action=changed;d->base=d->line=0;return 3;
}
