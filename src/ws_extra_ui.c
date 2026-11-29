#include "ws_extra_common.h"
#include "ws_disk_io.h"
#include "startup-edit.h"
static unsigned short option_number(WSExtra *api,const char *title,WSByte all)
{
    unsigned short value=0;
    unsigned char digits=0,decimal=0;
    int c;
    prompt_begin(api);api->text(title);
    for(;;) {
        c=api->key();
        if(c<0 || c==3)return 0;
        if((all&1) && (c=='A' || c=='a'))return 241;
        if((all&2) && c=='#'){decimal=7;continue;}
        if(c==21 || c==27)return api->cursor_column<240?api->cursor_column+1:240;
        if(c==13)return value|((WSWord)decimal<<8);
        if(c==8 || c==19 || c==31 || c==127) {if(digits){value/=10;--digits;prompt_erase(api);}}
        else if(c>='0' && c<='9' && digits<3 && value*10+c-'0'<=240) {
            value=value*10+c-'0';++digits;api->glyph((WSByte)c);
        } else api->glyph(7);
    }
}
/* Overlay 7 $7758..$789A and $78E9. The recovered menu's actual
 * tokens select the ruler/margins, display options and packed tab stops. */
static int onscreen(WSExtra *api,WSWord token)
{
    unsigned short value,column,p,first,last,saved;
    unsigned char option,mask,kind;
    switch(token) {
    case 0x021a:
        prompt_begin(api);
        api->text(" NEW LINE SPACING (1-9): ");
        value=(unsigned short)api->key();
        if(value>='1' && value<='9')api->message->options[9]=(WSByte)(value-'0');
        break;
    case 0x0234:return 0; /* Resident dispatcher selects WSFMT. */
    case 0x021c:api->ruler->margin_release=(WSByte)~api->ruler->margin_release;break;
    case 0x021e:case 0x0220:
        value=option_number(api,token==0x021e?" LEFT MARGIN COLUMN NUMBER: ":" RIGHT MARGIN COLUMN NUMBER: ",0);
        if(value) {
            if(token==0x021e) {api->ruler->left_margin=(WSByte)(value-1);if(api->ruler->right_margin<value+2)api->ruler->right_margin=(WSByte)(value+2);}
            else {api->ruler->right_margin=(WSByte)(value<3?3:value);if(api->ruler->left_margin+3>api->ruler->right_margin)api->ruler->left_margin=api->ruler->right_margin-3;}
            api->state->base_margin=api->ruler->left_margin;api->state->paragraph_indent=0;
        }break;
    case 0x0222:case 0x0224:
        value=option_number(api,token==0x0222?" SET TAB AT COL: ":" CLEAR TAB AT COL: ",(WSByte)(token==0x0224?1:2));
        if(value==241) {memset(api->tabs,0,128);api->ruler->last_tab=0;}
        else if(value) {
            kind=(WSByte)(value>>8);if(!kind)kind=1;value&=255;
            column=value-1;kind=(WSByte)(column&1?kind:kind<<4);mask=(WSByte)(column&1?15:240);
            api->tabs[column>>1]&=(WSByte)~mask;
            if(token==0x0222)api->tabs[column>>1]|=kind;
            api->ruler->last_tab=0;
            for(p=0;p<240;++p)if((api->tabs[p>>1]>>(p&1?0:4))&15)api->ruler->last_tab=(WSByte)(p+1);
        }break;
    case 0x0236:
        saved=api->navigation->position;
        first=api->line_start(api->navigation,api->navigation->position);last=api->line_end(api->navigation,first);
        for(p=first; p<last && (api->navigation->text[p]==32 || api->navigation->text[p]==9);++p) {}
        api->navigation->position=p;column=api->column(api->navigation);
        while(last>p && (api->navigation->text[last-1]==32 || api->navigation->text[last-1]==9))--last;
        first=api->navigation->position;api->navigation->position=last;value=api->column(api->navigation);api->navigation->position=first;
        if(column<238 && value<=240) {api->ruler->left_margin=(WSByte)column;api->ruler->right_margin=(WSByte)(value<column+3?column+3:value);}
        column=0;
        for(p=api->line_start(api->navigation,saved);p<last;++p) {
            kind=api->navigation->text[p]&127;
            if(column<240 && (kind=='!' || kind=='#' || kind=='-')) {
                mask=(WSByte)(column&1?15:240);api->tabs[column>>1]&=(WSByte)~mask;
                kind=kind=='!'?1:kind=='#'?7:0;api->tabs[column>>1]|=(WSByte)(column&1?kind:kind<<4);
            }
            column=api->navigation->text[p]==9?WS_TAB_NEXT(column):column+1;
        }
        api->navigation->position=saved;api->state->base_margin=api->ruler->left_margin;api->state->paragraph_indent=0;
        break;
    case 0x0226:option=0;break;
    case 0x0228:option=1;break;
    case 0x022a:option=2;break;
    case 0x0238:option=3;break;
    case 0x023a:option=4;break;
    case 0x022c:option=5;break;
    case 0x022e:option=6;break;
    case 0x0230:option=8;break;
    default:return 0;
    }
    if(token>=0x0226 && token!=0x0234 && token!=0x0236) {
        api->message->options[option]=(WSByte)~api->message->options[option];
        if(option==5)api->row_options->show_controls=api->message->options[option];
        if(option==6)api->ruler->enabled=api->message->options[option];
        if(option==8)api->row_options->paging=(WSByte)(api->document_mode && api->message->options[option]);
    }
    api->clear();return 1;
}
static int new_work(WSExtra *api)
{
    WSDisk *d=&api->state->disk;WSNavigation *n=api->navigation;WSByte pid,error=0;int attempt,path=-1,source=-1,from_memory=d->active==3;
    WSWord length,i,count,rows=0;WSByte fill=0;WSOffset total=0,target=from_memory?n->position:0;char *name;
    static const char hex[]="0123456789ABCDEF";
    asm { pshs y
          os9 $0c
          sta :pid
          puls y }
    length=(WSWord)strlen(api->state->directory);
    for(attempt=0;attempt<256;++attempt) {
        for(i=0;i<2;++i){name=d->names[i];strcpy(name,api->state->directory);if(length && name[length-1]!='/')strcat(name,"/");
            strcat(name,"WS00000.TMP");name+=strlen(name)-9;name[0]=hex[pid>>4];name[1]=hex[pid&15];name[2]=hex[(attempt>>4)&15];name[3]=hex[attempt&15];name[4]='0'+i;}
        strcpy(d->patch_name,d->names[1]);d->patch_name[strlen(d->patch_name)-5]='2';
        if(exists(api,d->names[1]) || exists(api,d->names[0]) || exists(api,d->patch_name))continue;
        if(!from_memory)break;
        path=file_open(api,d->names[0],3,1);if(path>=0)break;if(path!=-218)break;
    }
    if(attempt==256 || (from_memory && path<0)){d->active=0;return disk_notice(api,WS_STORE_IO),0;}
    d->owned=0;d->patch_head=WS_PATCH_NONE;d->patch_bytes=0;d->patch_count=0;
    if(from_memory) {
        error=(WSByte)file_write(api,(WSByte)path,n->text,n->size);total=n->size;
        if(close_file((WSByte)path))error=WS_STORE_IO;
        if(error){file_delete(api,d->names[0]);d->active=0;return disk_notice(api,error),0;}
        d->owned=1;
    } else {
        /* Attach the existing file. No work file or whole-file copy is needed
         * until a dirty window is evicted or an explicit write is requested. */
        name=api->disk_name;if(name[0]>='A' && name[0]<='P' && name[1]==':')name+=2;
        if(name[0]=='/')d->names[0][0]=0;
        else {strcpy(d->names[0],api->state->directory);strcat(d->names[0],"/");}
        length=(WSWord)strlen(d->names[0]);
        for(i=0;name[i] && name[i]!=13;++i)d->names[0][length+i]=name[i];d->names[0][length+i]=0;
        source=file_open(api,d->names[0],1,0);if(source<0)error=WS_STORE_IO;
        else {
            error=(WSByte)source_size((WSByte)source,&total);
            /* CP/M record padding is confined to the final record. Probe it
             * without scanning or copying the rest of the source. */
            if(!error && total) {
                WSOffset tail=total>128?total-128:0UL;
                count=(WSWord)(total-tail);
                if(seek32((WSByte)source,tail) || read_file(api,(WSByte)source,api->scratch,count)!=count)error=WS_STORE_IO;
                else for(i=0;i<count;++i)if(api->scratch[i]==26){total=tail+i;break;}
            }
            if(close_file((WSByte)source))error=WS_STORE_IO;
        }
        if(total>api->state->disk_limit)error=WS_STORE_LIMIT;
        if(error){d->active=0;return disk_notice(api,error),0;}
    }
    d->active=1;d->slot=0;d->total=total;d->base=d->line=0;d->flags=n->block_flags;d->begin=n->block_begin;d->end=n->block_end;
    d->saved_flags=n->saved_flags;for(i=0;i<12;++i)d->saved[i]=n->saved[i];d->error=d->dirty=0;
    if(!from_memory) {
        /* Reuse the bytes already read by Open rather than reading them again. */
        count=n->size;if(count>WS_WINDOW_BYTES)count=WS_WINDOW_BYTES;
        if(count<total)while(count && (n->text[count-1]&127)!=10 &&
            !((n->text[count-1]&127)==13 && (n->text[count]&127)!=10))--count;
        for(i=0;i<count;++i)if((n->text[i]&127)==10 ||
            ((n->text[i]&127)==13 && (i+1==count || (n->text[i+1]&127)!=10)))++rows;
        if(!count || (count<total && rows<n->height))fill=1;
        else n->size=count;
    }
    if(*api->trace){memset(api->inspector+90,0,6);api->inspector[88]=(WSByte)(n->capacity>>8);api->inspector[89]=(WSByte)n->capacity;}
    d->cached=d->observed=n->size;d->revision=n->revision;d->loads=1;api->inspector[84]=0;api->inspector[85]=1;
    api->state->disk_target=target;api->state->disk_action=0;api->state->disk_undo=*d;
    return from_memory || fill?3:1;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    int c;
    if(token==WS_DISK_OPEN)return new_work(api);
    if(token==WS_MENU) {
        WSByte row,column;api->clear();inspect_screen(api);api->status(0);api->position(1,0);api->catalog(8);
        row=api->screen->row;column=api->screen->column;
        
        api->position(row,column);api->flush();return 5;
    }
    
    if(token>=WS_DIRECTORY && token<WS_DIRECTORY+24)return 5;
    if(token==0x2980)return 5;
    if(token==0x29ba){if(api->state->scroll_delay<60)++api->state->scroll_delay;return 1;}
    if(token==0x29c1){if(api->state->scroll_delay)--api->state->scroll_delay;return 1;}
    if(token==0x0104){prompt_begin(api);api->text(" HELP LEVEL (0-3): ");c=api->key();if(c>='0' && c<='3')api->state->help_level=(WSByte)(c-'0');api->clear();return 1;}
    if(token==0x60e5){api->state->alternate_help=(WSByte)!api->state->alternate_help;api->clear();return 1;}
    if(token<256){api->clear();api->position(1,0);api->state->help_active=1;api->catalog(token);api->state->help_active=0;if(api->message->error==255)api->message->error=0;else api->key();api->clear();return 1;}
    if(token==0x0232){api->navigation->column_mode=(WSByte)!api->navigation->column_mode;api->state->column_block=api->navigation->column_mode;api->message->options[10]=api->navigation->column_mode?255:0;api->clear();return 1;}
    return onscreen(api,token);
}
