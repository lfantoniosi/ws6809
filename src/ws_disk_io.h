#include "ws_extra_io.h"
static int seek32(WSByte path,WSOffset offset)
{
    WSWord high=(WSWord)(offset>>16),low=(WSWord)offset;WSByte error;
    asm { lda :path
          ldx :high
          pshs u
          ldu :low
          os9 $88
          puls u
          bcs @error
          clrb
@error    stb :error }
    return error;
}
#include "ws_patch.h"
#define PATCH_CACHE 16
typedef struct {WSOffset offset;WSPatch patch;} PatchCache;
typedef struct {
    int source,destination,patch;WSExtra *api;
    WSOffset head,total,mapped_at;WSPatchMap map;
    WSByte used,next;PatchCache headers[PATCH_CACHE];
} DiskIO;
static int disk_open(WSExtra *api,DiskIO *io)
{
    WSDisk *d=&api->state->disk;
    io->api=api;io->source=file_open(api,d->names[d->slot],1,0);io->patch=-1;
    io->head=d->patch_head;io->total=d->total;io->used=io->next=0;io->map.span=0;
    return io->source>=0;
}
static int disk_close(DiskIO *io)
{
    int error=close_file((WSByte)io->source);
    if(io->patch>=0 && close_file((WSByte)io->patch))error=1;
    io->source=io->patch=-1;return error;
}
static int disk_log(DiskIO *io)
{
    if(io->patch<0)io->patch=file_open(io->api,io->api->state->disk.patch_name,1,0);
    return io->patch;
}
static int disk_header(void *context,WSOffset offset,WSPatch *out)
{
    DiskIO *io=(DiskIO *)context;WSByte i,raw[WS_PATCH_HEADER];
    for(i=0;i<io->used;++i)if(io->headers[i].offset==offset){*out=io->headers[i].patch;return 1;}
    if(disk_log(io)<0 || seek32((WSByte)io->patch,offset) ||
       read_file(io->api,(WSByte)io->patch,raw,WS_PATCH_HEADER)!=WS_PATCH_HEADER || !ws_patch_decode(raw,out))return 0;
    i=io->next;io->headers[i].offset=offset;io->headers[i].patch=*out;
    io->next=(WSByte)((i+1)&(PATCH_CACHE-1));if(io->used<PATCH_CACHE)++io->used;return 1;
}
static void disk_after_patch(DiskIO *io,WSOffset at,WSWord removed,WSWord added,WSByte backwards)
{
    WSOffset tail=at+removed,delta;
    if(backwards && io->map.span && at>=io->mapped_at && at-io->mapped_at<io->map.span)io->map.span=at-io->mapped_at;
    else if(!backwards && io->map.span && tail>=io->mapped_at && tail-io->mapped_at<io->map.span) {
        delta=tail-io->mapped_at;io->map.physical+=delta;io->map.span-=delta;io->mapped_at=at+added;
    } else io->map.span=0;
    io->head=io->api->state->disk.patch_head;io->total=io->api->state->disk.total;
    if(io->patch>=0)close_file((WSByte)io->patch);io->patch=-1;
}
static int disk_read(void *context,WSOffset offset,WSByte *buffer,WSWord count)
{
    DiskIO *io=(DiskIO *)context;WSWord part,done=0;WSOffset available,delta;int path,got;
    if(offset>=io->total)return 0;
    if(count>io->total-offset)count=(WSWord)(io->total-offset);
    while(done<count) {
        if(!io->map.span || offset<io->mapped_at || offset-io->mapped_at>=io->map.span) {
            if(ws_patch_resolve(io,disk_header,io->head,io->total,offset,&io->map)!=1)return -1;
            io->mapped_at=offset;
        }
        delta=offset-io->mapped_at;available=io->map.span-delta;part=count-done;if(available<part)part=(WSWord)available;
        path=io->map.patch?disk_log(io):io->source;
        if(path<0 || seek32((WSByte)path,io->map.physical+delta))return -1;
        got=read_file(io->api,(WSByte)path,buffer+done,part);if(got!=part)return -1;
        done+=part;offset+=part;
    }
    return done;
}
static int disk_write(void *context,const WSByte *buffer,WSWord count)
{return file_write(((DiskIO *)context)->api,(WSByte)((DiskIO *)context)->destination,buffer,count);}
static int disk_notice(WSExtra *api,int error)
{
    api->state->disk.error=(WSByte)error;
    return notice(api,error==WS_STORE_LIMIT?"Block exceeds the document size limit.":error==WS_STORE_RANGE?
        "Invalid block or cursor inside block.":"Disk buffer I/O failed. Text retained.");
}
/* Return to resident code before switching the subroutine mapping. */
static int window_request(WSExtra *api,WSOffset target,WSWord behind,WSByte keep_view)
{api->state->disk_target=target;api->state->disk_behind=behind;api->state->disk_keep_view=keep_view;return 6;}
static void project(WSExtra *api)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;WSOffset end=d->base+n->size;
    n->block_flags=d->flags;
    n->block_begin=d->begin<d->base?0:d->begin>end?n->size:(WSWord)(d->begin-d->base);
    n->block_end=d->end<d->base?0:d->end>end?n->size:(WSWord)(d->end-d->base);
    if(d->flags!=3) {
        if(d->begin<d->base || d->begin>end)n->block_flags&=254;
        if(d->end<d->base || d->end>end)n->block_flags&=253;
    }
}

/* Commit the small replacement only after both writes and Close succeed.
 * A failed append leaves its predecessor live; a retry overwrites the orphan. */
static int patch_commit(WSExtra *api,WSOffset at,WSWord removed,const WSByte *text,WSWord added)
{
    WSDisk *d=&api->state->disk;WSByte raw[WS_PATCH_HEADER];WSPatch patch;int path,error;
    if(at>d->total || removed>d->total-at)return WS_STORE_RANGE;
    if(added>api->state->disk_limit-(d->total-removed))return WS_STORE_LIMIT;
    if(d->patch_bytes>0xffffffffUL-WS_PATCH_HEADER-added)return WS_STORE_LIMIT;
    path=file_open(api,d->patch_name,3,(WSByte)(!(d->owned&4)));if(path<0)return WS_STORE_IO;
    d->owned|=4;patch.previous=d->patch_head;patch.at=at;patch.removed=removed;patch.added=added;ws_patch_encode(raw,&patch);
    error=seek32((WSByte)path,d->patch_bytes);
    if(!error)error=file_write(api,(WSByte)path,raw,WS_PATCH_HEADER);
    if(!error && added)error=file_write(api,(WSByte)path,text,added);
    if(close_file((WSByte)path))error=WS_STORE_IO;
    if(error)return WS_STORE_IO;
    d->patch_head=d->patch_bytes;d->patch_bytes+=WS_PATCH_HEADER+added;++d->patch_count;
    d->total=d->total-removed+added;
    if(*api->trace) {
        api->inspector[90]=(WSByte)(d->patch_bytes>>24);api->inspector[91]=(WSByte)(d->patch_bytes>>16);
        api->inspector[92]=(WSByte)(d->patch_bytes>>8);api->inspector[93]=(WSByte)d->patch_bytes;
        api->inspector[94]=(WSByte)(d->patch_count>>8);api->inspector[95]=(WSByte)d->patch_count;
    }
    return 0;
}
