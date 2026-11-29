/* Native OS-9 paths. Device opens never create a file as a fallback. */
#include "ws_app_io.h"
static int file_open(WSExtra *api,const char *name,WSByte mode,WSByte create)
{
    WSByte error,path=0;
    api->activity((WSByte)(mode&3),0);
    asm { lda :mode
          ldx :name
          tst :create
          beq @open
          ldb #$0b
          os9 $83
          bra @done
@open     os9 $84
@done     bcs @error
          sta :path
          clrb
@error    stb :error }
    return error?-(int)error:(int)path;
}
static int file_write(WSExtra *api,WSByte path,const void *data,WSWord size)
{
    WSByte error;
    api->activity(WS_IO_WRITE,size);
    asm { lda :path
          ldx :data
          pshs y
          ldy :size
          os9 $8a
          bcs @error
          clrb
@error    stb :error
          puls y }
    return error;
}
static int file_delete(WSExtra *api,const char *name)
{
    WSByte error;
    api->activity(WS_IO_WRITE,0);
    asm { ldx :name
          os9 $87
          bcs @error
          clrb
@error    stb :error }
    return error;
}
static int file_chdir(WSExtra *api,const char *name)
{
    WSByte error;
    api->activity(WS_IO_READ,0);
    asm { lda #1
          ldx :name
          os9 $86
          bcs @error
          clrb
@error    stb :error }
    return error;
}
static int file_seek(WSExtra *api,WSByte path,WSWord offset)
{
    WSByte error;
    asm { lda :path
          ldx #0
          pshs u
          ldu :offset
          os9 $88
          puls u
          bcs @error
          clrb
@error    stb :error }
    return error;
}
static int exists(WSExtra *api,const char *name)
{int p=file_open(api,name,1,0);if(p<0)return 0;close_file((WSByte)p);return 1;}

static int source_size(WSByte path,WSOffset *size)
{
    WSWord high=0,low=0;WSByte error;
    asm { lda :path
          ldb #2
          pshs u
          os9 $8d
          bcs @error
          tfr u,d
          ldu ,s
          stx :high
          std :low
          clrb
@error    ldu ,s
          stb :error
          puls u }
    *size=((WSOffset)high<<16)|low;return error;
}
