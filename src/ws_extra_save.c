#include "ws_extra_common.h"
#include "ws_disk_io.h"
#include "ws_disk_transaction.h"
static int truncate32(WSByte path,WSOffset size)
{
    WSWord high=(WSWord)(size>>16),low=(WSWord)size;WSByte error;
    asm { lda :path
          ldb #2
          ldx :high
          pshs u
          ldu :low
          os9 $8e
          puls u
          bcs @error
          clrb
@error    stb :error }
    return error;
}
static int copy_backup(WSExtra *api,const char *name)
{
    char backup[72];WSWord length=0,extension=0;int source,destination,count,error=0;
    while(name[length] && name[length]!=13 && length<65){backup[length]=name[length];if(name[length]=='/')extension=0;if(name[length]=='.')extension=length;++length;}
    if(!extension)extension=length;
    if(length==extension+4 && !memcmp(name+extension,".BAK",4))extension=length;
    memcpy(backup+extension,".BAK\r",6);
    source=file_open(api,name,1,0);if(source==-216)return 1;if(source<0)return 0;
    if(exists(api,backup) && file_delete(api,backup)){close_file((WSByte)source);return 0;}
    destination=file_open(api,backup,2,1);if(destination<0){close_file((WSByte)source);return 0;}
    while((count=read_file(api,(WSByte)source,api->scratch,512))>0)if(file_write(api,(WSByte)destination,api->scratch,(WSWord)count)){error=1;break;}
    if(count<0)error=1;if(close_file((WSByte)source))error=1;if(close_file((WSByte)destination))error=1;return !error;
}
static int materialize(WSExtra *api)
{
    WSDisk *d=&api->state->disk;DiskIO io;WSStream stream;int error;
    if(d->patch_head==WS_PATCH_NONE && (d->owned&(1<<d->slot)))return 1;
    if(!transaction(api,&io,&stream))return 0;
    error=ws_store_range(&stream,0UL,d->total);return publish(api,&io,error,d->total);
}
static int save_range(WSExtra *api,const char *name,WSOffset begin,WSOffset end)
{
    DiskIO io;WSStream s;WSWord padding=(WSWord)((0-(end-begin))&127);int error;
    if(!materialize(api))return 0;
    if(name[0]>='A' && name[0]<='P' && name[1]==':')name+=2;
    if(!copy_backup(api,name))return 0;
    if(!disk_open(api,&io))return 0;
    io.destination=file_open(api,name,2,0);if(io.destination==-216)io.destination=file_open(api,name,2,1);
    if(io.destination<0){disk_close(&io);return 0;}
    s.context=&io;s.read=disk_read;s.write=disk_write;s.buffer=api->scratch;
    error=ws_store_range(&s,begin,end);
    if(!error && padding){memset(api->scratch,26,padding);error=file_write(api,(WSByte)io.destination,api->scratch,padding);}
    if(!error)error=truncate32((WSByte)io.destination,end-begin+padding);
    if(disk_close(&io))error=1;if(close_file((WSByte)io.destination))error=1;return !error;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSDisk *d=&api->state->disk;char name[66];
    if(token==WS_DISK_FLUSH)return materialize(api);
    if(token==WS_SAVE)return save_range(api,api->disk_name,0UL,d->total)?0:255;
    if(!prompt(api," WRITE BLOCK TO FILE? ",name,65) || !name[0])return 1;
    if(!save_range(api,name,d->begin,d->end))return disk_notice(api,WS_STORE_IO);api->clear();return 1;
}
