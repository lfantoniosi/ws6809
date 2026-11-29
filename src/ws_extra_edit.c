#include "ws_extra_common.h"
#include "ws_endings.h"
#include "ws_extra_io.h"
static void reverse(WSByte *text,WSWord begin,WSWord end)
{WSByte c;while(begin<end){--end;if(begin>=end)break;c=text[begin];text[begin++]=text[end];text[end]=c;}}
static int transfer(WSExtra *api,WSByte copy)
{
    WSNavigation *n=api->navigation;
    WSWord begin=n->block_begin,end=n->block_end,p=n->position,count=end-begin,target=p;
    if(n->block_flags!=3 || begin>=end || (p>=begin && p<end))return notice(api,"Invalid block or cursor inside block.");
    if(copy) {
        if(count>n->capacity-n->size)return notice(api,"File buffer full.");
        memmove(n->text+p+count,n->text+p,n->size-p);
        memcpy(n->text+p,n->text+begin+(p<begin?count:0),count);n->size+=count;
        api->changed(n,p,p,p+count,WS_EDIT_UNKNOWN);
    } else {
        if(p==end)return 1;
        if(p<begin){reverse(n->text,p,begin);reverse(n->text,begin,end);reverse(n->text,p,end);}
        else {reverse(n->text,begin,end);reverse(n->text,end,p);reverse(n->text,begin,p);target-=count;}
        api->changed(n,p<begin?p:begin,p>end?p:end,p>end?p:end,WS_EDIT_UNKNOWN);
    }
    n->block_begin=target;n->block_end=target+count;n->block_flags=3;n->block_hidden=0;n->position=target;return 1;
}
static WSByte upper(WSByte c){c&=127;return c>='a' && c<='z'?c-32:c;}
static WSByte word(WSByte c){c=upper(c);return (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_';}
static int match(WSExtra *api,WSWord p)
{
    WSNavigation *n=api->navigation;
    const char *find=api->state->find;
    WSWord i=0,length=(WSWord)strlen(find);
    WSByte a,b,options=api->state->find_options;
    if(p>n->size || length>n->size-p)return 0;
    if((options&4) && p && word(n->text[p-1]))return 0;
    while(i<length) {
        a=n->text[p+i]&127;b=(WSByte)find[i++];
        if(b==1)continue;
        if(options&2){a=upper(a);b=upper(b);}
        if(a!=b)return 0;
    }
    return !(options&4) || p+length==n->size || !word(n->text[p+length]);
}
static WSWord locate(WSExtra *api,WSWord p)
{
    WSNavigation *n=api->navigation;
    for(;;) {
        if(match(api,p))return p;
        if(api->state->find_options&1){if(!p)break;--p;}
        else {if(p>=n->size)break;++p;}
    }
    return 65535;
}
static int find_text(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    WSExtraState *state=api->state;
    char text[81],options[24];
    WSWord p=n->position,length,replacement,repeats=1,i;
    int c,first=(token!=0x659d),replace=state->replace_mode;
    if(first) {
        replace=token==0x0216;
        if(!prompt(api," FIND? ",text,80) || !text[0])return 1;
        strcpy(state->find,text);
        if(replace){if(!prompt_read(api,"   REPLACE WITH? ",text,80))return 1;strcpy(state->replacement,text);}
        if(!prompt_read(api,"   OPTIONS? (B/U/W/G/N/number): ",options,23))return 1;
        state->find_options=0;repeats=0;
        for(i=0;options[i];++i)switch(upper((WSByte)options[i])) {
        case 'B':state->find_options|=1;break;
        case 'U':state->find_options|=2;break;
        case 'W':state->find_options|=4;break;
        case 'G':state->find_options|=8;break;
        case 'N':state->find_options|=16;break;
        default:if(options[i]>='0' && options[i]<='9' && repeats<1000)repeats=repeats*10+options[i]-'0';
        }
        if(!repeats)repeats=1;
        state->replace_mode=(WSByte)replace;
        if(state->find_options&8)p=(state->find_options&1)?n->size:0;
    } else if(api->state->disk.active==1) {
        if(!state->find[0])return notice(api,"No previous Find command.");
    } else {
        if(!state->find[0])return notice(api,"No previous Find command.");
        if(state->find_options&1){if(!p)return notice(api,"NOT FOUND");--p;}
        else if(p<n->size)++p;else return notice(api,"NOT FOUND");
    }
    length=(WSWord)strlen(state->find);replacement=(WSWord)strlen(state->replacement);
    if(state->disk.active==1){state->find_first=(WSByte)first;state->find_repeats=repeats;return 4;}
    n->saved[11]=n->position;n->saved_flags|=2048;
    for(;;) {
        p=locate(api,p);
        if(p==65535){if(first && !(state->find_options&8)){prompt_begin(api);notice(api,"NOT FOUND");}break;}
        n->position=p;api->clear();api->redraw();
        if(!replace)break;
        c='y';
        if(!(state->find_options&16)){api->position(1,0);api->clear_eol(api->screen);api->text(" REPLACE (Y/N)? ");c=api->key();if(c<0 || c==21 || c==27)break;}
        if(c=='y' || c=='Y') {
            if(!api->replace(n,p,p+length,(const WSByte *)state->replacement,replacement))return notice(api,"File buffer full.");
            n->position=p;
        }
        if(!(state->find_options&8) && !--repeats)break;
        if(state->find_options&1){if(!p)break;--p;}
        else {p+=(c=='y' || c=='Y')?replacement:length;if(p>n->size)break;}
        first=0;
    }
    api->clear();return 1;
}
static int repeat_command(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    WSWord old,delay;
    if(token==0x023c) {
        prompt_begin(api);api->text(" REPEAT NEXT COMMAND: ");
        switch(api->key()) {
        case 19:token=0x63da;break;case 4:token=0x63d0;break;
        case 5:token=0x64b4;break;case 24:token=0x649a;break;
        case 1:token=0x6403;break;case 6:token=0x6439;break;
        case 7:token=0x6864;break;case 25:token=0x0242;break;
        case 23:token=0x6552;break;case 26:token=0x6510;break;
        default:return 1;
        }
    } else token=token==0x023e?0x6552:0x6510;
    api->clear();
    while(!api->pending()) {
        old=n->position;
        if(!api->apply(n,token))break;
        api->redraw();
        if(old==n->position && (token!=0x6552 && token!=0x6510))break;
        delay=api->state->scroll_delay?api->state->scroll_delay:2;
        asm { pshs x
              ldx :delay
              os9 $0a
              puls x }
    }
    if(api->pending())api->key();api->clear();return 1;
}
static int spelling(WSExtra *api)
{
    WSNavigation *n=api->navigation;
    WSWord p=n->position,start,length,i;
    WSByte buffer[256];
    int path,count,index,found,match_word,letters;
    if(!api->state->dictionary[0]) {
        if(!prompt(api," SPELLING WORD LIST? ",api->state->dictionary,65) || !api->state->dictionary[0])return 1;
    }
    path=file_open(api,api->state->dictionary,1,0);
    if(path<0){api->state->dictionary[0]=0;return notice(api,"Cannot open spelling word list.");}
    while(p<n->size) {
        while(p<n->size && !word(n->text[p]))++p;
        start=p;while(p<n->size && (word(n->text[p]) || n->text[p]==39))++p;
        length=p-start;if(!length)break;
        file_seek(api,(WSByte)path,0);found=0;match_word=1;letters=0;
        while((count=read_file(api,(WSByte)path,buffer,sizeof(buffer)))>0 && !found) {
            for(index=0;index<count;++index) {
                WSByte c=buffer[index];
                if(c==13 || c==10 || c==32 || c==9) {
                    if(match_word && letters==(int)length){found=1;break;}
                    letters=0;match_word=1;
                } else {
                    if((WSWord)letters>=length || upper(c)!=upper(n->text[start+letters]))match_word=0;
                    ++letters;
                }
            }
        }
        if(match_word && letters==(int)length)found=1;
        if(!found){n->saved[11]=n->position;n->saved_flags|=2048;n->position=start;close_file((WSByte)path);api->clear();return 1;}
        if(api->pending()){api->key();break;}
    }
    close_file((WSByte)path);(void)i;return notice(api,"Spelling check completed.");
}
static WSByte command_group(WSExtra *api,WSWord token)
{
    WSByte group=WS_EDIT;
    if(api->navigation->column_mode && (token==0x020c || token==0x020e || token==0x0210))group=WS_RECT;
    else if(token==0x0234 || token==0x6bee || token==0x0248 || token==WS_WRAP || token==WS_RETURN || token==WS_DECIMAL || token==0x68f5)group=WS_FORMAT;
    else if(token==0x0106 || token==0x0108)group=WS_PRINT;
    else if(token==0x010a || token==0x0112 || token==0x0114 || token==0x0116 || token==0x010c || token==0x010e || token==0x309a || token==0x0208 || token==0x020a)group=WS_FILES;
    else if(token<256 || token==0x0232 || token==0x0104 || token==0x29ba || token==0x29c1 || token==0x60e5 || token==0x2980 || api->first_key==15)group=WS_UI;
    return group;
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    int c;WSByte group;
    if(token==0x659d && api->state->spell_active)token=0x0214;
    group=command_group(api,token);if(group!=WS_EDIT)return 256+group;
    if(token==0x65c9 || token==0x6779) {
        WSWord old=n->position,view=n->view_start,next;WSByte bytes[2],count;
        if(token==0x6779 && !n->insert) {
            next=api->next_line(n,old);
            if(next>old && (next<n->size || (n->size && ((n->text[n->size-1]&127)==13 || (n->text[n->size-1]&127)==10 || (n->text[n->size-1]&127)==12)))) {
                n->position=next;n->saved[10]=old;n->saved_flags|=1024;return 1;
            }
        }
        count=ws_line_ending(n,bytes);
        if(!api->replace(n,old,old,bytes,count))return 0;
        n->view_start=view;n->position=token==0x65c9?old:old+count;
        if(n->position!=old){n->saved[10]=old;n->saved_flags|=1024;}
        return 1;
    }
    if(token==0x020c || token==0x020e){n->saved[11]=n->position;n->saved_flags|=2048;return transfer(api,(WSByte)(token==0x020e));}
    if(token==0x0214) {
        if(api->state->spell_active) {
            api->state->spell_prompt=1;
            strcpy(api->state->find,"@");api->state->replacement[0]=0;
            api->state->find_options=16;api->state->replace_mode=1;
            if(api->state->disk.active==1){api->state->spell_prompt=0;api->state->find_first=1;api->state->find_repeats=1;return 4;}
            {WSWord p=n->position;while(p<n->size && n->text[p]!='@')++p;
             if(p==n->size){api->state->spell_prompt=0;return notice(api,"No more spelling flags.");}
             api->replace(n,p,p+1,0,0);n->position=p;api->clear();return 1;}
        }
        return spelling(api);
    }
    if(token==0x0212 || token==0x0216 || token==0x659d)return find_text(api,token);
    if(token==0x023c || token==0x023e || token==0x0240)return repeat_command(api,token);
    if(token==WS_QUOTE) {
        api->position(1,0);api->catalog(28);c=api->key();
        if(c<0 || c==32 || c==26 || c==21 || c==27)return 1;
        if((c>='A' && c<='Z') || (c>='a' && c<='z'))c&=31;
        if(c!=26)api->type(n,(WSByte)c);api->clear();return 1;
    }
    return 0;
}
