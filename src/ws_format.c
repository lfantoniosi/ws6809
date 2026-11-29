/* Paragraph/window adapters for editor $6BEE/$6CB9 onwards.
 * Hard/soft returns and installed character classes retain WS semantics.
 * The output is native text, not generated instructions or CPU state. */
#include "ws_format.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif
static int blank(WSByte c){return (c&127)==32 || c==9 || c==141 || c==10 || c==138;}
static WSWord advance(const WSFormat *f,WSWord column,WSByte c)
{
    c&=127;
    if(c==9)return WS_TAB_NEXT(column);
    if(c>=32 || c==15 || c==31 || c==6)return column+1;
    if(c==8)return column?column-1:0;
    return column+((f->classes && f->classes[c]==3)?1:0);
}
static int punctuation(WSByte c)
{c&=127;return c==':' || c=='.' || c==',' || c==';' || c=='?' || c=='!';}
/* $6F70: reserve a remainder space for punctuation gaps, then distribute
 * the remaining odd spaces between the left and right ends of the line. */
static int justify(WSByte *out,WSWord first,WSWord *size,WSWord spaces,WSWord capacity,WSWord *cursor,WSByte *alternate)
{
    WSWord p,gaps=0,sentences=0,each,remainder,reserved,left,right,eligible,index=0,amount;
    for(p=first;p<*size;++p)if(out[p]==32){++gaps;if(p>first && punctuation(out[p-1]))++sentences;}
    if(!gaps || !spaces)return 1;
    if(spaces>capacity-*size)return 0;
    each=spaces/gaps;remainder=spaces%gaps;reserved=remainder<sentences?remainder:sentences;
    remainder-=reserved;eligible=gaps-reserved;left=remainder/2;
    if(remainder&1){if(!*alternate)++left;*alternate=(WSByte)!*alternate;}
    right=remainder-left;
    for(p=first;p<*size;++p)if(out[p]==32) {
        amount=each;
        if(reserved && punctuation(out[p-1])){++amount;--reserved;}
        else {if(index<left || index>=eligible-right)++amount;++index;}
        memmove(out+p+amount,out+p,*size-p);memset(out+p,160,amount);
        if(*cursor>=p)*cursor+=amount;
        *size+=amount;p+=amount;
    }
    return 1;
}
int ws_format_paragraph(const WSByte *text,WSWord size,WSWord start,WSWord cursor,WSByte *out,WSWord capacity,
                        const WSFormat *f,WSWord *end,WSWord *length,WSWord *new_cursor)
{
    WSWord p=start,stop=start,used=0,column=f->left,word_begin,word_end,width,line_start=0,k,hyphen,spacing=f->spacing?f->spacing:1;
    WSByte hard=0,words=0,break_after,alternate=f->alternate?*f->alternate:0;
    *new_cursor=0;
    if(f->right<=f->left || f->right>240 || start>size)return 0;
    while(stop<size) {
        if(text[stop]==13){hard=1;break;}
        ++stop;
    }
    *end=stop;
    if(hard){++*end;if(*end<size && (text[*end]&127)==10)++*end;}
    while(p<stop && blank(text[p]))++p;
    if(p==stop){*length=*end-start;if(*length>capacity)return 0;memcpy(out,text+start,*length);*new_cursor=cursor>=start?cursor-start:0;return 1;}
    if(f->left>capacity)return 0;
    memset(out,160,f->left);used=f->left;
    while(p<stop) {
        while(p<stop && blank(text[p]))++p;if(p==stop)break;
        word_begin=p;while(p<stop && !blank(text[p]))++p;word_end=p;
        width=column+(words?1:0);
        for(k=word_begin;k<word_end;++k)width=advance(f,width,text[k]);
        if(words && width>f->right) {
            out[used-1]|=128;
            if(f->justify && !justify(out,line_start+f->left,&used,f->right-column,capacity,new_cursor,&alternate))return 0;
            if(1+spacing*2+f->left>capacity-used)return 0;
            out[used++]=32;
            for(k=0;k<spacing;++k){out[used++]=141;out[used++]=10;}
            line_start=used;memset(out+used,160,f->left);used+=f->left;column=f->left;words=0;
        }
        width=column+(words?1:0);hyphen=word_begin;break_after=0;
        for(k=word_begin;k<word_end;++k){width=advance(f,width,text[k]);if((text[k]==30 || text[k]=='-') && width<=f->right)hyphen=k+1;}
        if(width>f->right && hyphen>word_begin && hyphen<word_end){word_end=hyphen;p=hyphen;break_after=1;}
        if(words){if(used==capacity)return 0;out[used-1]|=128;out[used++]=32;++column;}
        if(word_end-word_begin>capacity-used)return 0;
        for(k=word_begin;k<word_end;++k) {
            if(k==cursor)*new_cursor=used;
            out[used++]=text[k]&127;column=advance(f,column,text[k]);
        }
        words=1;
        if(break_after){
            if(spacing*2+f->left>capacity-used)return 0;
            for(k=0;k<spacing;++k){out[used++]=141;out[used++]=10;}
            line_start=used;memset(out+used,160,f->left);used+=f->left;column=f->left;words=0;
        }
        if(cursor>=word_end && cursor<=p)*new_cursor=used;
    }
    if(hard){if(2>capacity-used)return 0;out[used++]=13;out[used++]=10;}
    if(cursor>=stop)*new_cursor=used-(hard?2:0);
    if(f->alternate)*f->alternate=alternate;
    *length=used;return 1;
}
