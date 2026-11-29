#include "ws_extra_common.h"
#include "ws_format.h"
static int return_line(WSExtra *api)
{
    WSNavigation *n=api->navigation;
    WSByte bytes[258];
    WSWord p=n->position,count=api->message->options[9],i,used=0,remaining;
    if(!count)count=1;if(count>9)count=9;
    if(api->state->paragraph_indent){api->ruler->left_margin=api->state->base_margin;api->state->paragraph_indent=0;api->ruler->drawn=0;}
    remaining=count;
    if(!n->insert)while(remaining) {
        WSWord next=api->next_line(n,p);
        if(next==p || (next==n->size && n->size && (n->text[n->size-1]&127)!=10))break;
        p=next;--remaining;
    }
    if(remaining) {
        for(i=0;i<remaining;++i){bytes[used++]=13;bytes[used++]=10;}
        if(n->document_mode)for(i=0;i<api->ruler->left_margin;++i)bytes[used++]=32;
        if(!api->replace(n,p,p,bytes,used))return notice(api,"File buffer full.");
        p+=used;
    }
    n->position=p;return 1;
}
static int tab(WSExtra *api)
{
    WSNavigation *n=api->navigation;
    WSWord begin=n->position,column;
    api->state->decimal_active=0;
    if(!n->document_mode || !api->message->options[2])return api->type(n,9);
    if(!api->apply(n,0x68f5))return notice(api,"Cannot insert tab.");
    column=api->column(n);
    if(column<240 && ((api->tabs[column>>1]>>(column&1?0:4))&15)==7) {
        api->state->decimal_gap=begin;api->state->decimal_start=n->position;api->state->decimal_active=1;
    }
    return 1;
}
static int decimal(WSExtra *api)
{
    WSNavigation *n=api->navigation;
    WSWord p=api->state->decimal_start,old=n->position-1;
    WSByte c=api->first_key;
    if(c<'0' || c>'9'){api->state->decimal_active=0;return 1;}
    if(p>api->state->decimal_gap && n->text[p-1]==32) {
        api->replace(n,p-1,p,0,0);--api->state->decimal_start;
        n->edit_begin=p-1;n->edit_old_end=old;n->edit_new_end=old;n->edit_lines=0;
    }
    return 1;
}
static int center(WSExtra *api)
{
    WSNavigation *n=api->navigation;
    WSWord start=api->line_start(n,n->position),first=start,end,p,width=0,indent;
    WSByte spaces[240],c;
    while(first<n->size && ((n->text[first]&127)==32 || n->text[first]==9))++first;
    end=api->line_end(n,first);while(end>first && ((n->text[end-1]&127)==32 || n->text[end-1]==9))--end;
    if(end==first)return 1;
    for(p=first;p<end;++p){c=n->text[p]&127;if(c==9)width=WS_TAB_NEXT(width);else if(c>=32 || api->row_options->control_classes[c]==3)++width;else if(api->row_options->control_classes[c]==1)--width;}
    if(api->ruler->left_margin+api->ruler->right_margin<width)return 1;
    indent=(api->ruler->left_margin+api->ruler->right_margin-width)/2;
    if(indent==first-start)return 1;
    memset(spaces,32,indent);return api->replace(n,start,first,spaces,indent);
}
int ws_extra_entry(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    WSFormat format;
    WSWord start,end,length,cursor,p,pending_delta;
    int c;WSByte prompted=0;
    static const WSByte soft_hyphen=30;
    if(token==0x0234)return center(api);
    if(token==0x68f5)return tab(api);
    if(token==WS_DECIMAL)return decimal(api);
    if(token==WS_RETURN)return return_line(api);
    if(token==0x0248) {
        /* Paragraph tab changes the current left margin without changing text. */
        WSWord c=api->column(n),p=c+1;
        while(p<240 && !((api->tabs[p>>1]>>(p&1?0:4))&15))++p;
        if(!api->state->paragraph_indent)api->state->base_margin=api->ruler->left_margin;
        if(p+3<api->ruler->right_margin){api->ruler->left_margin=(WSByte)p;api->state->paragraph_indent=1;}
        else {api->ruler->left_margin=api->state->base_margin;api->state->paragraph_indent=0;}
        api->ruler->drawn=0;api->clear();return 1;
    }
    if(token!=0x6bee && token!=WS_WRAP)return 0;
    if(!n->document_mode)return 1;
    if(api->message->options[4]) {
        p=n->position;while(p && n->text[p-1]>32)--p;
        if(n->position-p>api->ruler->right_margin-api->ruler->left_margin)for(;;) {
            prompted=1;api->redraw();api->position(1,0);api->text(" HYPHENATE: move cursor, press -; Ctrl-B cancels. ");c=api->key();
            if(c==2 || c==21 || c==27)return 1;
            if(c=='-'){if(api->replace(n,n->position,n->position,&soft_hyphen,1))++n->position;break;}
            if(c==19)api->apply(n,0x63da);if(c==4)api->apply(n,0x63d0);
        }
    }
    start=api->line_start(n,n->position);
    if(start<n->size && n->text[start]=='.') {if(token==0x6bee)n->position=api->next_line(n,start);return 1;}
    /* Include preceding soft lines, while preserving the hard paragraph boundary. */
    while(start>1 && (n->text[start-1]&127)==10 && n->text[start-2]==141)start=api->previous_line(n,start);
    format.left=api->ruler->margin_release?0:api->ruler->left_margin;
    format.right=api->ruler->right_margin;format.spacing=api->message->options[9];
    format.alternate=&api->state->justify_alternate;
    format.justify=api->message->options[1];format.classes=api->row_options->control_classes;
    if(api->state->disk.active==1) {
        if(start==0 && api->state->disk.base)return notice(api,"Move up to load the paragraph start before reformatting.");
        p=start;while(p<n->size && n->text[p]!=13)++p;
        if(p==n->size && api->state->disk.base+api->state->disk.cached<api->state->disk.total)
            return notice(api,"Paragraph exceeds the active window. No reformatting performed.");
    }
    if(!ws_format_paragraph(n->text,n->size,start,n->position,api->scratch,n->capacity,&format,&end,&length,&cursor))return notice(api,"Paragraph does not fit in the file buffer.");
    if(token==WS_WRAP && n->position && n->text[n->position-1]==32 && cursor && api->scratch[cursor-1]!=32) {
        if(length>=n->capacity)return notice(api,"File buffer full.");
        memmove(api->scratch+cursor+1,api->scratch+cursor,length-cursor);api->scratch[cursor++]=32;++length;
    }
    pending_delta=n->size-api->view->size;
    if(!api->replace(n,start,end,api->scratch,length))return notice(api,"File buffer full.");
    n->position=start+cursor;
    if(token==0x6bee)n->position=start+length;
    if(token==WS_WRAP) {
        /* Typing and its automatic wrap form one edit against the last view.
         * The replacement bounds above include the newly typed character. */
        n->edit_old_end-=pending_delta;n->revision=api->view->revision+1;
    }
    if(prompted)api->clear();
    return 1;
}
