/* Global, unconfirmed replacements stream changed chunks into the edit log.
 * The input view stays immutable throughout the command, including its log. */
#include "ws_extra_common.h"
#include "ws_disk_io.h"
typedef struct {DiskIO io;WSOffset base,total;WSWord size;WSByte backwards;int error;WSByte *buffer;} Input;
static int raw(Input *in,WSOffset p)
{
    int got;
    if(p>=in->total)return -1;
    if(!in->size || p<in->base || p-in->base>=in->size) {
        in->base=in->backwards?p&0xfffffe00UL:p;
        got=disk_read(&in->io,in->base,in->buffer,512);
        if(got<=0){in->error=1;return -1;}in->size=(WSWord)got;
    }
    return in->buffer[(WSWord)(p-in->base)];
}
static int upper(int c){c&=127;return c>='a' && c<='z'?c-32:c;}
static int word(int c){c=upper(c);return (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_';}
static int matches(Input *in,WSExtraState *state,WSOffset p,WSWord length,int edge)
{
    WSWord i;int a,b;
    if(length>in->total-p)return 0;
    if(state->find_options&4) {
        if(in->backwards) {if(edge>=0 && word(edge))return 0;if(p && word(raw(in,p-1)))return 0;}
        else {if(edge>=0 && word(edge))return 0;if(p+length<in->total && word(raw(in,p+length)))return 0;}
    }
    for(i=0;i<length;++i){a=raw(in,p+i);if(a<0)return 0;a&=127;b=(WSByte)state->find[i];if(b==1)continue;
        if(state->find_options&2){a=upper(a);b=upper(b);}if(a!=b)return 0;}
    return 1;
}
static int emit(WSExtra *api,WSOffset at,WSWord removed,WSByte *buffer,WSWord used,WSByte backwards,WSByte changed)
{return changed?patch_commit(api,at,removed,buffer+(backwards?WS_WINDOW_BYTES-used:0),used):0;}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSExtraState *state=api->state;WSDisk *d=&state->disk;WSNavigation *n=api->navigation;Input in;
    WSOffset p,end,chunk,out,last=0,removed=0,added=0,at;WSWord used=0,take,give,length=(WSWord)strlen(state->find),replacement=(WSWord)strlen(state->replacement),i;
    WSByte changed=0,found=0,*buffer=api->scratch+1024,owned;int edge=-1,c,hit,error=0;
    (void)token;in.total=d->total;in.size=0;in.backwards=state->find_options&1;in.error=0;in.buffer=api->scratch+512;
    if(!length || !disk_open(api,&in.io))return disk_notice(api,WS_STORE_IO);
    d->saved[11]=d->base+n->position;d->saved_flags|=2048;state->disk_undo=*d;
    p=d->base+n->position;
    if(state->find_first){p=in.backwards?in.total:0UL;}
    else if(in.backwards){if(!p)goto no_match;--p;p+=length;if(p>in.total)p=in.total;}
    else {if(p>=in.total)goto no_match;++p;}
    chunk=out=p;end=in.backwards?p:in.total;
    if(in.backwards){if(end<in.total)edge=raw(&in,end);}
    else if(p)edge=raw(&in,p-1);
    while(in.backwards?p!=0:p<end) {
        hit=0;at=p;
        if(in.backwards){if(p>=length){at=p-length;hit=matches(&in,state,at,length,edge);}}
        else hit=matches(&in,state,p,length,edge);
        if(in.error){error=WS_STORE_IO;break;}
        take=hit?length:1;give=hit?replacement:1;
        if(used+give>WS_WINDOW_BYTES || (in.backwards?chunk-p:p-chunk)+take>WS_WINDOW_BYTES) {
            error=emit(api,in.backwards?p:out,(WSWord)(in.backwards?chunk-p:p-chunk),buffer,used,in.backwards,changed);if(error)break;
            if(!in.backwards)out+=used;chunk=p;used=0;changed=0;
            if(found && api->pending()){api->key();break;}
        }
        if(hit) {
            removed+=length;added+=replacement;
            if(added>state->disk_limit-(in.total-removed)){error=WS_STORE_LIMIT;break;}
            at=in.backwards?p-length:out+used;last=at;found=changed=1;
            d->begin=ws_store_rebase(d->begin,at,at+length,at+replacement,0);d->end=ws_store_rebase(d->end,at,at+length,at+replacement,1);
            for(i=0;i<12;++i)if(d->saved_flags&(1<<i))d->saved[i]=ws_store_rebase(d->saved[i],at,at+length,at+replacement,1);
            if(in.backwards){used+=give;memcpy(buffer+WS_WINDOW_BYTES-used,state->replacement,give);if(give)edge=(WSByte)state->replacement[0];p-=take;}
            else {memcpy(buffer+used,state->replacement,give);used+=give;if(give)edge=(WSByte)state->replacement[give-1];p+=take;}
        } else {
            c=raw(&in,in.backwards?p-1:p);if(c<0){error=WS_STORE_IO;break;}edge=c;
            if(in.backwards){buffer[WS_WINDOW_BYTES-1-used++]=(WSByte)c;--p;}else{buffer[used++]=(WSByte)c;++p;}
        }
    }
    if(!error)error=emit(api,in.backwards?p:out,(WSWord)(in.backwards?chunk-p:p-chunk),buffer,used,in.backwards,changed);
    if(disk_close(&in.io))error=WS_STORE_IO;
    if(error){owned=d->owned;*d=state->disk_undo;d->owned|=owned;return disk_notice(api,error);}
    if(!found)return notice(api,"NOT FOUND");
    state->disk_target=last;state->disk_action=1;state->disk_behind=WS_WINDOW_BEHIND;state->disk_keep_view=0;d->base=d->line=0;return 6;
no_match:
    disk_close(&in.io);return notice(api,"NOT FOUND");
}
