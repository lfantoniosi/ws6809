/* Native document/window adapters for the original editing commands.
 * Source: $63D0..$659C, $65C3..$65E8, $67A3..$68C9, $6A03..$6A99;
 * word classes: resident $17BF..$17FD; line deletion: overlay 17 $7625.
 * Original source-window/row-table operations become document byte offsets.
 * No instruction translation or software CPU state is used here.
 */
#include "ws_navigation.h"
#include "ws_endings.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif
static WSByte newline(WSByte c) {c&=127;return c==13 || c==10 || c==12;}
#ifndef _CMOC_VERSION_
WSWord ws_nav_count_lines(const WSNavigation *n,WSWord begin,WSWord end)
{
    WSWord count=0;WSByte c;
    while(begin<end) {
        c=n->text[begin]&127;
        if(c==10 || (c==13 && (begin+1==n->size || (n->text[begin+1]&127)!=10)))++count;
        ++begin;
    }
    return count;
}
static short edit_line_count(const WSNavigation *n,WSWord begin,WSWord end)
{return (short)ws_nav_count_lines(n,begin?begin-1:0,end<n->size?end+1:end);}
#else
extern short ws_nav_edit_line_count(const WSNavigation *,WSWord,WSWord);
#define edit_line_count ws_nav_edit_line_count
#endif
static WSByte space(WSByte c) {return (c&127)==32 || (c&127)==9;}
static WSByte punctuation(WSByte c)
{c&=127;return c==':' || c=='.' || c==',' || c==';' || c=='?' || c=='!';}
static WSWord advance(const WSNavigation *n,WSWord column,WSByte c)
{
    c&=127;if(c==9)return WS_TAB_NEXT(column);
    if(c<32 && n->classes){if(n->classes[c]==1)return column-1;return column+(n->classes[c]==3?1:0);}
    return column+(c<32?2:1);
}
WSWord ws_nav_line_start(const WSNavigation *n,WSWord p)
{
    if(p>n->size)p=n->size;
    if(p<n->size && p && (n->text[p]&127)==10 && (n->text[p-1]&127)==13)--p;
    while(p && !newline(n->text[p-1]))--p;
    return p;
}
WSWord ws_nav_line_end(const WSNavigation *n,WSWord p)
{while(p<n->size && !newline(n->text[p]))++p;return p;}
WSWord ws_nav_next_line(const WSNavigation *n,WSWord p)
{
    p=ws_nav_line_end(n,p);
    if(p<n->size) {
        if((n->text[p++]&127)==13 && p<n->size && (n->text[p]&127)==10)++p;
    }
    return p;
}
WSWord ws_nav_previous_line(const WSNavigation *n,WSWord p)
{
    p=ws_nav_line_start(n,p);if(!p)return 0;
    --p;if(p && (n->text[p]&127)==10 && (n->text[p-1]&127)==13)--p;
    return ws_nav_line_start(n,p);
}
WSWord ws_nav_column(const WSNavigation *n)
{
    WSWord p=ws_nav_line_start(n,n->position),column=0;
    while(p<n->position)column=advance(n,column,n->text[p++]);
    return column;
}
static WSWord at_column(const WSNavigation *n,WSWord p,WSWord goal)
{
    WSWord column=0,next;
    while(p<n->size && !newline(n->text[p])) {
        next=advance(n,column,n->text[p]);if(next>goal)break;
        column=next;++p;
    }
    return p;
}
static WSWord move_lines(const WSNavigation *n,WSWord p,int rows)
{
    WSWord next;
    p=ws_nav_line_start(n,p);
    while(rows>0) {
        next=ws_nav_next_line(n,p);
        if(next==p || (next==n->size && n->size && !newline(n->text[n->size-1])))break;
        p=next;--rows;
    }
    while(rows<0) {next=ws_nav_previous_line(n,p);if(next==p)break;p=next;++rows;}
    return p;
}
void ws_nav_reveal(WSNavigation *n)
{
    WSWord p,next,target;
    WSByte rows=0;
    if(n->view_start>n->size)n->view_start=n->size;
    n->view_start=ws_nav_line_start(n,n->view_start);
    if(n->position<n->view_start){n->view_start=ws_nav_line_start(n,n->position);return;}
    p=n->view_start;target=ws_nav_line_start(n,n->position);
    while(p<target) {
        next=ws_nav_next_line(n,p);if(next==p)break;
        p=next;
        if(++rows>=n->height) {n->view_start=ws_nav_next_line(n,n->view_start);--rows;}
    }
}
static WSWord left(const WSNavigation *n,WSWord p)
{
    if(p) {--p;if(p && (n->text[p]&127)==10 && (n->text[p-1]&127)==13)--p;}
    return p;
}
static WSWord right(const WSNavigation *n,WSWord p)
{
    if(p<n->size && (n->text[p++]&127)==13 && p<n->size && (n->text[p]&127)==10)++p;
    return p;
}
static WSWord word_left(const WSNavigation *n,WSWord p)
{
    if(!p)return p;
    p=left(n,p);
    while(p && space(n->text[p]))--p;
    if(newline(n->text[p]))return p;
    while(p && !space(n->text[p-1]) && !newline(n->text[p-1]) && !punctuation(n->text[p-1]))--p;
    return p;
}
static WSWord word_end(const WSNavigation *n,WSWord p)
{
    WSByte c;
    if(p<n->size && newline(n->text[p]))return right(n,p);
    while(p<n->size) {
        c=n->text[p];if(space(c) || newline(c))break;
        ++p;if(punctuation(c))break;
    }
    return p;
}
static void changed(WSNavigation *n,WSWord begin,WSWord old_end,WSWord new_end,short lines)
{
    WSWord *mark;
    WSByte i;
    for(i=0;i<2;++i)if(n->block_flags&(1<<i)) {
        mark=i?&n->block_end:&n->block_begin;
        if(*mark>old_end || (*mark==old_end && (i || old_end!=begin)))*mark+=new_end-old_end;
        else if(*mark>begin)*mark=begin;
    }
    for(i=0;i<12;++i)if(n->saved_flags&(1<<i)) {
        mark=n->saved+i;
        if(*mark>=old_end)*mark+=new_end-old_end;
        else if(*mark>begin)*mark=begin;
    }
    n->modified=1;++n->revision;n->edit_begin=begin;n->edit_old_end=old_end;
    n->edit_new_end=new_end;n->edit_lines=lines;
}
void ws_nav_changed(WSNavigation *n,WSWord begin,WSWord old_end,WSWord new_end,short lines)
{changed(n,begin,old_end,new_end,lines);}
int ws_nav_replace(WSNavigation *n,WSWord begin,WSWord end,const WSByte *text,WSWord count)
{
    short lines=0,delta=(short)(count-(end-begin));
    if(begin>end || end>n->size || (delta>0 && delta>n->capacity-n->size))return 0;
    lines=-edit_line_count(n,begin,end);
    memmove(n->text+begin+count,n->text+end,n->size-end);
    if(count)memcpy(n->text+begin,text,count);
    n->size+=delta;
    lines+=edit_line_count(n,begin,begin+count);
    if(n->position>=end)n->position+=delta;
    else if(n->position>begin)n->position=begin+count;
    if(n->view_start>=end)n->view_start+=delta;
    else if(n->view_start>begin)n->view_start=begin;
    changed(n,begin,end,begin+count,lines);return 1;
}
/* Editor $6A9C/$6A9D, $6AEC/$6B44 and overlay 4 $7618..$777E.
 * The two marker records become native byte offsets. Transfers use the
 * contiguous OS-9 document in place of the original gap/file windows. */
