#include "ws_paging.h"
static int lines(WSExtra *api,WSWord p,WSByte rows,WSByte backwards)
{
    const WSNavigation *n=api->navigation;
    while(rows--) {
        if(backwards){if(!p)return -1;p=api->previous_line(n,p);}
        else {if(p>=n->size)return 1;p=api->next_line(n,p);}
    }
    return 0;
}
int ws_paging_need(WSExtra *api,WSByte head,WSByte tail,WSWord token)
{
    const WSNavigation *n=api->navigation;const WSView *view=api->view;
    WSWord p=n->position,last=view->rows[23].next;
    WSByte rows=(n->height*3)/4+1;
    switch(token) {
    case 0x63da:case 0x6403:case 0x6843:
        return head && !p?-1:0;
    case 0x63d0:case 0x6864:
        if(!tail)return 0;
        if(p<n->size && (n->text[p]&127)==13 && p+1<n->size && (n->text[p+1]&127)==10)++p;
        return p+1>=n->size?1:0;
    case 0x6439:case 0x68ad:
        if(!tail)return 0;
        if(p<n->size && api->line_end(n,p)==p)return api->next_line(n,p)>=n->size?1:0;
        return 0;
    case 0x64b4:return head && !api->line_start(n,p)?-1:0;
    case 0x649a:
        if(!tail)return 0;
        if(api->next_line(n,p)>=n->size)return 1;
        return api->line_start(n,p)>=view->rows[23].start && last>=n->size?1:0;
    case 0x6552:return head && !n->view_start?-1:0;
    case 0x6510:return tail && last>=n->size?1:0;
    case 0x67f6:return head?lines(api,n->view_start,rows,1):0;
    case 0x6812:return tail?lines(api,last,rows,0):0;
    case 0x0242:case 0x0246:case 0x0244:
        return tail && last>=n->size?1:0;
    default:return 0;
    }
}
