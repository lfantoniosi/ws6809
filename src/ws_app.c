/* Native integration of the recovered WordStar UI.
 * Startup: resident $3CEB..$3D24. Opening commands: $2D87/$2DDE.
 * D/N: overlay 3 $77D7..$782F. Input editing: resident $237B..$2474.
 * Formatting uses ws_row.c, not a captured screen or an instruction runner.
 * Native OS-9 file/resource adapters replace CP/M BDOS and overlay I/O.
 * Navigation/line editing use ws_navigation.c; ws_file.c adapts WS saves to OS-9.
 */
#include <cmoc.h>
#include "ws_message.h"
#include "ws_keyboard.h"
#include "ws_navigation.h"
#include "ws_extra.h"
#include "ws_view.h"
#include "ws_input.h"
#include "ws_row.h"
#include "ws_status.h"
#include "ws_ruler.h"
#include "resident-text.h"
#include "editor-status-text.h"
#include "message-catalog.h"
#include "keyboard-tables.h"
#include "row-defaults.h"

/* These read-only opens load runtime resources, relative to chx, not chd. */
#define OS9_READ_MODE 5 /* READ. + EXEC. */
#include "os9_io.h"

static unsigned char document[WS_TEXT_CAPACITY],cells[1920],line[82],map[82],tabs[128],out[128];
static unsigned char filename[66],disk_name[66],fcb[11],cache[512],old_options[32];
static unsigned char directory_enabled=255;
static unsigned short out_count,cache_base=65535,cache_size,scroll;
static WSNavigation nav;
static unsigned char extra_scratch[WS_TEXT_CAPACITY];
static WSExtra extra;
static WSExtraState extra_state;
static WSActivity activity_state;
static void activity(WSByte,WSWord);
static int extra_command(WSByte,WSWord);
static int editor_screen(void);
static WSView view;
static unsigned short editor_file_line;
static WSInput input_queue;
static unsigned char editor_input;
static unsigned char full_redraw;
static unsigned char help_row=1,main_help_drawn;
static void collect_input(void);
static unsigned char inspector[96],inspect_enabled;
static unsigned short frame_rows,frame_wire,frame_status,frame_sequence,prefix_count;
static unsigned char trace_wire[64];
static WSStatusFields header_fields;
static unsigned long header_values[3];
static unsigned char header_valid,header_mode,header_insert;
static unsigned char resource_path,terminal_valid,document_mode=255,input_failed;
static WSScreen screen;
static WSMessage message;
static WSKeyboardState keyboard;
static WSKeyboardIO keyboard_io;
static WSRuler ruler;
static WSCursor cursor;
static WSRow row_state;
static WSRowInput row_input;
static WSRowOptions row_options;

