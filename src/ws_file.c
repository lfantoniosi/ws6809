#include <cmoc.h>
#include "ws_file.h"
#include "ws_app_io.h"
static int open_path(WSExtra *api,const char *name,WSByte mode,WSByte create)
{
    WSByte path=0,error;
    api->activity(mode,0);
    asm {
        lda :mode
        ldx :name
        tst :create
        beq @open
        ldb #$0b
        os9 $83
        bra @done
@open
        os9 $84
@done
        bcs @error
        sta :path
        clrb
@error
        stb :error
    }
    return error?-(int)error:(int)path;
}
static WSByte write_data(WSExtra *api,WSByte path,const WSByte *data,WSWord size)
{
    WSByte error;
    api->activity(WS_IO_WRITE,size);
    asm {
        lda :path
        ldx :data
        pshs y
        ldy :size
        os9 $8a
        bcs @error
        clrb
@error
        stb :error
        puls y
    }
    return error;
}
static WSByte truncate(WSExtra *api,WSByte path,WSWord size)
{
    WSByte error;
    api->activity(WS_IO_WRITE,0);
    asm {
        lda :path
        ldb #2
        ldx #0
        pshs u
        ldu :size
        os9 $8e
        puls u
        bcs @error
        clrb
@error
        stb :error
    }
    return error;
}
WSByte ws_file_save(WSExtra *api,const char *name,const WSByte *text,WSWord size)
{
    WSByte buffer[256];
    char backup[70];
    int source,destination,count;
    WSByte error=0,close_error;
    WSWord length=0,extension=0,i,padding;
    const char *backup_name=backup;
    if(name[0]>='A' && name[0]<='P' && name[1]==':')name+=2;
    while(name[length] && name[length]!=13 && length<64) {
        backup[length]=name[length];
        if(name[length]=='/')extension=0;
        if(name[length]=='.')extension=length;
        ++length;
    }
    if(length==64)return 215;
    if(!extension)extension=length;
    memcpy(backup+extension,".BAK\r",6);
    /* Never delete the source when a user edits the backup itself. */
    if(length==extension+4 && !memcmp(name+extension,".BAK",4)) {
        memcpy(backup,name,length);memcpy(backup+length,".BAK\r",6);
    }
    source=open_path(api,name,1,0);
    if(source<0 && source!=-216)return (WSByte)-source;
    if(source>=0) {
        api->activity(WS_IO_WRITE,0);
        asm {
            ldx :backup_name
            os9 $87
            bcc @ok
            cmpb #216
            bne @error
@ok
            clrb
@error
            stb :error
        }
        if(error){close_file((WSByte)source);return error;}
        destination=open_path(api,backup,2,1);
        if(destination<0){close_file((WSByte)source);return (WSByte)-destination;}
        while((count=read_file(api,(WSByte)source,buffer,sizeof(buffer)))>0) {
            error=write_data(api,(WSByte)destination,buffer,(WSWord)count);if(error)break;
        }
        if(count<0)error=244;
        close_error=(WSByte)close_file((WSByte)destination);if(close_error)error=close_error;
        close_error=(WSByte)close_file((WSByte)source);if(close_error)error=close_error;
        if(error)return error;
    }
    destination=open_path(api,name,2,0);
    if(destination==-216)destination=open_path(api,name,2,1);
    if(destination<0)return (WSByte)-destination;
    if(size)error=write_data(api,(WSByte)destination,text,size);
    padding=(0-size)&127;
    if(!error && padding) {
        for(i=0;i<padding;++i)buffer[i]=26;
        error=write_data(api,(WSByte)destination,buffer,padding);
    }
    if(!error)error=truncate(api,(WSByte)destination,size+padding);
    close_error=(WSByte)close_file((WSByte)destination);if(close_error)error=close_error;
    return error;
}
