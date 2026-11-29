#include "ws_rect.h"
/* Native rectangular columns. Tabs expand into the same four-column cells
 * used by the original row formatter. Output is fixed-width CR/LF rows. */
static WSWord start(const WSNavigation *n,WSWord p)
{while(p && (n->text[p-1]&127)!=10)--p;return p;}
int ws_rect_extract(const WSNavigation *n,WSByte *out,WSWord capacity,WSWord *length,WSWord *rows,WSWord *width)
{
    WSWord left=n->block_column_begin<n->block_column_end?n->block_column_begin:n->block_column_end;
    WSWord right=n->block_column_begin>n->block_column_end?n->block_column_begin:n->block_column_end;
    WSWord begin=start(n,n->block_begin<n->block_end?n->block_begin:n->block_end);
    WSWord end=start(n,n->block_begin>n->block_end?n->block_begin:n->block_end);
    WSWord p=begin,column,used=0,next;
    WSByte c;
    *rows=0;*width=right-left;
    if(n->block_flags!=3 || !*width || right>240)return 0;
    for(;;) {
        if(*width+2>capacity-used)return 0;
        column=0;
        while(p<n->size && (n->text[p]&127)!=13 && (n->text[p]&127)!=10) {
            c=n->text[p++];
            if(c<32 && c!=9)return 0;
            next=c==9?WS_TAB_NEXT(column):column+1;
            while(column<next){if(column>=left && column<right)out[used++]=c==9?32:c;++column;}
        }
        while(column<right){if(column>=left)out[used++]=32;++column;}
        out[used++]=13;out[used++]=10;++*rows;
        if(begin==end)break;
        if(p<n->size && (n->text[p]&127)==13)++p;
        if(p<n->size && (n->text[p]&127)==10)++p;
        if(p<=begin || p>n->size)return 0;
        begin=p;
    }
    *length=used;return 1;
}