static int write_path(unsigned char path,const unsigned char *data,unsigned short size)
{
    unsigned char error;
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
static void flush(void) {
    unsigned short capture;
    if(out_count){
        if(editor_input)collect_input();
        if(inspect_enabled && frame_wire<sizeof(trace_wire)) {
            capture=sizeof(trace_wire)-frame_wire;if(capture>out_count)capture=out_count;
            memcpy(trace_wire+frame_wire,out,capture);
        }
        frame_wire+=out_count;write_path(1,out,out_count);out_count=0;
    }
}
static void activity(WSByte mode,WSWord count)
{ws_activity_event(&activity_state,mode,count);}
static void terminal(void *context,WSByte value)
{
    (void)context;
    if(out_count==sizeof(out))flush();out[out_count++]=value;
}
static void pump(void *context) {(void)context;}
static void report(const char *text) {write_path(1,(const unsigned char *)text,(unsigned short)strlen(text));}

#include "ws_modules.h"

/* Preserve the actual terminal settings, including signals and flow control. */
static int terminal_options(unsigned char *data,unsigned char set)
{
    unsigned char error;
    asm {
        clra
        clrb
        ldx :data
        tst :set
        beq @get
        os9 $8e
        bra @done
@get
        os9 $8d
@done
        bcs @error
        clrb
@error
        stb :error
    }
    return error;
}
/* OS-9 I$Seek of a data resource; no executable-address mapping. */
static int seek_resource(unsigned short position)
{
    unsigned char error;
    asm {
        lda :resource_path
        ldx #0
        pshs u
        ldu :position
        os9 $88
        puls u
        bcs @error
        clrb
@error
        stb :error
    }
    return error;
}
static WSByte resource_byte(void *context,WSWord offset)
{
    int count;
    unsigned short base=offset&65024;
    (void)context;
    if(base!=cache_base) {
        activity(WS_IO_READ,sizeof(cache));
        if(seek_resource(base)){message.error=6;return 0;}
        count=read_file(resource_path,cache,sizeof(cache));
        if(count<=0){message.error=6;return 0;}
        cache_base=base;cache_size=(unsigned short)count;
    }
    if(offset-cache_base>=cache_size){message.error=6;return 0;}
    return cache[offset-cache_base];
}
static void clear_screen(void)
{
    activity(0,0);
    ws_view_invalidate(&view);
    header_valid=0;main_help_drawn=0;help_row=1;
    ruler.drawn=0;
    ws_screen_attribute(&screen,0);terminal(0,12);
    memset(cells,32,sizeof(cells));screen.row=screen.column=0;
}
static void literal(const unsigned char *data,unsigned short size)
{
    message.literal=data;message.literal_size=size;
    ws_print_message_stream(&message,2,0);
}
static int key(void)
{
    unsigned char value;
    activity(0,0);
    flush();
    for(;;) {
            collect_input();
            if(ws_input_take(&input_queue,&value))return value;
            if(input_failed)return -1;
            asm {
                pshs x
                ldx #1
                os9 $0a
                puls x
            }
    }
}
static unsigned char keyboard_sense(void)
{
    unsigned char sense=0;
    asm {
        clra
        ldb #$27
        os9 $8d
        bcs @done
        sta :sense
@done
    }
    return sense;
}
static void collect_input(void)
{
    unsigned char error,sense,value;
    while(!ws_input_full(&input_queue)) {
        sense=keyboard_sense();
        asm {
            clra
            ldb #1
            os9 $8d
            bcs @notready
            clrb
@notready
            stb :error
        }
        if(error){input_queue.arrow=sense&120;return;}
        if(read_file(0,&value,1)!=1){input_failed=1;return;}
        sense|=keyboard_sense();
        ws_input_byte(&input_queue,value,sense);
    }
}
static int poll_key(void *context,WSKeyboardState *state,WSByte *value)
{
    int c=key();
    (void)context;(void)state;
    if(inspect_enabled && c>=0)inspector[8]=0;
    *value=c<0?24:(WSByte)c;return 1;
}
static void idle(void *context,WSKeyboardState *state) {(void)context;(void)state;}
static void prompt_action(void *context,WSByte action)
{(void)context;if(extra_state.help_active){if(action==2){int c=key();if(c==21 || c==27)message.error=255;}if(action==3)clear_screen();}}
static unsigned char decimal_width(unsigned long value,unsigned char minimum)
{
    unsigned char count=1;
    while(value>=10){value/=10;++count;}
    return count<minimum?minimum:count;
}
static void status_line(unsigned char editor)
{
    WSStatusBuffer status;
    WSOpeningStatus opening;
    WSEditorStatus editing;
    unsigned short file_line=editor_file_line;
    unsigned long values[3],value;
    unsigned char i,j,same;
    if(editor==3){editor_file_line=file_line=cursor.document_column=0;editor=1;}
    if(editor==1) {
        values[0]=document_mode?(unsigned long)(file_line/66+1):extra_state.disk.base+nav.position+1;
        values[1]=document_mode?(unsigned short)(file_line%66+1):(unsigned short)(file_line+1);
        values[2]=cursor.document_column+1;
        if(!full_redraw && header_valid && header_mode==document_mode && header_insert==nav.insert && !(values[2]&0x8000)) {
            same=1;
            for(i=0;i<3;++i)if(decimal_width(values[i],i==2?2:1)!=header_fields.length[i])same=0;
            if(same) {
                for(i=0;i<3;++i)if(values[i]!=header_values[i]) {
                    value=values[i];j=header_fields.length[i];
                    do {line[--j]=(unsigned char)((value%10+'0')^128);value/=10;}while(j);
                    ws_screen_line(&screen,0,header_fields.start[i],line,header_fields.length[i]);
                    header_values[i]=values[i];
                }
                return;
            }
        }
    }
    status.data=line;status.limit=80;status.attribute_mask=128;status.keep_mask=255;
    memset(&opening,0,sizeof(opening));
    if(editor==2)opening.current_keys=keyboard.first_key;
    if(editor==1) {
        memset(&editing,0,sizeof(editing));editing.filename=filename;
        editing.insert=nav.insert;editing.page_option=1;editing.page_option_mask=document_mode;
        editing.margin_release=ruler.margin_release;
        editing.spacing_option=message.options[9];
        editing.negative_file_character=0UL-(extra_state.disk.base+nav.position);
        editing.column=cursor.document_column;editing.column_marker=32;
        editing.file_line=file_line;editing.page_line=file_line%66;editing.page=file_line/66;
        ws_status_editor_fields(&status,&editing,resident_text,editor_status_text,fcb,80,&header_fields);
        header_valid=(unsigned char)(!(values[2]&0x8000));header_mode=document_mode;header_insert=nav.insert;
        for(i=0;i<3;++i) {
            header_values[i]=values[i];
            if(!header_fields.length[i] || header_fields.start[i]+header_fields.length[i]>80)header_valid=0;
        }
    } else ws_status_opening(&status,&opening,resident_text,80);
    ws_screen_line(&screen,0,0,line,80);
}
static void prefix(void *context,WSKeyboardState *state,WSWord token)
{
    if(extra_state.help_level<2 || input_queue.head!=input_queue.tail)return;
    ++prefix_count;
    if(inspect_enabled){inspector[46]=(unsigned char)(prefix_count>>8);inspector[47]=(unsigned char)prefix_count;}
    (void)context;state->prefix_status=1;
    ws_screen_position(&screen,1,0,1);ws_print_catalog(&message,token+2);flush();
}
static int extra_pending(void){collect_input();return input_queue.head!=input_queue.tail;}
static void extra_position(WSByte row,WSByte col){ws_screen_position(&screen,row,col,1);}
static void extra_text(const char *text){literal((const WSByte *)text,(WSWord)(strlen(text)+1));}
static void extra_glyph(WSByte c){if(c<32 || c==127)terminal(0,c);else ws_screen_glyph(&screen,c);}
static void extra_catalog(WSWord token){ws_print_catalog(&message,token);}
static int extra_command(WSByte group,WSWord token)
{
    int result;
    int (*entry)(WSExtra *,WSWord);
    if(token==WS_STARTUP)group=WS_START;
    if(token==WS_FILENAME || token==WS_OPEN)group=WS_BROWSE;
    if(token==WS_DISK_OPEN)group=WS_UI;
    if(group==WS_FILES && token==WS_SAVE && extra_state.disk.active==1)group=WS_DISK;
    if(group==WS_PRINT && extra_state.disk.active==1 && !extra_command(WS_DISK,WS_DISK_FLUSH))return 1;
    entry=(int (*)(WSExtra *,WSWord))module_entry(group);
    if(!entry)return token==WS_SAVE?255:0;
    extra.view=&view;extra.inspector=inspector;extra.trace=&inspect_enabled;extra.full=&full_redraw;
    extra.screen=&screen;extra.directory_enabled=&directory_enabled;extra.status=status_line;extra.clear_eol=ws_screen_clear_eol;extra.navigation=&nav;extra.ruler=&ruler;extra.row_options=&row_options;extra.message=&message;extra.state=&extra_state;
    extra.terminal_options=old_options;extra.scratch=extra_scratch;extra.literal=literal;extra.tabs=tabs;extra.fcb=fcb;extra.resident_text=(WSByte *)resident_text;
    extra.directory_entry=extra_scratch+1664;extra.directory_names=extra_scratch;
    extra.disk_name=(char *)disk_name;extra.filename=(char *)filename;extra.document_mode=document_mode;
    extra.first_key=keyboard.first_key;extra.second_key=keyboard.second_key;extra.cursor_column=cursor.document_column;
    extra.activity=activity;
    extra.pending=extra_pending;extra.redraw=editor_screen;extra.flush=flush;extra.key=key;extra.clear=clear_screen;extra.text=extra_text;extra.position=extra_position;extra.glyph=extra_glyph;extra.catalog=extra_catalog;
    extra.apply=ws_nav_apply;extra.type=ws_nav_type;extra.column=ws_nav_column;extra.line_start=ws_nav_line_start;
    extra.line_end=ws_nav_line_end;extra.next_line=ws_nav_next_line;extra.previous_line=ws_nav_previous_line;
    extra.replace=ws_nav_replace;extra.changed=ws_nav_changed;
    result=entry(&extra,token);activity(0,0);
    if(result==14)return extra_command(WS_EDIT,0x0214);
    if(result>=256)return extra_command((WSByte)(result-256),token);
    if(result>=5 && result<=12)return extra_command((WSByte)(WS_BROWSE+result-5),token);
    if(result==13)return extra_command(WS_PRINT,WS_MERGED);
    if(group==WS_DISK && result==2)return extra_command(WS_DBLOCK,token);
    if(group==WS_EDIT && result==4){if(!extra_command(WS_DISK,WS_DISK_FLUSH))return 1;return extra_command(WS_DSEARCH,token);}
    if((group==WS_DBLOCK || group==WS_DSEARCH || token==WS_DISK_OPEN) && result==3)return extra_command(WS_DISK,WS_DISK_RELOAD);
    return result;
}
static void opening_menu(void)
{extra_command(WS_UI,WS_MENU);}
/* Recovered filename-entry deletion/clear/cancel/restore operations. */
static void inspect_word(unsigned char offset,unsigned short value)
{inspector[offset]=(unsigned char)(value>>8);inspector[offset+1]=(unsigned char)value;}
static unsigned short line_number(unsigned short begin,unsigned short end,unsigned short number)
{
    frame_status+=end-begin;
    return number+ws_nav_count_lines(&nav,begin,end);
}
static int editor_screen(void)
{
    unsigned char pass,row,changed,found=0,cursor_row=2,count;
    unsigned short position,file_line,cursor_start;
    WSViewRow *cached;
    frame_rows=frame_wire=frame_status=0;
    if(extra_state.help_level==3 && !main_help_drawn) {
        ws_screen_position(&screen,1,0,1);ws_print_catalog(&message,extra_state.alternate_help?16:12);
        help_row=screen.row<21?screen.row+1:9;main_help_drawn=1;
    }
    ruler.source_row=help_row;
    view.first=(unsigned char)(help_row+(document_mode && ruler.enabled?1:0));
    nav.height=24-view.first;
    row_input.block_begin=nav.block_begin;row_input.block_end=nav.block_end;
    row_input.block_visible=(WSByte)ws_nav_block_visible(&nav);
    row_input.block_columns=nav.column_mode;
    row_input.block_left=nav.block_column_begin<nav.block_column_end?nav.block_column_begin:nav.block_column_end;
    row_input.block_right=nav.block_column_begin>nav.block_column_end?nav.block_column_begin:nav.block_column_end;
    if(nav.column_mode){row_input.block_begin=ws_nav_line_start(&nav,nav.block_begin<nav.block_end?nav.block_begin:nav.block_end);row_input.block_end=ws_nav_next_line(&nav,nav.block_begin>nav.block_end?nav.block_begin:nav.block_end);}
    row_input.block_markers=(WSByte)(nav.block_hidden || row_input.block_visible?0:nav.block_flags);
    if(!full_redraw && !row_input.block_markers && ws_view_locate_cursor(&view,&nav,scroll,&cursor_row,
                                            &cursor.document_column,&editor_file_line)) {
        cursor.screen_column=(unsigned char)(cursor.document_column-scroll);
        goto ready;
    }
    cursor_start=ws_nav_line_start(&nav,nav.position);
    if(full_redraw)ws_view_invalidate(&view);
    else ws_view_prepare(&view,&nav,&screen);
    for(pass=0;pass<10;++pass) {
        position=nav.view_start;found=changed=0;
        if(view.valid && view.rows[view.first].start==position)
            file_line=view.rows[view.first].line_before;
        else if(view.first<23 && view.rows[view.first+1].valid &&
                view.rows[view.first+1].start==ws_nav_next_line(&nav,position))
            file_line=(unsigned short)(view.rows[view.first+1].line_before-
                line_number(position,view.rows[view.first+1].start,0));
        else file_line=line_number(0,position,(WSWord)extra_state.disk.line);
        for(row=view.first;row<24;++row) {
            cached=view.rows+row;
            if(cached->valid==1 && cached->start==position && cached->line_before==file_line &&
               (found || !ws_view_cursor_row(cached,&nav))) {
                position=cached->next;file_line=cached->line_after;continue;
            }
            row_input.start=position;row_input.cursor_byte=nav.position;row_input.size=nav.size;
            row_input.horizontal_scroll=scroll;row_input.flags=0;row_input.cursor_line=(WSByte)(!found && position==cursor_start);
            cursor.suppressed=found?255:0;
            if(editor_input)collect_input();
            ++frame_rows;if(!ws_row_render(&row_state,&row_input,line,map))return 0;
            if(row_state.run.horizontal_scroll!=scroll) {
                scroll=row_state.run.horizontal_scroll;ws_view_invalidate(&view);changed=1;break;
            }
            ws_view_set_row(&view,row,&nav,position,row_state.next,file_line);
            frame_status+=row_state.next-position;
            if(row_state.cursor_found){
                found=1;cursor_row=row;editor_file_line=line_number(position,nav.position,file_line);
            }
            file_line=cached->line_after;
            position=row_state.next;count=row==23?79:80;
            ws_screen_line(&screen,row,0,line,count);
        }
        if(!changed && !found) {
            position=nav.position;
            while(position && (document[position-1]&127)!=10)--position;
            if(position==nav.view_start)return 0;
            nav.view_start=position;ws_view_invalidate(&view);changed=1;
        }
        if(!changed)break;
    }
    if(pass==10 || !found)return 0;
ready:
    view.valid=1;view.position=nav.position;view.revision=nav.revision;
    view.size=nav.size;view.cursor_row=cursor_row;view.scroll=scroll;
    if(ruler.horizontal_scroll!=scroll)ruler.drawn=0;
    ruler.horizontal_scroll=scroll;
    if(ws_ruler_build(&ruler,line))ws_screen_line(&screen,ruler.source_row,0,line,80);
    status_line(1);activity(0,0);ws_screen_position(&screen,cursor_row,cursor.screen_column,1);flush();
    if(inspect_enabled) {
        unsigned char bank;
        memcpy(inspector,"WSNAVv1!",8);inspector[8]=0;
        inspector[9]=nav.insert;inspector[10]=nav.modified;inspector[11]=nav.height;
        inspect_word(12,nav.size);inspect_word(14,nav.position);inspect_word(16,nav.view_start);
        inspect_word(18,cursor.document_column);inspector[20]=cursor_row;inspector[21]=cursor.screen_column;
        inspect_word(22,(unsigned short)document);inspect_word(24,(unsigned short)cells);
        inspect_word(26,nav.revision);inspector[28]=view.first;
        /* Read-only debugger metadata: retain this process's mapping before
         * I$Read sleeps and OS-9 schedules another task. Never remap memory. */
        for(bank=0;bank<8;++bank)inspector[32+bank]=*((volatile unsigned char *)0xffa8+bank);
        inspect_word(40,frame_rows);inspect_word(42,frame_wire);inspect_word(44,frame_status);
        inspect_word(46,prefix_count);inspect_word(48,++frame_sequence);
        inspect_word(50,view.inserts);inspect_word(52,view.deletes);
        inspect_word(54,(unsigned short)trace_wire);
        inspect_word(56,frame_wire>sizeof(trace_wire)?(unsigned short)sizeof(trace_wire):frame_wire);
        inspector[58]=screen.physical_height;
        memcpy(inspector+60,&extra_state.disk,20);
        inspect_word(80,extra_state.disk.cached);inspector[82]=extra_state.disk.active;inspector[83]=extra_state.disk.flags;
        inspector[86]=extra_state.disk.owned;
        inspector[8]=1;
    }
    return 1;
}
/* Overlay 7 option prompts are native text input, using the original
 * 1-based margin/tab numbers. Escape accepts the current cursor column. */
static int command_extra(WSWord token)
{
    return extra_command(WS_EDIT,token);
}
static int edit_loop(void)
{
    WSKeyCommand command;
    keyboard.editing=255;
    clear_screen();
    while(!input_failed) {
        if(extra_state.disk.active==1)extra_command(WS_DISK,WS_DISK_PRE);
        if(!ws_view_contains_position(&view,&nav))ws_nav_reveal(&nav);
        if(!editor_screen())return 0;
        if(extra_state.spell_prompt){extra_command(WS_CORRECT,WS_CORRECTION);goto completed;}
        ws_read_key_command(editing_keys,&keyboard,&keyboard_io,&command);
        if(keyboard.prefix_status){ws_view_overlay(&view,screen.row);ruler.drawn=main_help_drawn=0;}
        if(command.matched) {
            if((command.token&0xfffe)==0x6a9c || command.token==0x0218)ws_view_invalidate(&view);
            if(extra_state.disk.active==1 && extra_command(WS_DISK,command.token))goto completed;
            if(command.token!=0x68f5)extra_state.decimal_active=0;
            if(command.token==0x0206) {
                if(!nav.modified || extra_command(WS_START,command.token))return 1;
            } else if(command.token==0x0204 || command.token==0x0202 || command.token==0x0200) {
                if(extra_command(WS_FILES,WS_SAVE)) {
                    extra_command(WS_START,WS_SAVE_ERROR);
                } else {
                    nav.modified=0;
                    if(command.token==0x0202)return 1;
                    if(command.token==0x0200)return 2;
                }
            } else if(command.token==0x68f5){command_extra(command.token);
            } else if(nav.column_mode && (command.token==0x020c || command.token==0x020e || command.token==0x0210)) {
                command_extra(command.token);ws_view_invalidate(&view);
            } else if(command.token==0x6779 && (message.options[9]>1 || (document_mode && ruler.left_margin))) {
                command_extra(WS_RETURN);ws_view_invalidate(&view);
            } else if(!ws_nav_apply(&nav,command.token) && !command_extra(command.token))terminal(0,7);
        } else if(!command.matched && keyboard.first_key>=32 && keyboard.first_key<127) {
            if(!ws_nav_type(&nav,(WSByte)(keyboard.first_key=='-' && document_mode && message.options[3]?30:keyboard.first_key)))terminal(0,7);
            else if(extra_state.decimal_active)command_extra(WS_DECIMAL);
            else if(document_mode && message.options[0] && !ruler.margin_release && ws_nav_column(&nav)>ruler.right_margin)command_extra(WS_WRAP);
        } else terminal(0,7);
completed:
        if(extra_state.disk.active==1)extra_command(WS_DISK,WS_DISK_POST);
        else if(nav.size>WS_LOCAL_GROW && !extra_state.disk.error){extra_state.disk.active=3;extra_command(WS_DISK,WS_DISK_OPEN);}
    }
    return 0;
}
static int edit_document(void)
{
    int result;
    memset(&input_queue,0,sizeof(input_queue));editor_input=1;
    result=edit_loop();editor_input=0;
    return result;
}
static void initialize(void)
{
    activity_state.screen=&screen;activity_state.flush=flush;
    nav.text=document;nav.capacity=sizeof(document);
    screen.cells=cells;screen.output=terminal;screen.pump=pump;
    message.resident_text=resident_text;message.resident_size=sizeof(resident_text);
    message.messages_size=30080;message.catalog=message_catalog;message.catalog_size=sizeof(message_catalog);
    message.read_message=resource_byte;message.prompt_action=prompt_action;
    keyboard_io.prepare=keyboard_io.idle=idle;keyboard_io.poll=poll_key;keyboard_io.show_prefix=prefix;
    cursor.scroll_padding=20;cursor.ruler_drawn=255;row_input.text=document;row_input.options=&row_options;row_input.cursor=&cursor;
    extra_command(WS_START,WS_SETUP);
}
int main(int argc,char **argv)
{
    int path;
    WSKeyCommand command;
    extra.argc=argc;extra.argv=argv;initialize();if(!extra_command(WS_START,WS_ARGUMENTS) || !extra_command(WS_START,WS_DATA_DIRECTORY)){modules_close();return 1;}
    path=open_file("WSMSGS.OVR\r");
    if(path<0){modules_close();report("ws: WSMSGS.OVR I/O error\r\n");return 1;}
    resource_path=(unsigned char)path;
    if(!(terminal_valid=(WSByte)extra_command(WS_START,WS_RAW))){close_file(resource_path);modules_close();report("ws: bad terminal\r\n");return 1;}
    activity_state.enabled=1;
    if(!extra_state.launch)extra_command(WS_UI,WS_STARTUP);
    while(!input_failed && !message.error) {
        if(extra_state.launch){document_mode=extra_state.launch_document;message.document_flag=document_mode;goto named_document;}
        keyboard.editing=0;opening_menu();
        ws_read_key_command(opening_keys,&keyboard,&keyboard_io,&command);
        if(input_failed)break;
        if(!command.matched){terminal(0,7);continue;}
        if(command.token==0x2d2d)break;
        if(command.token==0x2980){directory_enabled=directory_enabled?0:255;continue;}
        if(command.token==0x0100 || command.token==0x0102) {
            document_mode=command.token==0x0100?255:0;message.document_flag=document_mode;
            if(extra_command(WS_UI,WS_FILENAME)) {
named_document:
                if(!extra_command(WS_FILES,WS_OPEN) || (extra_state.disk.active==2 && !extra_command(WS_DISK,WS_DISK_OPEN))) {
                    if(extra_state.disk.active)extra_command(WS_DISK,WS_DISK_CLOSE);
                    if(extra_state.launch){message.error=1;break;}
                    extra_command(WS_START,WS_OPEN_ERROR);
                } else {
                    int result;extra_state.launch=0;scroll=0;result=edit_document();
                    if(result && extra_state.disk.active)extra_command(WS_DISK,WS_DISK_CLOSE);
                    if(result!=1)break;
                }
            }
        } else if(!command_extra(command.token))terminal(0,7);
    }
    ws_screen_attribute(&screen,0);terminal(0,12);flush();
    if(terminal_valid)terminal_options(old_options,1);
    close_file(resource_path);
    modules_close();
    if(message.error || input_failed){report("ws: I/O error\r\n");return 1;}
    return 0;
}
