#include "ws_extra_common.h"
#include "ws_extra_io.h"
#include "ws_filename.h"
#include "startup-edit.h"

#define PAGE_ENTRIES 35
#define RECORD_SIZE 32
/* Each cached entry holds the complete 29-character RBF name, a NUL, and
 * directory flag. Pages are selected by full name, never by display label. */
typedef struct {WSByte count,more,previous;} BrowserPage;
static char *record(WSExtra *api,WSByte index)
{return (char *)api->scratch+(WSWord)index*RECORD_SIZE;}
static int compare(const char *a,const char *b)
{
    if(a[30]!=b[30])return a[30]?-1:1;
    return stricmp(a,b);
}
static int work_file(const char *name)
{
    WSByte i,c;
    if(strlen(name)!=11 || (name[0]&95)!='W' || (name[1]&95)!='S' || stricmp(name+7,".TMP"))return 0;
    for(i=2;i<6;++i){c=(WSByte)name[i]&95;if(!((name[i]>='0' && name[i]<='9') || (c>='A' && c<='F')))return 0;}
    return name[6]>='0' && name[6]<='2';
}
static int is_directory(WSExtra *api,WSByte path,const WSByte *entry,const char *name)
{
    WSByte descriptor[256],error;WSWord request=((WSWord)entry[29]<<8)|1;
    WSWord sector=((WSWord)entry[30]<<8)|entry[31];int file;
    /* NitrOS-9 RBF SS.FDInf reads attributes without opening every file.
     * Y contains the sector's high byte followed by the requested length. */
    asm { lda :path
          ldb #$20
          leax :descriptor
          pshs y,u
          ldy :request
          ldu :sector
          os9 $8d
          puls y,u
          bcs @error
          clrb
@error    stb :error }
    if(!error)return (descriptor[0]&128)!=0;
    file=file_open(api,name,1,0);
    if(file>=0){close_file((WSByte)file);return 0;}
    file=file_open(api,name,129,0);
    if(file>=0){close_file((WSByte)file);return 1;}return 0;
}
static void candidate(WSExtra *api,BrowserPage *page,const char *item,const char *bound,int direction)
{
    WSByte i,n;int order;
    if(direction){order=compare(item,bound);if(direction>0?order<=0:order>=0)return;}
    for(i=0;i<page->count && compare(record(api,i),item)<0;++i){}
    n=page->count;
    if(n==PAGE_ENTRIES) {
        page->more=1;
        if(direction<0) {
            if(!i)return;
            memmove(record(api,0),record(api,1),(WSWord)(i-1)*RECORD_SIZE);--i;
        } else {
            if(i==PAGE_ENTRIES)return;
            memmove(record(api,i+1),record(api,i),(WSWord)(n-i-1)*RECORD_SIZE);
        }
    } else {
        memmove(record(api,i+1),record(api,i),(WSWord)(n-i)*RECORD_SIZE);++page->count;
    }
    memcpy(record(api,i),item,RECORD_SIZE);
}
static int read_page(WSExtra *api,BrowserPage *page,const char *anchor,int direction)
{
    WSByte entry[32],i;char item[32],bound[32];int path;
    if(direction)memcpy(bound,anchor,32);
    page->count=page->more=0;
    path=file_open(api,".\r",129,0);if(path<0)return 0;
    memset(item,0,32);strcpy(item,"..");item[30]=1;candidate(api,page,item,bound,direction);
    while(read_file(api,(WSByte)path,entry,32)==32) {
        if(!entry[0])continue;
        memset(item,0,32);
        for(i=0;i<29;++i){item[i]=(char)(entry[i]&127);if(entry[i]&128)break;}
        if(!strcmp(item,".") || !strcmp(item,"..") || work_file(item))continue;
        item[30]=(char)is_directory(api,(WSByte)path,entry,item);
        candidate(api,page,item,bound,direction);
    }
    close_file((WSByte)path);return 1;
}
static void cell(WSExtra *api,WSByte row,WSByte index,WSByte selected)
{
    char label[13],*name=record(api,index);WSByte i;
    if(!strcmp(name,".."))strcpy(label,"..");else ws_filename_label(label,name,(WSByte)name[30]);
    api->position((WSByte)(row+1+index/5),(WSByte)(1+index%5*14));
    for(i=0;i<12;++i){WSByte c=label[i]?(WSByte)label[i]:32;api->glyph((WSByte)(c^(selected?128:0)));if(!label[i]){for(++i;i<12;++i)api->glyph((WSByte)(32^(selected?128:0)));break;}}
}
static void draw_page(WSExtra *api,WSByte row,BrowserPage *page,int selected)
{
    WSByte i;
    for(i=row;i<24;++i){api->position(i,0);api->clear_eol(api->screen);}
    api->position(row,0);api->text("Directory: ");api->text(api->state->directory);
    for(i=0;i<page->count;++i)cell(api,row,i,(WSByte)(i==selected));
}
static void selection(WSExtra *api,WSByte index)
{
    api->position(23,0);api->clear_eol(api->screen);
    api->text("Name: ");api->text(record(api,index));
    api->position((WSByte)(16+index/5),(WSByte)(13+index%5*14));
}
static int change_directory(WSExtra *api,const char *name)
{
    char path[66];WSWord length;
    strcpy(path,api->state->directory);length=(WSWord)strlen(path);
    if(!strcmp(name,"..")) {
        while(length && path[length-1]!='/')--length;
        if(length>1)path[length-1]=0;
    } else {
        if(length+strlen(name)+1>65)return notice(api,"Directory path is too long."),0;
        strcat(path,"/");strcat(path,name);
    }
    if(file_chdir(api,path))return notice(api,"Cannot open directory."),0;
    strcpy(api->state->directory,path);return 1;
}
static int browse(WSExtra *api,BrowserPage *page)
{
    WSByte selected=0,old;int c,next;char anchor[32];
    if(!page->count && !read_page(api,page,0,0))return 0;
    *api->directory_enabled=1;draw_page(api,15,page,selected);selection(api,selected);
    for(;;) {
        c=api->key();api->inspector[29]=(WSByte)c;if(c<0)return -1;
        if(c==3 || c==21 || c==27){cell(api,15,selected,0);api->position(23,0);api->clear_eol(api->screen);return 0;}
        if(c==13) {
            if(record(api,selected)[30]) {
                if(change_directory(api,record(api,selected))) {
                    page->previous=0;if(!read_page(api,page,0,0))return 0;selected=0;draw_page(api,15,page,selected);
                }
            } else {
                strcpy(api->disk_name,record(api,selected));strcat(api->disk_name,"\r");return 1;
            }
        } else {
            old=selected;next=selected;
            if(c==4)++next;else if(c==19)--next;else if(c==24)next+=5;else if(c==5)next-=5;
            else if(c==26)next=page->count;else if(c==18)next=-1;else continue;
            if(next>=(int)page->count && page->more) {
                next-=(int)page->count;
                memcpy(anchor,record(api,page->count-1),32);read_page(api,page,anchor,1);page->previous=1;
                selected=(WSByte)(next<(int)page->count?next:(int)page->count-1);draw_page(api,15,page,selected);
            } else if(next<0 && page->previous) {
                memcpy(anchor,record(api,0),32);read_page(api,page,anchor,-1);page->previous=page->more;page->more=1;
                selected=(WSByte)(c==18?0:(int)page->count+next);draw_page(api,15,page,selected);
            } else {
                selected=(WSByte)(next<0?0:next>=(int)page->count?(int)page->count-1:next);
                cell(api,15,old,0);cell(api,15,selected,1);
            }
        }
        selection(api,selected);
    }
}
static int filename_prompt(WSExtra *api)
{
    WSByte entry[64],length=0,retained=0,row,column,i;BrowserPage page;int c,result;
    api->clear();api->status(2);api->position(1,0);
    api->catalog(api->document_mode?66:64);
    {
        WSByte r;const char *p;
        for(r=0;r<3;++r) {
            p=r==0?"OS-9 filenames and paths, including long names, are accepted.":
              r==1?"Down browses; arrows select; Enter opens; .. goes to the parent.":
                   "Esc returns to typing (Esc again cancels). Ctrl-R/Z changes page.";
            api->position((WSByte)((api->document_mode?5:8)+r),1);for(;*p;++p)api->glyph((WSByte)(*p^128));
        }
    }
    page.previous=page.count=0;if(*api->directory_enabled && read_page(api,&page,0,0))draw_page(api,15,&page,-1);
    api->position(12,0);api->literal(startup_edit_prompt,sizeof(startup_edit_prompt));row=api->screen->row;column=api->screen->column;
    for(;;) {
        api->position(row,column);for(i=0;i<length;++i)api->glyph(entry[i]^128);api->clear_eol(api->screen);c=api->key();
        if(c<0 || c==3 || c==21 || c==27)return 0;
        if(c==13 || c==10) {
            if(!length)return 0;
            memcpy(api->disk_name,entry,length);api->disk_name[length]=13;api->disk_name[length+1]=0;return 1;
        }
        if(c==24) {result=browse(api,&page);if(result)return result>0;}
        else if(c==8 || c==19 || c==127 || c==31){if(length)--length;}
        else if(c==1 || c==25)length=0;
        else if(c==4){if(length<retained)++length;}
        else if(c==18)length=retained;
        else if(c==6) {
            *api->directory_enabled=(WSByte)!*api->directory_enabled;
            for(i=15;i<24;++i){api->position(i,0);api->clear_eol(api->screen);}
            if(*api->directory_enabled){if(!page.count)read_page(api,&page,0,0);draw_page(api,15,&page,-1);}
        } else if(c>=32 && c<127 && length<63){entry[length++]=(WSByte)(c>='a' && c<='z'?c-32:c);retained=length;}
        else api->glyph(7);
    }
}

