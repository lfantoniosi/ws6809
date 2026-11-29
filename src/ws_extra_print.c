/* Native OS-9 printer adapter. Ctrl-P inserts WordStar print controls;
 * this command emits their effects and page layout to the selected device. */
#include "ws_extra_common.h"
#include "ws_extra_io.h"
typedef struct {
    WSExtra *api;
    int path,error,input,count,next,unread;
    WSWord position,size,page,line,length,top,bottom,offset,number_column,heading_gap,footer_gap,roll;
    WSByte numbering,started,bold,underline,strike,plain,script,ribbon,overstrike,microjustify;
    const WSByte *text;
    WSByte output[128],used,buffer[256];
    char heading[81],footer[81];
} Print;
static void flush_print(Print *p)
{if(p->used && !p->error){p->error=file_write(p->api,(WSByte)p->path,p->output,p->used);p->used=0;}}
static void byte(Print *p,WSByte c)
{if(p->used==128)flush_print(p);p->output[p->used++]=c;}
static void crlf(Print *p){byte(p,13);byte(p,10);++p->line;}
static void number(Print *p)
{char digits[6];WSByte i=0;WSWord value=p->page;do{digits[i++]=(char)('0'+value%10);value/=10;}while(value);while(i)byte(p,(WSByte)digits[--i]);}
static void controls(Print *,WSByte);
static void caption(Print *p,const char *text)
{WSWord i;WSByte c;for(i=0;i<p->offset;++i)byte(p,32);while(*text){c=(WSByte)*text++&127;if(c=='#')number(p);else if(c<32)controls(p,c);else byte(p,c);}crlf(p);}
static void end_page(Print *p)
{
    WSWord target=p->length>p->bottom?p->length-p->bottom:0;
    if(!p->started)return;
    while(p->line<target)crlf(p);
    if(p->footer[0]){WSWord i;for(i=0;i<p->footer_gap;++i)crlf(p);caption(p,p->footer);}
    else if(p->numbering){while(p->line+2<p->length)crlf(p);{WSWord i;for(i=0;i<p->number_column;++i)byte(p,32);}number(p);crlf(p);}
    byte(p,12);++p->page;p->line=0;p->started=0;
}
static void begin_page(Print *p)
{if(p->started)return;p->started=1;while(p->line<p->top)crlf(p);if(p->heading[0]){WSWord i;caption(p,p->heading);for(i=0;i<p->heading_gap;++i)crlf(p);}}
static int next(Print *p)
{
    int c;
    if(p->unread>=0){c=p->unread;p->unread=-1;return c;}
    if(p->input<0){if(p->position>=p->size)return -1;c=p->text[p->position++];}
    else {
        if(p->next>=p->count){p->count=read_file(p->api,(WSByte)p->input,p->buffer,sizeof(p->buffer));p->next=0;if(p->count<=0){if(p->count<0)p->error=1;return -1;}}
        c=p->buffer[p->next++];
    }
    return c==26?-1:c;
}
static WSWord numeric(const char *s,WSWord old)
{WSWord n=0;while(*s==' ')++s;if(*s<'0' || *s>'9')return old;while(*s>='0' && *s<='9'){n=n*10+*s++-'0';if(n>255)return 255;}return n;}
static int directive(Print *p,char *line)
{
    char a=(char)((WSByte)line[1]&127),b=(char)((WSByte)line[2]&127),*value=line+3;
    if(line[0]!='.')return 0;if(a=='.')return 1;
    if(a>='a' && a<='z')a-=32;if(b>='a' && b<='z')b-=32;
    while(*value==' ')++value;
    if((a=='D' && (b=='F' || b=='M')) || (a=='R' && b=='V') || (a=='A' && b=='V') || (a=='F' && b=='I')){p->error=2;return 1;}
    if(a=='H' && b=='M'){p->heading_gap=numeric(value,2);return 1;}
    if(a=='F' && b=='M'){p->footer_gap=numeric(value,2);return 1;}
    if(a=='S' && b=='R'){p->roll=numeric(value,3);return 1;}
    if(a=='L' && b=='H'){if(!p->plain){WSWord v=numeric(value,8)*15/4;byte(p,27);byte(p,'3');byte(p,(WSByte)(v>255?255:v));}return 1;}
    if(a=='C' && b=='W'){if(!p->plain){WSWord v=numeric(value,12);byte(p,27);byte(p,(WSByte)(v<=8?'g':v<=10?'M':'P'));}return 1;}
    if(a=='U' && b=='J'){p->microjustify=(WSByte)(!(*value=='O' && (value[1]=='F' || value[1]=='f')));return 1;}
    if(a=='P' && b=='A'){end_page(p);return 1;}
    if(a=='C' && b=='P'){if(p->started && p->line+numeric(value,1)>p->length-p->bottom)end_page(p);return 1;}
    if(a=='P' && b=='L'){p->length=numeric(value,66);if(p->length<10)p->length=10;return 1;}
    if(a=='P' && b=='O'){p->offset=numeric(value,8);return 1;}
    if(a=='M' && b=='T'){p->top=numeric(value,3);return 1;}
    if(a=='M' && b=='B'){p->bottom=numeric(value,8);return 1;}
    if(a=='P' && b=='C'){p->number_column=numeric(value,33);return 1;}
    if(a=='O' && b=='P'){p->numbering=0;return 1;}
    if(a=='P' && b=='N'){p->numbering=1;p->page=numeric(value,p->page);return 1;}
    if(a=='H' && b=='E'){strncpy(p->heading,value,80);p->heading[80]=0;return 1;}
    if(a=='F' && b=='O'){strncpy(p->footer,value,80);p->footer[80]=0;return 1;}
    return 0;
}
static void controls(Print *p,WSByte c)
{
    WSByte code,value=0;
    if(p->plain)return;
    switch(c) {
    case 2:p->bold=(WSByte)!p->bold;code=p->bold?'E':'F';break;
    case 4:p->strike=(WSByte)!p->strike;code=p->strike?'G':'H';break;
    case 19:p->underline=(WSByte)!p->underline;byte(p,27);byte(p,'-');byte(p,p->underline);return;
    case 20:case 22:
        value=(WSByte)(p->roll*15/4);
        if(p->script){byte(p,27);byte(p,(WSByte)(p->script==20?'J':'j'));byte(p,value);if(p->script==c){p->script=0;return;}}
        byte(p,27);byte(p,(WSByte)(c==20?'j':'J'));byte(p,value);p->script=c;return;
    case 25:p->ribbon=(WSByte)!p->ribbon;byte(p,27);byte(p,'r');byte(p,p->ribbon);return;
    case 8:byte(p,8);return;
    case 24:p->overstrike=(WSByte)!p->overstrike;return;
    case 14:code='P';break;case 1:code='M';break;
    default:return;
    }
    (void)value;byte(p,27);byte(p,code);
}
static int printer_options(WSByte path,WSByte *options,WSByte set)
{
    WSByte error;
    asm { lda :path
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
int ws_extra_entry(WSExtra *api,WSWord token)
{
    Print p;
    char line[256],name[66];
    WSByte options[32];
    WSWord length,column,i,soft_spaces,line_width,extra_pixels;
    WSByte raw;
    int c,overprint=0,following;
    if(token==0x0108)return 7;
    if(token==0x29ba || token==0x29c1 || token==0x309a)return notice(api,"No print job is active.");
    if(token!=0x0106 && token!=WS_MERGED)return 0;
    memset(&p,0,sizeof(p));p.api=api;p.input=-1;p.unread=-1;p.length=api->state->print_page_length;
    p.offset=api->state->print_margin;p.top=3;p.bottom=8;p.numbering=1;p.number_column=33;p.page=1;p.heading_gap=p.footer_gap=2;p.roll=3;p.microjustify=1;p.plain=api->state->plain_print;
    if(token==WS_MERGED){p.input=file_open(api,api->state->addon_output,1,0);if(p.input<0){file_delete(api,api->state->addon_output);return notice(api,"Cannot read merged print file.");}}
    else if(api->first_key!=11) {
        if(!prompt(api," PRINT FILE? ",name,65) || !name[0])return 1;
        p.input=file_open(api,name,1,0);if(p.input<0)return notice(api,"Cannot open print file.");
    } else if(api->state->disk.active==1){p.input=file_open(api,api->state->disk.names[api->state->disk.slot],1,0);if(p.input<0)return notice(api,"Cannot read disk buffer.");}
    else {p.text=api->navigation->text;p.size=api->navigation->size;}
    p.path=file_open(api,api->state->printer,2,0);
    if(p.path<0){if(p.input>=0)close_file((WSByte)p.input);if(token==WS_MERGED)file_delete(api,api->state->addon_output);api->position(2,0);api->text("Cannot open print device: ");api->text(api->state->printer);api->key();api->clear();return 1;}
    if(api->state->printer_baud && !printer_options((WSByte)p.path,options,0) && options[0]==0){options[21]=(WSByte)((options[21]&240)|(api->state->printer_baud-1));printer_options((WSByte)p.path,options,1);}
    api->message->printing_flag=255;
    api->position(1,0);api->text(" Printing to ");api->text(api->state->printer);api->flush();
    for(;;) {
        length=0;c=next(&p);
        if(c<0)break;
        while(c>=0 && (c&127)!=13 && (c&127)!=10 && length<255){line[length++]=(char)c;c=next(&p);}
        overprint=0;
        if(length==255 && c>=0 && (c&127)!=13 && (c&127)!=10)p.unread=c;
        else if(c>=0 && (c&127)==13){following=next(&p);if(following>=0 && (following&127)!=10){p.unread=following;overprint=1;}}
        line[length]=0;
        if(!directive(&p,line)) {
            if(p.started && p.line+1>p.length-p.bottom)end_page(&p);
            begin_page(&p);for(i=0;i<p.offset;++i)byte(&p,32);column=0;
            soft_spaces=line_width=0;
            for(i=0;i<length;++i){raw=(WSByte)line[i];if(raw==160)++soft_spaces;if((raw&127)>=32)++line_width;else if(raw==9)line_width=WS_TAB_NEXT(line_width);}
            extra_pixels=(p.microjustify && soft_spaces && c>=128 && line_width<api->ruler->right_margin)?(api->ruler->right_margin-line_width)*18/soft_spaces:0;
            for(i=0;i<length;++i) {
                WSByte ch=((WSByte)line[i])&127;
                raw=(WSByte)line[i];
                if(ch==9){do{byte(&p,32);++column;}while(column&WS_TAB_MASK);}
                else if(ch==12){end_page(&p);begin_page(&p);column=0;}
                else if(ch==15 || ch==31){byte(&p,32);++column;}
                else if(ch==6){byte(&p,32);++column;}
                else if(ch==7)byte(&p,127);
                else if(ch==30){if(i+1==length)byte(&p,'-');}
                else if(ch==3){flush_print(&p);api->position(2,0);api->text("Printer pause. Press a key.");api->key();}
                else if(ch<32)controls(&p,ch);
                else {if(raw==160 && extra_pixels && !p.plain){byte(&p,27);byte(&p,32);byte(&p,(WSByte)(extra_pixels>255?255:extra_pixels));}
                    byte(&p,ch);if(raw==160 && extra_pixels){if(p.plain){WSWord j;for(j=0;j<(extra_pixels+9)/18;++j)byte(&p,32);}else{byte(&p,27);byte(&p,32);byte(&p,0);}}
                    if(p.overstrike){byte(&p,8);byte(&p,'-');}++column;}
            }
            if(overprint)byte(&p,13);else crlf(&p);
        }
        flush_print(&p);
        if(p.error)break;
        if(api->pending()){c=api->key();if(c==21 || c==27)break;if(c==16){api->position(2,0);api->text("Printing paused. Ctrl-P resumes; Ctrl-U stops.");c=api->key();if(c==21 || c==27)break;}}
    }
    if(!p.error)end_page(&p);flush_print(&p);
    if(p.input>=0)close_file((WSByte)p.input);
    if(close_file((WSByte)p.path))p.error=1;
    if(token==WS_MERGED)file_delete(api,api->state->addon_output);
    api->message->printing_flag=0;api->message->print_paused=0;
    api->clear();return p.error==2?notice(api,"Use opening-menu M for MailMerge directives."):p.error?notice(api,"Printer write failed."):1;
}
