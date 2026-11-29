#include "ws_extra_common.h"
#include "ws_rect.h"
static WSWord at_column(WSExtra *api,WSWord p,WSWord goal,WSWord *column)
{
    WSNavigation *n=api->navigation;WSWord next;
    *column=0;
    while(p<n->size && (n->text[p]&127)!=13 && (n->text[p]&127)!=10) {
        next=n->text[p]==9?WS_TAB_NEXT(*column):*column+1;if(next>goal)break;*column=next;++p;
    }
    return p;
}
static int rectangle(WSExtra *api,WSWord token)
{
    WSNavigation *n=api->navigation;
    WSWord length,rows,width,left,right,begin,end,row,p,q,column,count,i,first=0,last=0,target_column=api->column(n);
    WSByte prefix[256];
    WSWord target_line=api->line_start(n,n->position),scan,next,visual,raw,removed;
    long projected=n->size;
    short delta;
    int copy=token==0x020e;
    if(!ws_rect_extract(n,api->scratch,n->capacity,&length,&rows,&width))return notice(api,"Invalid column block, control in block, or block too large.");
    left=n->block_column_begin<n->block_column_end?n->block_column_begin:n->block_column_end;
    right=left+width;
    begin=api->line_start(n,n->block_begin<n->block_end?n->block_begin:n->block_end);
    end=api->line_start(n,n->block_begin>n->block_end?n->block_begin:n->block_end);
    if(token!=0x0210 && api->line_start(n,n->position)>=begin && api->line_start(n,n->position)<=end && target_column>=left && target_column<right)
        return notice(api,"Cursor is inside the column block.");
    if(token!=0x0210 && target_column+width>240)
        return notice(api,"Column insertion exceeds column 240.");
    /* Preflight every intermediate size before touching the document. Plain
     * rows use exact deltas; tab expansion reserves its worst-case growth. */
    if(!copy) {
        row=end;
        for(;;) {
            p=row;column=count=0;
            while(p<n->size && column<right && (n->text[p]&127)!=13 && (n->text[p]&127)!=10) {
                next=n->text[p++]==9?WS_TAB_NEXT(column):column+1;count+=next-column;column=next;
            }
            if(count>left) {
                q=count<right?count:right;
                projected+=(long)(left+count-q)-(p-row);
                if(projected>n->capacity)return notice(api,"Not enough space for column deletion.");
            }
            if(row==begin)break;row=api->previous_line(n,row);
        }
    }
    if(token!=0x0210) {
        if(!copy && target_line>=begin && target_line<=end && target_column>=right)target_column-=width;
        row=target_line;
        for(i=0;i<rows;++i) {
            scan=row;visual=raw=removed=0;
            while(scan<n->size && (n->text[scan]&127)!=13 && (n->text[scan]&127)!=10) {
                WSByte c=n->text[scan++];
                if(c<32 && c!=9)return notice(api,"Control in destination column row.");
                next=c==9?WS_TAB_NEXT(visual):visual+1;
                if(c==9 && visual<target_column)raw+=WS_TAB_MASK;
                visual=next;
            }
            if(!copy && row>=begin && row<=end && visual>left)removed=(visual<right?visual:right)-left;
            visual-=removed;
            projected+=width+raw+(target_column>visual?target_column-visual:0);
            if(i+1<rows) {
                next=api->next_line(n,row);
                if(next==row || (next==n->size && n->size && (n->text[n->size-1]&127)!=10))projected+=2;
                row=next;
            }
            if(projected>n->capacity)return notice(api,"Not enough space for column insertion.");
        }
    }
    if(!copy) {
        row=end;
        for(;;) {
            p=row;column=count=0;
            while(p<n->size && column<right && (n->text[p]&127)!=13 && (n->text[p]&127)!=10) {
                WSByte c=n->text[p++];WSWord next=c==9?WS_TAB_NEXT(column):column+1;
                while(column<next){prefix[count++]=c==9?32:c;++column;}
            }
            if(count>left) {
                q=count<right?count:right;
                memmove(prefix+left,prefix+q,count-q);
                delta=(short)(left+count-q)-(short)(p-row);
                if(row<target_line)target_line+=delta;
                if(!api->replace(n,row,p,prefix,left+count-q))return notice(api,"File buffer full.");
            }
            if(row==begin)break;row=api->previous_line(n,row);
        }
        if(token==0x0210){n->block_flags=0;n->position=at_column(api,begin,left,&column);api->clear();return 1;}
        n->position=at_column(api,target_line,target_column,&column);
    }
    row=target_line;
    for(i=0;i<rows;++i) {
        p=at_column(api,row,target_column,&column);
        raw=0;
        if(p<n->size && n->text[p]==9 && column<target_column) {
            raw=1;
            count=(WS_TAB_NEXT(column))-column;
            memset(prefix,32,count);
            if(!api->replace(n,p,p+1,prefix,count))return notice(api,"File buffer full.");
        }
        if(column<target_column) {
            count=target_column-column;
            if(raw)p+=count;
            else {memset(prefix,32,count);if(!api->replace(n,p,p,prefix,count))return notice(api,"File buffer full.");p+=count;}
        }
        if(!api->replace(n,p,p,api->scratch+i*(width+2),width))return notice(api,"File buffer full.");
        if(!i)first=p;last=p+width;
        if(i+1<rows) {
            q=api->next_line(n,row);
            if(q==row || (q==n->size && n->size && (n->text[n->size-1]&127)!=10)) {
                static const WSByte crlf[2]={13,10};
                if(!api->replace(n,n->size,n->size,crlf,2))return notice(api,"File buffer full.");
                q=n->size;
            }
            row=q;
        }
    }
    n->position=first;n->block_begin=first;n->block_end=last;n->block_column_begin=target_column;n->block_column_end=target_column+width;
    n->block_flags=3;n->block_hidden=0;api->clear();return 1;
}

int ws_extra_entry(WSExtra *api,WSWord token)
{if(token==0x020c || token==0x020e || token==0x0210)return rectangle(api,token);return 0;}
