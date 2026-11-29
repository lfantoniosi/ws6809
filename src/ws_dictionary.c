#include "ws_dictionary.h"
#ifdef _CMOC_VERSION_
#include <cmoc.h>
#else
#include <string.h>
#endif
static WSWord little(const WSByte *p){return (WSWord)p[0]+((WSWord)p[1]<<8);}
int ws_dictionary_compare(const char *a,const char *b)
{int x=(int)strlen(a)-(int)strlen(b);return x?x:strcmp(a,b);}
int ws_dictionary_init(WSDictionary *d)
{
    int got=d->read(d->context,0UL,d->header,2048);WSWord i;WSByte c;
#ifndef WS_DICTIONARY_ITERATE_ONLY
    WSWord row,column,width;WSOffset position;
#endif
    d->offset=2048;d->bucket=0;d->left=0;
    if(got>=29 && !memcmp(d->header,"\r\nMicroPro SpellStar 1.4\r\n\032",27)) {
        if(got!=2048)return 0;
        d->kind=1;d->count=little(d->header+27);
#ifndef WS_DICTIONARY_ITERATE_ONLY
        /* A row starts at each suffix length. Cache these once, rather than
         * rescanning all shorter words for every lookup in a whole book. */
        position=2048;
        for(row=0;row<35;++row) {
            d->rows[row]=position;width=((row+1)*5+7)/8;
            for(column=0;column<27;++column)position+=(WSOffset)little(d->header+29+2*(row*27+column))*width;
        }
#endif
        return 1;
    }
    if(got>=8 && !memcmp(d->header,"WSD1",4)) {
        d->kind=2;d->count=((WSWord)d->header[4]<<8)+d->header[5];d->offset=8;return 1;
    }
    if(got>=2 && (d->header[0]=='D' || d->header[0]=='S' || d->header[0]=='I') && d->header[1]>0 && d->header[1]<39 && got>=2+d->header[1]) {
        for(i=0;i<d->header[1];++i){c=d->header[2+i]&127;if(!((c>='A' && c<='Z') || (c>='a' && c<='z') || c==39 || c=='&'))break;}
        if(i==d->header[1]){d->kind=3;d->offset=0;d->count=0;return 1;}
    }
    d->kind=0;d->count=0;d->offset=0;return got>=0;
}
static int unpack(WSDictionary *d,WSOffset offset,WSByte length,WSByte letter,char *out)
{
    WSByte packed[24],i,bits=0,value,escape=0;WSWord acc=0,pos=0,n=(length*5+7)/8;
    if(length>35 || d->read(d->context,offset,packed,n)!=n)return -1;
    *out++=(char)letter;
    for(i=0;i<length;++i) {
        while(bits<5){acc=(acc<<8)|packed[pos++];bits+=8;}
        bits-=5;value=(WSByte)((acc>>bits)&31);
        if(escape){*out++=(char)value;escape=0;}
        else if(value<26)*out++=(char)('A'+value);
        else if(value==27)*out++=39;
        else if(value==28)*out++='&';
        else if(value==29)escape=1;
        else return -1;
    }
    *out=0;return 1;
}
int ws_dictionary_next(WSDictionary *d,char *out)
{
    WSByte c;int n;WSWord used=0;
    if(d->kind==1) {
        if(!d->count)return 0;
        while(!d->left) {
            if(d->bucket>=35*27)return -1;
            d->length=(WSByte)(d->bucket/27+1);d->letter=(WSByte)('A'+d->bucket%27);
            d->left=little(d->header+29+2*d->bucket++);
        }
        n=unpack(d,d->offset,d->length,d->letter,out);
        d->offset+=(d->length*5+7)/8;--d->left;--d->count;return n;
    }
    if(d->kind==2) {
        if(!d->count)return 0;
        n=d->read(d->context,d->offset,(WSByte *)out,40);if(n!=40)return -1;
        out[39]=0;d->offset+=40;--d->count;return 1;
    }
    /* $158B ADD records: selection D/S, byte length, then that many letters. */
    if(d->kind==3) {
        WSByte record[2];WSWord i;
        n=d->read(d->context,d->offset,record,2);
        if(!n || (n>0 && record[0]==26))return 0;
        if(n!=2 || (record[0]!='D' && record[0]!='S' && record[0]!='I') || !record[1] || record[1]>38)return -1;
        d->letter=record[0];n=d->read(d->context,d->offset+2,(WSByte *)out,record[1]);
        if(n!=record[1])return -1;out[n]=0;d->offset+=2+n;
        for(i=0;i<(WSWord)n;++i)if(out[i]>='a' && out[i]<='z')out[i]-=32;
        return 1;
    }
    for(;;) {
        n=d->read(d->context,d->offset++,&c,1);if(n<0)return -1;
        if(!n || c==26){out[used]=0;return used?1:0;}
        c&=127;if(c>='a' && c<='z')c-=32;
        if((c>='A' && c<='Z') || c==39 || c=='&') {if(used<38)out[used++]=(char)c;}
        else if(used){out[used]=0;return 1;}
    }
}
#ifndef WS_DICTIONARY_ITERATE_ONLY
int ws_dictionary_find(WSDictionary *d,const char *word)
{
    WSOffset off=2048;WSWord bucket,i,n,width,lo,hi,mid;WSByte length;char value[40];int c;
    if(!strcmp(word,"A") || !strcmp(word,"I"))return 1;
    length=(WSByte)strlen(word);
    if(d->kind==1) {
        if(length<2 || length>36 || word[0]<'A' || word[0]>'Z')return 0;
        --length;
        /* CMOC preserves byte arithmetic here: widen before multiplying so
         * buckets 256 and above do not wrap to the first dictionary rows. */
        bucket=((WSWord)length-1)*27+(WSWord)(WSByte)word[0]-'A';
        width=(length*5+7)/8;off=d->rows[(WSWord)length-1];
        for(i=((WSWord)length-1)*27;i<bucket;++i)off+=(WSOffset)little(d->header+29+2*i)*width;
        n=little(d->header+29+2*bucket);lo=0;hi=n;
        while(lo<hi){mid=lo+(hi-lo)/2;if(unpack(d,off+(WSOffset)mid*width,length,(WSByte)word[0],value)<0)return -1;c=strcmp(value,word);if(!c)return 1;if(c<0)lo=mid+1;else hi=mid;}
        return 0;
    }
    if(d->kind==2) {
        lo=0;hi=((WSWord)d->header[4]<<8)+d->header[5];
        while(lo<hi){mid=lo+(hi-lo)/2;if(d->read(d->context,8UL+(WSOffset)mid*40,(WSByte *)value,40)!=40)return -1;value[39]=0;c=ws_dictionary_compare(value,word);if(!c)return 1;if(c<0)lo=mid+1;else hi=mid;}
        return 0;
    }
    d->offset=0;
    while((c=ws_dictionary_next(d,value))>0)if(!strcmp(value,word))return 1;
    return c;
}

#endif
