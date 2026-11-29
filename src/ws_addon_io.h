/* Native streaming I/O for the recovered optional programs. */
#include "ws_disk_io.h"
typedef struct {WSExtra *api;int path,count;WSOffset base;WSByte *buffer;} AddonReader;
static int addon_read(void *context,WSOffset offset,WSByte *out,WSWord count)
{
    AddonReader *r=(AddonReader *)context;WSWord part,total=0;int got;
    while(count) {
        if(r->count<0 || offset<r->base || offset>=r->base+r->count) {
            r->base=offset;if(seek32((WSByte)r->path,offset))return -1;
            got=read_file(r->api,(WSByte)r->path,r->buffer,512);if(got<0)return -1;r->count=got;if(!got)break;
        }
        part=(WSWord)(r->base+r->count-offset);if(part>count)part=count;
        memcpy(out,r->buffer+(WSWord)(offset-r->base),part);out+=part;offset+=part;count-=part;total+=part;
    }
    return total;
}
static void addon_reader(AddonReader *r,WSExtra *api,int path,WSByte *buffer)
{r->api=api;r->path=path;r->buffer=buffer;r->count=-1;r->base=0;}
static WSByte addon_upper(WSByte c){c&=127;return c>='a' && c<='z'?c-32:c;}
static void addon_number(WSExtra *api,WSOffset n)
{char digits[11];WSByte i=0;do{digits[i++]=(char)('0'+n%10);n/=10;}while(n);while(i)api->glyph((WSByte)digits[--i]);}
/* Exclusive creation: never take ownership of an existing temporary file. */
static int addon_temp(WSExtra *api,const char *near,char *out)
{
    WSWord i,last=0;WSByte pid,error;int path;const char *hex="0123456789ABCDEF";
    asm { pshs y
          os9 $0c
          sta :pid
          puls y }
    for(i=0;near[i];++i)if(near[i]=='/')last=i+1;
    if(last>53)return -1;memcpy(out,near,last);out[last]=0;
    for(i=0;i<256;++i) {
        out[last]='W';out[last+1]='X';out[last+2]=hex[pid>>4];out[last+3]=hex[pid&15];out[last+4]=hex[i>>4];out[last+5]=hex[i&15];strcpy(out+last+6,".TMP");
        path=file_open(api,out,2,1);if(path>=0)return path;
        error=(WSByte)-path;if(error!=218)return -1;
    }
    return -1;
}
/* RBF rename in the same directory; source and destination paths stay full. */
static int addon_rename(WSExtra *api,const char *source,const char *destination)
{
    char parent[66];WSByte entry[32],name[29];WSWord i,last=0,dlast=0,n,offset=0;int path,got,error;
    for(i=0;source[i];++i)if(source[i]=='/')last=i+1;
    for(i=0;destination[i];++i)if(destination[i]=='/')dlast=i+1;
    if(last!=dlast || memcmp(source,destination,last))return 1;
    n=(WSWord)strlen(destination+dlast);if(!n || n>29 || exists(api,destination))return 1;
    if(last){memcpy(parent,source,last);parent[last]=0;}else strcpy(parent,".");
    memset(name,0,29);memcpy(name,destination+dlast,n);name[n-1]|=128;
    path=file_open(api,parent,131,0);if(path<0)return 1;
    while((got=read_file(api,(WSByte)path,entry,32))==32) {
        for(i=0;i<29;++i){if(addon_upper(entry[i])!=addon_upper(source[last+i]))break;if(entry[i]&128){if(!source[last+i+1])i=29;break;}}
        if(i==29){error=file_seek(api,(WSByte)path,offset);if(!error)error=file_write(api,(WSByte)path,name,29);close_file((WSByte)path);return error;}
        offset+=32;
    }
    close_file((WSByte)path);return 1;
}
static int addon_commit(WSExtra *api,const char *temporary,const char *target)
{
    char backup[66];WSWord i,last=0,dot=0;
    strcpy(backup,target);
    for(i=0;target[i];++i){if(target[i]=='/'){last=i+1;dot=0;}if(target[i]=='.')dot=i;}
    if(!dot)dot=i;if(dot>61 || dot<last)return 0;strcpy(backup+dot,".BAK");
    if(!strcmp(target,backup))return 0;
    if(exists(api,backup)){if(!confirm(api,"Replace existing backup?"))return 0;if(file_delete(api,backup))return 0;}
    if(addon_rename(api,target,backup))return 0;
    if(addon_rename(api,temporary,target)){addon_rename(api,backup,target);return 0;}
    return 1;
}
