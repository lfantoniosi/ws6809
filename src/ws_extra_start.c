#include "ws_extra_common.h"
#include "ws_extra_io.h"
#include "startup-text.h"
#include "row-defaults.h"
#include "ws_cli.h"
/* Resolve chd without changing either process directory. Keep an absolute
 * path so disk snapshots and the active filename survive Log Directory. */
static int data_directory(WSExtra *api)
{
    char walk[66],suffix[66],device[32];
    WSByte entries[64],child[3],have_child=0,found,error,path_number;
    WSWord used=1,start=65,length,i;
    int path;
    strcpy(walk,".\r");suffix[start]=0;
    for(;;) {
        path=file_open(api,walk,129,0);if(path<0)break;
        if(read_file(api,(WSByte)path,entries,64)!=64){close_file((WSByte)path);break;}
        if(have_child) {
            found=0;
            while(read_file(api,(WSByte)path,api->directory_entry,32)==32) {
                if(api->directory_entry[0] && !memcmp(api->directory_entry+29,child,3)){found=1;break;}
            }
            if(!found){close_file((WSByte)path);break;}
            for(length=0;length<29;++length)if(api->directory_entry[length]&128){++length;break;}
            if(length+1>start){close_file((WSByte)path);break;}
            start-=length;
            for(i=0;i<length;++i)suffix[start+i]=(char)(api->directory_entry[i]&127);
            suffix[--start]='/';
        }
        if(!memcmp(entries+29,entries+61,3)) {
            path_number=(WSByte)path;
            asm { lda :path_number
                  ldb #14
                  leax :device
                  os9 $8d
                  bcs @error
                  clrb
@error            stb :error }
            close_file((WSByte)path);if(error)break;
            for(length=0;length<32;++length)if(device[length]&128){++length;break;}
            if(length==32 || length+1>start)break;
            start-=length;
            for(i=0;i<length;++i)suffix[start+i]=(char)(device[i]&127);
            suffix[--start]='/';strcpy(api->state->directory,suffix+start);return 1;
        }
        /* RBF directories commonly store '..' before '.'. */
        memcpy(child,entries+(entries[0]==174?29:61),3);have_child=1;close_file((WSByte)path);
        if(used+4>=sizeof(walk))break;
        strcpy(walk+used,"/..\r");used+=3;
    }
    api->text("ws: cannot resolve current data directory\r\n");api->flush();return 0;
}
static void startup(WSExtra *api)
{
    api->clear();inspect_screen(api);api->position(1,0);
    api->literal(startup_logo,sizeof(startup_logo));api->key();
    api->clear();api->position(2,0);
    api->literal(startup_version,sizeof(startup_version));api->literal(startup_copyright,sizeof(startup_copyright));
    api->literal(startup_license,sizeof(startup_license));
    api->literal(startup_configuration_0,sizeof(startup_configuration_0));
    api->literal(startup_configuration_1,sizeof(startup_configuration_1));
    api->literal(startup_configuration_2,sizeof(startup_configuration_2));
    api->literal(startup_configuration_3,sizeof(startup_configuration_3));api->key();
}



static void setup(WSExtra *api)
{
    WSNavigation *n=api->navigation;WSMessage *m=api->message;WSRowOptions *o=api->row_options;WSRuler *r=api->ruler;
    api->screen->width=80;api->screen->height=24;api->screen->attribute_mask=128;api->screen->soft_marker=row_defaults[9];
    m->screen=api->screen;m->options[11]=255;
    m->options[0]=m->options[1]=m->options[2]=m->options[5]=m->options[6]=m->options[8]=255;
    o->control_classes=api->resident_text+(0x0a8d-0x0834);n->classes=o->control_classes;o->width=80;
    o->show_controls=o->keep_mask=255;o->soft_marker=row_defaults[9];o->hidden_space=row_defaults[10];
    o->overflow_marker=row_defaults[0];o->eof_marker=row_defaults[1];o->cr_marker=row_defaults[2];o->lf_marker=row_defaults[3];
    o->bad_cr_marker=row_defaults[4];o->page_marker=row_defaults[5];o->soft_cr_marker=row_defaults[6];o->page_fill=row_defaults[7];o->special_marker=row_defaults[8];o->scroll_padding=20;o->paging=1;
    r->width=80;r->enabled=255;r->keep_mask=r->format_option=255;r->last_tab=237;r->right_margin=65;r->next_row=1;r->packed_tabs=api->tabs;
    memset(api->tabs,0,128);
    {WSWord column;for(column=WS_TAB_COLUMNS;column<240;column+=WS_TAB_COLUMNS)api->tabs[column>>1]|=16;}
}

static int tty_options(WSByte *data,WSByte set)
{
    WSByte error;
    asm { clra
          clrb
          ldx :data
          tst :set
          beq @get
          os9 $8e
          bra @done
@get     os9 $8d
@done    bcs @error
          clrb
@error   stb :error }
    return error;
}
static int raw_terminal(WSExtra *api)
{
    WSByte options[32];WSWord rows=24;
    if(tty_options(api->terminal_options,0))return 0;
    memcpy(options,api->terminal_options,32);
    options[1]=options[4]=options[5]=options[7]=0;
    options[12]=options[15]=options[16]=options[17]=0;options[24]=options[25]=0;
    if(tty_options(options,1))return 0;
    asm { pshs y
          lda #1
          ldb #$26
          os9 $8d
          bcs @done
          sty :rows
@done    puls y }
    api->screen->physical_height=(WSByte)(rows>=24 && rows<256?rows:24);return 1;
}
static int arguments(WSExtra *api)
{
    WSCLI cli;WSExtraState *state=api->state;WSWord length;
    if(!ws_cli_parse(api->argc,api->argv,&cli)) {
        api->text("Usage: ws [-n|--document] [options] [--] [file]\r\n");api->flush();return 0;
    }
    state->disk_limit=cli.limit;state->help_level=2;state->print_page_length=66;state->print_margin=8;
    strcpy(state->printer,cli.printer);
    *api->trace=cli.trace;*api->full=cli.full;state->plain_print=cli.plain;state->printer_baud=cli.baud;
    state->launch=cli.launch;state->launch_document=cli.document;
    if(cli.launch){length=(WSWord)strlen(cli.filename);memcpy(api->disk_name,cli.filename,length);api->disk_name[length]=13;api->disk_name[length+1]=0;}
    return 1;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    if(token==WS_SETUP){setup(api);return 1;}
    if(token==WS_RAW)return raw_terminal(api);
    if(token==WS_ARGUMENTS)return arguments(api);
    if(token==WS_DATA_DIRECTORY)return data_directory(api);
    if(token==0x0206) {
        int answer;
        prompt_begin(api);api->catalog(74);
        api->literal((const WSByte *)api->filename,(WSWord)(strlen((const char *)api->filename)+1));
        api->text(" ? (Y/N): ");answer=api->key();
        if(answer=='y' || answer=='Y')return 1;
        api->clear();return 0;
    }
    if(token==WS_SAVE_ERROR) {
        static const WSByte save_text[]="Cannot save file. Press a key.";
        api->position(2,0);api->literal(save_text,sizeof(save_text));api->key();api->clear();return 1;
    }
    if(token==WS_OPEN_ERROR) {
        static const WSByte text[]="Cannot open file or create its disk buffer.";
        api->position(17,0);api->literal(text,sizeof(text));api->key();return 1;
    }
    if(token!=WS_STARTUP)return 0;startup(api);return 1;
}
