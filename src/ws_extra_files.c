/* OS-9 adapters for overlay 2 file commands and overlay 19 block I/O.
 * Original CP/M FCB records become native path names and RBF operations. */
#include "ws_extra_common.h"
#include "ws_extra_io.h"
#include "ws_file.h"
#include "ws_rect.h"
static int copy_file(WSExtra *api,const char *source,const char *destination)
{
    WSByte bytes[256];
    int in,out,count,error=0;
    if(!strcmp(source,destination))return notice(api,"Source and destination are the same.");
    in=file_open(api,source,1,0);if(in<0)return notice(api,"Cannot open source file.");
    if(exists(api,destination)) {
        if(!confirm(api,"Overwrite destination file?")){close_file((WSByte)in);return 1;}
        if(file_delete(api,destination)){close_file((WSByte)in);return notice(api,"Cannot replace destination.");}
    }
    out=file_open(api,destination,2,1);
    if(out<0){close_file((WSByte)in);return notice(api,"Cannot create destination.");}
    while((count=read_file(api,(WSByte)in,bytes,sizeof(bytes)))>0)if((error=file_write(api,(WSByte)out,bytes,(WSWord)count)))break;
    if(count<0)error=1;
    if(close_file((WSByte)out))error=1;close_file((WSByte)in);
    return error?notice(api,"Copy failed."):1;
}
static int rename_file(WSExtra *api,const char *source,const char *newname)
{
    char parent[66],oldname[30];
    WSByte entry[32],replacement[29],i,length=0;
    WSWord p=0,begin=0,offset=0;
    int directory,count,error=0;
    while(source[p]){if(source[p]=='/')begin=p+1;++p;}
    if(p-begin>29 || !p || !newname[0])return notice(api,"Invalid file name.");
    strcpy(oldname,source+begin);
    if(begin){memcpy(parent,source,begin);parent[begin]=0;}else strcpy(parent,".");
    while(newname[length] && length<29){if(newname[length]=='/')return notice(api,"Rename needs a name in the same directory.");++length;}
    if(newname[length] || !length)return notice(api,"Invalid new name.");
    for(p=0;p<begin;++p)parent[p]=source[p];
    /* Refuse an existing target before opening the directory for update. */
    {char target[96];strcpy(target,parent);if(target[strlen(target)-1]!='/')strcat(target,"/");strcat(target,newname);if(exists(api,target))return notice(api,"New name already exists.");}
    memset(replacement,0,sizeof(replacement));memcpy(replacement,newname,length);replacement[length-1]|=128;
    directory=file_open(api,parent,131,0);if(directory<0)return notice(api,"Cannot open directory for rename.");
    while((count=read_file(api,(WSByte)directory,entry,32))==32) {
        for(i=0;i<29;++i) {
            WSByte a=entry[i]&127,b=(WSByte)oldname[i];
            if(a>='a' && a<='z')a-=32;if(b>='a' && b<='z')b-=32;
            if(a!=b)break;
            if(entry[i]&128){if(oldname[i+1])break;i=29;break;}
        }
        if(i==29) {
            error=file_seek(api,(WSByte)directory,offset);
            if(!error)error=file_write(api,(WSByte)directory,replacement,29);
            close_file((WSByte)directory);return error?notice(api,"Rename failed."):1;
        }
        offset+=32;
    }
    close_file((WSByte)directory);return notice(api,"File not found.");
}
static int read_block(WSExtra *api,const char *name)
{
    WSNavigation *n=api->navigation,old=*n;
    WSWord begin=n->position,total=0,i;
    WSByte bytes[256];
    int path=file_open(api,name,1,0),count,error=0,eof=0;
    if(path<0)return notice(api,"Cannot read file.");
    while(!eof && (count=read_file(api,(WSByte)path,bytes,sizeof(bytes)))>0) {
        for(i=0;i<(WSWord)count;++i)if(bytes[i]==26){count=(int)i;eof=1;break;}
        if(!api->replace(n,begin+total,begin+total,bytes,(WSWord)count)){error=1;break;}
        total+=(WSWord)count;
    }
    if(!eof && count<0)error=1;
    if(close_file((WSByte)path))error=1;
    if(error){api->replace(n,begin,begin+total,0,0);*n=old;return notice(api,"Read failed or file buffer full.");}
    n->block_begin=begin;n->block_end=begin+total;n->block_flags=3;n->block_hidden=0;n->position=begin;
    api->clear();return 1;
}
static int terminal_options(WSByte *options,WSByte set)
{
    WSByte error;
    asm { clra
          clrb
          ldx :options
          tst :set
          beq @get
          os9 $8e
          bra @done
@get      os9 $8d
@done     bcs @error
          clrb
@error    stb :error }
    return error;
}
static int run_program(WSExtra *api)
{
    char command[130],*params;
    const char *module_name=command;
    WSByte options[32],error;
    WSWord size;
    if(!prompt(api," RUN OS-9 PROGRAM? ",command,128) || !command[0])return 1;
    params=command;while(*params && *params!=' ')++params;
    if(*params)*params++=0;
    size=(WSWord)strlen(params);params[size++]=13;params[size]=0;
    terminal_options(options,0);terminal_options(api->terminal_options,1);
    api->clear();
    asm { pshs u,y
          ldx :module_name
          lda #$11
          clrb
          ldy :size
          ldu :params
          os9 $03
          bcs @error
          os9 $04
@error    puls u,y
          stb :error }
    terminal_options(options,1);api->clear();
    if(error)return notice(api,"Program failed to run or returned an error.");
    return 1;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    char name[66],other[66];
    if(token==0x010c || token==0x309a)return run_program(api);
    if(token==0x010e){api->state->addon_input[0]=0;return 8;}
    if(token==WS_SAVE)return ws_file_save(api,api->disk_name,n->text,n->size);
    if(token==0x0208){if(!prompt(api," READ FILE? ",name,65) || !name[0])return 1;return read_block(api,name);}
    if(token==0x020a) {
        if(n->block_flags!=3 || n->block_begin>=n->block_end)return notice(api,"Mark a block first.");
        if(!prompt(api," WRITE MARKED TEXT ON? ",name,65) || !name[0])return 1;
        if(exists(api,name) && !confirm(api,"Overwrite file?"))return 1;
        if(n->column_mode) {
            WSWord length,rows,width;
            if(!ws_rect_extract(n,api->scratch,n->capacity,&length,&rows,&width))return notice(api,"Invalid column block.");
            if(ws_file_save(api,name,api->scratch,length))return notice(api,"Cannot write column block.");api->clear();return 1;
        }
        if(ws_file_save(api,name,n->text+n->block_begin,n->block_end-n->block_begin))return notice(api,"Cannot write block.");
        api->clear();return 1;
    }
    if(token==0x010a) {
        if(!prompt(api," DELETE FILE? ",name,65) || !name[0])return 1;
        if(confirm(api,"Delete this file?" ) && file_delete(api,name))return notice(api,"Cannot delete file.");
    } else if(token==0x0112) {
        if(!prompt(api," COPY FROM? ",name,65) || !name[0] || !prompt(api," COPY TO? ",other,65) || !other[0])return 1;
        return copy_file(api,name,other);
    } else if(token==0x0114) {
        if(!prompt(api," RENAME FILE? ",name,65) || !name[0] || !prompt(api," NEW NAME? ",other,65) || !other[0])return 1;
        return rename_file(api,name,other);
    } else if(token==0x0116) {
        if(!prompt(api," LOG DIRECTORY? ",name,65) || !name[0])return 1;
        if(api->first_key==11 && api->disk_name[0]!='/') {
            WSWord i=0;strcpy(other,api->state->directory);strcat(other,"/");
            while(api->disk_name[i] && api->disk_name[i]!=13)++i;
            if(strlen(other)+i>65)return notice(api,"Active file path is too long.");
            {WSWord j=(WSWord)strlen(other);memcpy(other+j,api->disk_name,i);other[j+i]=0;}
        } else other[0]=0;
        if(name[0]!='/')return notice(api,"Use an absolute OS-9 directory path.");
        if(file_chdir(api,name))return notice(api,"Cannot log directory.");
        if(other[0])strcpy(api->disk_name,other);strcpy(api->state->directory,name);
    } else return 0;
    api->clear();return 1;
}