int ws_nav_block_visible(const WSNavigation *n)
{return n->block_flags==3 && !n->block_hidden && (n->column_mode?
    n->block_column_begin!=n->block_column_end:n->block_begin<n->block_end);}
#ifndef WS_RESIDENT
static void reverse(WSByte *text,WSWord begin,WSWord end)
{
    WSByte c;
    while(begin<end) {--end;if(begin>=end)break;c=text[begin];text[begin++]=text[end];text[end]=c;}
}
static int block_transfer(WSNavigation *n,WSByte copy)
{
    WSWord begin=n->block_begin,end=n->block_end,p=n->position,count=end-begin,target=p;
    if(n->block_flags!=3 || begin>=end || (p>=begin && p<end))return 0;
    if(copy) {
        if(count>n->capacity-n->size)return 0;
        memmove(n->text+p+count,n->text+p,n->size-p);
        memcpy(n->text+p,n->text+begin+(p<begin?count:0),count);
        n->size+=count;
        changed(n,p,p,p+count,WS_EDIT_UNKNOWN);
    } else {
        if(p==end)return 0;
        if(p<begin) {reverse(n->text,p,begin);reverse(n->text,begin,end);reverse(n->text,p,end);}
        else {reverse(n->text,begin,end);reverse(n->text,end,p);reverse(n->text,begin,p);target-=count;}
        changed(n,p<begin?p:begin,p>end?p:end,p>end?p:end,WS_EDIT_UNKNOWN);
    }
    n->block_begin=target;n->block_end=target+count;n->block_flags=3;n->block_hidden=0;
    n->position=target;return 1;
}
#endif
static void remove_range(WSNavigation *n,WSWord begin,WSWord end)
{
    short lines=0;
    if(end<=begin)return;
    lines=-edit_line_count(n,begin,end);
    memmove(n->text+begin,n->text+end,n->size-end);
    n->size-=end-begin;
    lines+=edit_line_count(n,begin,begin);
    if(n->position>=end)n->position-=end-begin;
    else if(n->position>begin)n->position=begin;
    if(n->view_start>=end)n->view_start-=end-begin;
    else if(n->view_start>begin)n->view_start=begin;
    changed(n,begin,end,begin,lines);
}
static int insert_bytes(WSNavigation *n,const WSByte *bytes,WSWord count,WSByte move)
{
    WSWord begin=n->position;
    short lines=0;
    if(count>n->capacity-n->size)return 0;
    lines=-edit_line_count(n,begin,begin);
    memmove(n->text+n->position+count,n->text+n->position,n->size-n->position);
    memcpy(n->text+n->position,bytes,count);n->size+=count;
    lines+=edit_line_count(n,begin,begin+count);
    if(move)n->position+=count;
    changed(n,begin,begin,begin+count,lines);return 1;
}
int ws_nav_type(WSNavigation *n,WSByte c)
{
    if(!n->insert && n->position<n->size && !newline(n->text[n->position])) {
        WSWord begin=n->position;
        n->text[n->position++]=c;changed(n,begin,begin+1,begin+1,0);return 1;
    }
    return insert_bytes(n,&c,1,1);
}
/* Overlay 7 $789B..$78E8. Remove leading white space, find the last
 * nonblank column, then insert the half-distance between the margins.
 * The saved cursor/marker offsets follow the changed leading span. */