static int open_document(WSExtra *api)
{
    int path,size;WSOffset available;WSWord request=WS_TEXT_CAPACITY;
    unsigned char error,extra,i,j,*name=api->disk_name;
    const char *path_name=(const char *)api->disk_name;
    char label[13];
    if(strcmp(api->disk_name,api->state->addon_target)){api->state->spell_active=api->state->spell_prompt=0;}
    api->navigation->size=0;
    memset(api->filename,0,66);memset(api->fcb,32,11);
    ws_filename_label(label,(const char *)name,0);
    if(name[0]>='A' && name[0]<='P' && name[1]==':')name+=2;
    /* Preserve the original short-name status layout, without shortening I/O. */
    if(api->disk_name[1]==':')memcpy(api->filename,api->disk_name,2);
    else if(name[0]!='/')strcpy(api->filename,"A:");
    strcat(api->filename,label);
    for(i=0,j=0;label[i] && label[i]!='.' && j<8;++i)api->fcb[j++]=(WSByte)label[i];
    if(label[i]=='.')for(++i,j=8;label[i] && j<11;++i)api->fcb[j++]=(WSByte)label[i];
    /* Each edit starts with the document/non-document defaults; suffixes
     * and the on-disk text never select the mode (manual ch.10). */
    api->message->options[0]=api->message->options[1]=api->message->options[2]=api->message->options[6]=api->message->options[8]=api->document_mode;
    api->row_options->paging=(WSByte)(api->document_mode && api->message->options[8]);
    api->ruler->format_option=api->document_mode;api->ruler->enabled=api->document_mode?api->message->options[6]:0;
    api->navigation->position=api->navigation->view_start=0;
    api->navigation->capacity=WS_TEXT_CAPACITY;api->navigation->height=api->document_mode?22:23;
    api->navigation->modified=0;api->navigation->insert=1;api->navigation->revision=0;api->navigation->document_mode=api->document_mode;api->navigation->tabs=api->tabs;
    api->navigation->block_flags=api->navigation->block_hidden=0;api->navigation->saved_flags=0;api->navigation->column_mode=0;api->message->options[10]=0;
    api->message->input_fcb[0]=1;memcpy(api->message->input_fcb+1,api->fcb,11);
    api->clear();api->status(3);
    inspect_screen(api);
    api->position(1,0);api->text("Loading ");api->text(api->filename);api->text(" ...");
    /* CP/M A: names map to this OS-9 data directory. OS-9 paths also work. */
    if(api->disk_name[0]>='A' && api->disk_name[0]<='P' && api->disk_name[1]==':')path_name+=2;
    api->activity(WS_IO_READ,0);
    asm {
        lda #1
        ldx :path_name
        os9 $84
        bcs @error
        tfr a,b
        clra
        std :path
        clrb
@error
        stb :error
    }
    if(error && error!=216)return 0;
    if(!error) {
        if(!source_size((WSByte)path,&available) && available>WS_LOCAL_GROW)request=WS_INITIAL_READ;
        size=read_file(api,(unsigned char)path,api->navigation->text,request);
        if(size<0){close_file((unsigned char)path);return 0;}
        /* Both original opening modes use CP/M's text-file EOF convention. */
        api->navigation->size=(unsigned short)size;
        {
            unsigned short p;
            for(p=0;p<api->navigation->size;++p)if(api->navigation->text[p]==26){api->navigation->size=p;break;}
        }
        size=read_file(api,(unsigned char)path,&extra,1);
        if(size>0 && request<WS_TEXT_CAPACITY)api->navigation->text[request]=extra;
        if(size && api->navigation->size==request)api->state->disk.active=2;
        if(close_file((unsigned char)path) || size<0)return 0;
    }
    return 1;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    BrowserPage page;WSByte row,column;
    if(token==WS_OPEN)return open_document(api);
    if(token==WS_FILENAME)return filename_prompt(api);
    if(!*api->directory_enabled && token==WS_MENU)return 1;
    row=api->screen->row;column=api->screen->column;page.previous=0;
    if(token==0x2980)api->clear();
    if(!read_page(api,&page,0,0))return 1;
    draw_page(api,token==WS_MENU?10:token==0x2980?2:(WSByte)(token-WS_DIRECTORY),&page,-1);
    if(token==0x2980){api->key();api->clear();}else api->position(row,column);
    api->flush();return 1;
}
