/* Shared native modal UI, used only while an overlay is executing. */
#include <cmoc.h>
#include "ws_extra.h"
static void prompt_erase(WSExtra *api)
{
    WSByte row=api->screen->row,column=api->screen->column;
    if(column)--column;
    else {if(!row)return;--row;column=api->screen->width-2;}
    api->position(row,column);api->clear_eol(api->screen);api->position(row,column);
}
/* Replace prefix help and old prompt text, leaving the status and document
 * below the prompt band intact. Covered document rows must be restored even
 * when a dialog is cancelled before it changes the document. */
static void prompt_begin(WSExtra *api)
{
#ifdef WS_PROMPT_CLEAR_SCREEN
    /* The disk block module has no room for the band-management code. */
    api->clear();api->status(1);
#else
    WSByte row,last=api->screen->row;
    if(last<6)last=6;
    if(last<api->view->first)last=api->view->first;
    if(last>22)last=22;
    for(row=1;row<=last;++row) {
        api->position(row,0);api->clear_eol(api->screen);
        if(row>=api->view->first && api->view->rows[row].valid)api->view->rows[row].valid=2;
    }
    api->ruler->drawn=0;
#endif
    api->position(2,0);
}
#ifdef WS_PROMPT_CLEAR_SCREEN
static int prompt(WSExtra *api,const char *label,char *text,WSByte limit)
#else
static int prompt_read(WSExtra *api,const char *label,char *text,WSByte limit)
#endif
{
    WSByte count=0;
    int c;
#ifdef WS_PROMPT_CLEAR_SCREEN
    prompt_begin(api);
#endif
    api->text(label);
    for(;;) {
        c=api->key();
        if(c<0 || c==21 || c==27){text[0]=0;return 0;}
        if(c==13){text[count]=0;return 1;}
        if(c==8 || c==19 || c==31 || c==127) {if(count){--count;prompt_erase(api);}}
        else if(c>=32 && c<127 && count<limit){text[count++]=(char)c;api->glyph((WSByte)c);}
    }
}
#ifndef WS_PROMPT_CLEAR_SCREEN
static int prompt(WSExtra *api,const char *label,char *text,WSByte limit)
{prompt_begin(api);return prompt_read(api,label,text,limit);}
#endif
static int notice(WSExtra *api,const char *text)
{api->position(2,0);api->clear_eol(api->screen);api->text(text);if(!api->state->launch){api->text("  Press a key.");api->key();api->clear();}else api->flush();return 1;}
static int confirm(WSExtra *api,const char *text)
{int c;api->position(3,0);api->clear_eol(api->screen);api->text(text);api->text(" (Y/N): ");c=api->key();return c=='Y' || c=='y';}
/* Read-only observation metadata, available before the first document is read.
 * A loading frame is not marked as an editor-ready keyboard checkpoint. */
static void inspect_screen(WSExtra *api)
{
    WSByte i;WSWord pointer;
    if(!*api->trace)return;
    pointer=(WSWord)api->screen->cells;
    memcpy(api->inspector,"WSNAVv1!",8);api->inspector[8]=0;
    api->inspector[24]=(WSByte)(pointer>>8);api->inspector[25]=(WSByte)pointer;
    for(i=0;i<8;++i)api->inspector[32+i]=*((WSByte *)0xffa8+i);
    api->inspector[58]=api->screen->physical_height;
}