#ifndef WS_RESIDENT
int ws_nav_center(WSNavigation *n,WSWord left_margin,WSWord right_margin)
{
    WSWord start=ws_nav_line_start(n,n->position),first=start,end,p,width=0,indent,old;
    while(first<n->size && space(n->text[first]))++first;
    end=ws_nav_line_end(n,first);
    while(end>first && space(n->text[end-1]))--end;
    if(end==first)return 1;
    for(p=first;p<end;++p)width=advance(n,width,n->text[p]);
    if(left_margin+right_margin<width)return 1;
    indent=(left_margin+right_margin-width)/2;old=first-start;
    if(indent>old && indent-old>n->capacity-n->size)return 0;
    if(indent==old)return 1;
    memmove(n->text+start+indent,n->text+first,n->size-first);
    memset(n->text+start,32,indent);n->size+=indent-old;
    if(n->position>=first)n->position+=indent-old;
    else n->position=start+indent;
    changed(n,start,first,start+indent,0);return 1;
}
#endif
static int apply(WSNavigation *n,WSWord token)
{
    WSWord p,q,column;
    WSByte count,kind;
    int rows;
#ifndef WS_RESIDENT
    WSByte crlf[2];
#endif
    if(token>=0x6aa1 && token<=0x6aaa) {
        p=token-0x6aa1;n->saved[p]=n->position;n->saved_flags|=1<<p;return 1;
    }
    if(token>=0x6b5c && token<=0x6b68 && token!=0x6b5e) {
        p=token<0x6b5e?token-0x6b5c+10:token-0x6b5f;
        if(!(n->saved_flags&(1<<p)))return 0;
        q=n->saved[p];n->saved[p]=n->position;n->position=q;return 1;
    }
    switch(token) {
    case 0x6a9c:case 0x6a9d:
        kind=(WSByte)(token==0x6a9c?1:2);p=kind==1?n->block_begin:n->block_end;
        if(kind==1)n->block_column_begin=ws_nav_column(n);else n->block_column_end=ws_nav_column(n);
        if((n->block_flags&kind) && p==n->position)n->block_flags&=(WSByte)~kind;
        else {if(kind==1)n->block_begin=n->position;else n->block_end=n->position;n->block_flags|=kind;}
        n->block_hidden=0;break;
    case 0x0218:n->block_hidden=(WSByte)!n->block_hidden;break;
    case 0x6b5a:case 0x6b5b:
        kind=(WSByte)(token==0x6b5a?1:2);if(!(n->block_flags&kind))return 0;
        n->position=kind==1?n->block_begin:n->block_end;break;
#ifndef WS_RESIDENT
    case 0x020c:case 0x020e:return block_transfer(n,(WSByte)(token==0x020e));
#endif
    case 0x0210:
        if(n->block_flags!=3 || n->block_begin>=n->block_end)return 0;
        p=n->block_begin;q=n->block_end;n->block_flags=0;
        remove_range(n,p,q);n->position=p;break;
    case 0x2ea7:break; /* ^U: original RET, cancel current operation. */
    case 0x63da:n->position=left(n,n->position);break;
    case 0x63d0:n->position=right(n,n->position);break;
    case 0x6403:n->position=word_left(n,n->position);break;
    case 0x6439:
        p=word_end(n,n->position);while(p<n->size && space(n->text[p]))++p;n->position=p;break;
    case 0x6467:n->position=ws_nav_line_start(n,n->position);break;
    case 0x6449:n->position=ws_nav_line_end(n,n->position);break;
    case 0x649a:case 0x64b4:
        column=ws_nav_column(n);
        rows=token==0x649a?1:-1;
        n->position=at_column(n,move_lines(n,n->position,rows),column);break;
    case 0x67f6:case 0x6812:
        column=ws_nav_column(n);
        /* $6836: floor(3 * editable height / 4) + 1, not a full screen. */
        rows=(n->height*3)/4+1;if(token==0x67f6)rows=-rows;
        n->position=at_column(n,move_lines(n,n->position,rows),column);
        n->view_start=move_lines(n,n->view_start,rows);break;
    case 0x6510:
        column=ws_nav_column(n);
        p=ws_nav_next_line(n,n->view_start);
        if(p!=n->view_start && p<=n->size &&
           !(p==n->size && n->size && !newline(n->text[n->size-1]))) {
            n->view_start=p;
            if(n->position<p)n->position=at_column(n,p,column);
        }break;
    case 0x6552:
        column=ws_nav_column(n);
        p=ws_nav_previous_line(n,n->view_start);
        if(p!=n->view_start) {
            n->view_start=p;q=move_lines(n,p,n->height-1);
            if(ws_nav_line_start(n,n->position)>q)n->position=at_column(n,q,column);
        }break;
    case 0x64f8:n->position=at_column(n,n->view_start,ws_nav_column(n));break;
    case 0x6503:n->position=at_column(n,move_lines(n,n->view_start,n->height-1),ws_nav_column(n));break;
    case 0x6b98:n->position=n->view_start=0;break;
    case 0x6b9e:n->position=n->size;break;
    case 0x0242: /* ^Y: both halves of the original physical-line delete. */
        p=ws_nav_line_start(n,n->position);remove_range(n,p,ws_nav_next_line(n,p));break;
    case 0x0246:remove_range(n,n->position,ws_nav_line_end(n,n->position));break;
    case 0x0244:remove_range(n,ws_nav_line_start(n,n->position),n->position);break;
    case 0x68ad: /* ^T leaves following spaces when deleting a word. */
        p=n->position;q=word_end(n,p);
        if(p<n->size && (space(n->text[p]) || newline(n->text[p])))
            while(q<n->size && space(n->text[q]))++q;
        remove_range(n,p,q);break;
    case 0x6864:remove_range(n,n->position,right(n,n->position));break;
    case 0x6843:remove_range(n,left(n,n->position),n->position);break;
    case 0x65c9:
#ifdef WS_RESIDENT
        return 0;
#else
        return insert_bytes(n,crlf,ws_line_ending(n,crlf),0);
#endif
    case 0x6779:
#ifdef WS_RESIDENT
        return 0;
#else
        if(!n->insert && ws_nav_next_line(n,n->position)>n->position) {
            p=ws_nav_next_line(n,n->position);
            if(p<n->size || (n->size && newline(n->text[n->size-1]))) {n->position=p;break;}
        }
        return insert_bytes(n,crlf,ws_line_ending(n,crlf),1);
#endif
    case 0x65c3:n->insert=(WSByte)!n->insert;break;
    case 0x68f5:
        if(!n->document_mode)return ws_nav_type(n,9);
        p=ws_nav_column(n);count=0;
        do {
            ++p;++count;
            if(p>255 || count==255)return 0;
            kind=n->tabs[p>>1];kind=(p&1?kind:kind>>4)&15;
        }while(!kind);
        if(count>n->capacity-n->size && n->insert)return 0;
        while(count--)if(!ws_nav_type(n,32))return 0;
        break;
    default:return 0;
    }
    return 1;
}
int ws_nav_apply(WSNavigation *n,WSWord token)
{
    WSWord old=n->position;int result=apply(n,token);
    if(result && old!=n->position && token!=0x6b5c){n->saved[10]=old;n->saved_flags|=1024;}
    return result;
}
int ws_nav_command(WSNavigation *n,WSWord token)
{
    int result=ws_nav_apply(n,token);
    if(result)ws_nav_reveal(n);
    return result;
}
/* OS-9 CoCo SS.KySns bits distinguish Right Arrow (HT) from Ctrl-I (HT),
 * and Up Arrow (FF) from Ctrl-L. Letter-control bytes remain unchanged. */
WSByte ws_nav_terminal_key(WSByte c,WSByte sense)
{
    if((sense&8) && (c==12 || c==28 || c==19))return 5;
    if((sense&16) && (c==10 || c==26 || c==18))return 24;
    if((sense&32) && (c==8 || c==24 || c==16))return 19;
    if((sense&64) && (c==9 || c==25 || c==17))return 4;
    return c;
}
